/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/surface.h"

#include <algorithm>
#include <optional>
#include <tuple>

#include "figure/clear_arms.h"
#include "figure/cloth.h"
#include "figure/edge.h"
#include "figure/irons.h"
#include "figure/layers.h"
#include "figure/shoulder.h"
#include "figure/tatters.h"
#include "figure/waist.h"
#include "figure/worn.h"

namespace {

/* the middle of an emblem, in percent of the bone it is on */
constexpr double ON_TRUNK = 62, ON_SLEEVE = 45;

Surface::Emblem placed(const Worn &emblem, const Figure &f, const Skeleton &skeleton)
{
    const double middle = f.kind == BodyKind::Spider ? skeleton.bone(Bone::Abdomen, Side::Right).length / 2
                          : is_sleeve(emblem.place)  ? f.body.upper_arm * ON_SLEEVE / 100
                                                     : f.body.torso * (100 - ON_TRUNK) / 100;

    return {emblem.place, emblem.drawing, middle};
}

/* does an emblem at this place lie on this stretch of a part, `share` of the way around it from the front? */
bool is_under(Place emblem, Bone bone, Side side, double share)
{
    if (bone == Bone::Abdomen) { /* a spider's back is the front of this bone */
        return share < 0.25 || share > 0.75;
    }
    switch (emblem) {
    case Place::OnChest:
        return share < 0.25 || share > 0.75;
    case Place::OnBack:
        return share > 0.25 && share < 0.75;
    default:
        return side == side_of(emblem) && share < 0.5; /* the outer half */
    }
}

/* the emblem there, or -1 */
int emblem_at(const Surface &surface, const Part &part, Side side, double share)
{
    const auto found = std::ranges::find_if(
            part.emblems, [&](size_t e) { return is_under(surface.emblems[e].place, part.bone, side, share); });

    return found == part.emblems.end() ? -1 : (int)*found;
}

/* the corners of a skin, and where on its part each is */
void add_corners(Surface &surface, const Skin &skin, const PlacedBone &bone, const Part &part, Side side)
{
    const std::vector<Around> around = around_ring(part.square, skin.around);
    const bool paired = is_paired(part.bone);

    for (size_t i = 0; i < skin.corners.size(); i++) {
        const Slice &s = skin.slices[i / around.size()];
        const Around &a = around[i % around.size()];
        const double up = s.ring.at / 100 * bone.length + s.beyond;
        const double front = part.shift_front + a.front * s.ring.towards(a.front);
        const double out = part.shift_out + a.out * s.ring.wide;
        const double right = side == Side::Left ? -out : out;

        surface.corners.push_back({skin.corners[i],
                                   {},
                                   paired ? front : right,
                                   below_top(part.bone, up, bone.length),
                                   paired ? out : front});
    }
}

/* the skin over the corners */
void add_skin(Surface &surface, const Skin &skin, const PlacedBone &bone, const Part &part, Side side)
{
    const int corners = skin.around, first = (int)surface.corners.size(), piece = (int)surface.pieces.size();
    const std::optional<Tatters> tatters =
            part.torn > 0 ? std::optional<Tatters>(std::in_place, part, side, bone.length) : std::nullopt;
    /* the corners go around from the front to `out`: seen from outside that is one way on his left, the other on his
       right */
    const bool turned = dot(cross(bone.front, bone.out), bone.along) < 0;
    const auto triangle = [&](int a, int b, int c, bool gone, int emblem) {
        if (turned) {
            std::swap(b, c);
        }
        const Vec3 &p = surface.corners[(size_t)a].at;
        const Vec3 n = cross(surface.corners[(size_t)b].at - p, surface.corners[(size_t)c].at - p); /* by its size */

        if (dot(n, n) <= 0) { /* the ends come to a point: half of the triangles there are none */
            return;
        }
        for (const int k : {a, b, c}) {
            surface.corners[(size_t)k].normal += n;
        }
        if (!gone) {
            surface.triangles.push_back({{a, b, c}, (int)part.material, emblem, piece});
        }
        if (!gone && tatters) { /* its inside, which is dark: the normals point away */
            surface.triangles.push_back({{a, c, b}, (int)part.material, -1, piece});
        }
    };

    surface.pieces.push_back({part.name, part.bone, part.side == Side::Middle ? part.side : side, part.worn_at,
                              part.hang, part.plate, part.torn > 0});
    add_corners(surface, skin, bone, part, side);
    for (size_t i = 0; i + 1 < skin.slices.size(); i++) {
        const double at = (skin.slices[i].ring.at + skin.slices[i + 1].ring.at) / 2;
        const int ring = first + (int)i * corners;

        for (int k = 0; k < corners; k++) {
            const int a = ring + k, b = ring + (k + 1) % corners;
            const double share = (k + 0.5) / corners;
            const bool gone = tatters && tatters->gone(share, at);
            const int emblem = emblem_at(surface, part, side, share);

            triangle(a, b, b + corners, gone, emblem);
            triangle(a, b + corners, a + corners, gone, emblem);
        }
    }
    for (size_t i = (size_t)first; i < surface.corners.size(); i++) {
        surface.corners[i].normal = unit(surface.corners[i].normal);
    }
}

/* is this part of an arm? The pieces on a shoulder are not: they stay on the trunk. */
bool of_arm(const Part &p)
{
    return is_arm(p.bone) && !(p.bone == Bone::UpperArm && p.worn_at == Place::Shoulders);
}

/* the bones, with his arms and what they hold out of his way */
Skeleton placed_bones(Figure &figure, const Pose &pose, const ArmTurns &arm_turns)
{
    if (figure.kind == BodyKind::Spider) {
        return place_spider(figure.spider, pose);
    }
    Skeleton skeleton = place_bones(figure.body, pose);

    if (pose.in_irons) {
        put_in_irons(figure);
    }
    clear_arms(skeleton, figure, arm_turns);
    turn_edges(skeleton, figure);
    clear_weapons(skeleton, figure);
    return skeleton;
}

/* A figure on its way to a surface. Each step needs the ones before it. */
class Dressing {
  public:
    Dressing(const Figure &whole, const Pose &shown, const Mesh &fineness, const ArmTurns &arm_turns)
        : pose(shown), mesh(fineness), figure(as_seen(pose.in_irons ? disarmed(whole) : whole)),
          skeleton(placed_bones(figure, pose, arm_turns)), hips(skeleton.bone(Bone::Hips, Side::Right)),
          torso(skeleton.bone(Bone::Torso, Side::Right)), cloaks(cut_cloaks(figure.parts, hips, torso)),
          robes(cut_robes(figure.parts, hips, torso))
    {}

    Surface surface()
    {
        Surface out;

        out.materials = figure.materials;
        for (const Worn &w : figure.worn) {
            out.emblems.push_back(placed(w, figure, skeleton));
        }
        dress();
        if (figure.kind != BodyKind::Spider) {
            press_layers();
        }
        add_dressed(out);
        hang_cloth(out);
        return out;
    }

  private:
    /* a part on one of his two sides that does not hang, before it is part of the surface */
    struct Dressed {
        const Part *part;
        Side side;
        PlacedBone bone;
        Skin skin;
        bool lifted; /* a shoulder piece whose arm goes out of it upwards */
    };

    /* the bones, but each upper arm is where the pieces on that shoulder are */
    Skeleton shoulder_pieces() const
    {
        Skeleton out = skeleton;

        if (figure.kind != BodyKind::Spider) {
            for (const Side side : {Side::Right, Side::Left}) {
                PlacedBone &piece = out.bone(Bone::UpperArm, side);

                piece = on_shoulder(piece, skeleton.bone(Bone::Torso, side));
            }
            clear_shoulders(out, figure);
        }
        return out;
    }

    Dressed dressed_part(const Part &p, Side side, const Skeleton &shoulders) const
    {
        const PlacedBone &itself = skeleton.bone(p.bone, side), &trunk = skeleton.bone(Bone::Torso, side);
        const bool arm = p.bone == Bone::UpperArm, piece = arm && p.worn_at == Place::Shoulders;
        const PlacedBone &bone = piece ? shoulders.bone(p.bone, side) : itself;
        const std::vector<double> rims =
                p.torn > 0 ? std::vector<double>{} : rims_on(p, side, figure.parts, bone.length);

        return {&p, side, bone,
                skin_of(arm && p.worn_at == Place::Body ? with_muscle(p, itself, trunk) : p, bone, mesh, rims),
                piece && leaves_piece(itself, trunk)};
    }

    void dress()
    {
        const Skeleton shoulders = shoulder_pieces();

        for (const Part &p : figure.parts) {
            for (const Side side : {Side::Right, Side::Left}) {
                const bool no_spit = p.bone == Bone::Spit && skeleton.bone(p.bone, side).length <= 0;

                if (p.hang == Hang::No && is_on(p, side) && !no_spit) {
                    dressed.push_back(dressed_part(p, side, shoulders));
                }
            }
        }
    }

    /* what this part covers of the others is pressed in, the deeper the more layers are between */
    void press_under(const Part &outer, Side side, const PlacedBone &bone)
    {
        for (Dressed &inner : dressed) {
            if (lies_over(outer, side, *inner.part, inner.side)) {
                press_in(inner.skin.corners, outer, bone, pressed_by(outer, *inner.part));
            }
        }
    }

    /* the same under the arc of cloth between two halves */
    void press_under_hinge(const Part &below, const Part &above)
    {
        for (Dressed &inner : dressed) {
            const Part &p = *inner.part;
            const bool his_seat = above.hang == Hang::Closed && p.bone == Bone::Hips && p.worn_at == Place::Body;

            if (his_seat || lies_over(above, Side::Middle, p, inner.side)) {
                press_under_arc(inner.skin.corners, below, above, hips, torso, pressed_by(above, p));
            }
        }
    }

    void press_layers()
    {
        for (const Dressed &d : dressed) {
            if (!d.lifted) {
                press_under(*d.part, d.side, d.bone);
            }
        }
        for (const Part &p : figure.parts) {
            if (p.hang != Hang::No) {
                press_under(p, Side::Middle, skeleton.bone(p.bone, Side::Right));
            }
        }
        for (const Cloak &c : cloaks) {
            press_under_hinge(*c.below, *c.above);
        }
        for (const Robe &r : robes) {
            press_under_hinge(*r.below, r.above);
        }
    }

    void add_dressed(Surface &out)
    {
        for (Dressed &d : dressed) {
            if (d.part->worn_at == Place::Hair || d.part->worn_at == Place::Beard) {
                lay_on_trunk(d.skin.corners, (size_t)d.skin.around, *d.part, figure, skeleton);
            }
            if (const auto cloak = std::ranges::find(cloaks, d.part, &Cloak::above); cloak != cloaks.end()) {
                cloak->upper = d.skin; /* it waits for its lower half */
                continue;
            }
            add_skin(out, d.skin, d.bone, *d.part, d.side);
            if (of_arm(*d.part)) {
                lines_along(arms[d.side == Side::Left ? 1 : 0], d.skin);
            }
            if (is_leg(d.part->bone)) {
                hangs_over(under, d.skin);
            }
        }
    }

    /* a hanging part, and what goes on from it above the waist */
    Skin hang(Surface &out, const Part &p)
    {
        Skin skin = p.hang == Hang::Flap ? flap_of(p, hips, under, mesh) : cloth_of(p, hips, under, pose.cape, mesh);
        const auto cloak = std::ranges::find(cloaks, &p, &Cloak::below);
        const auto robe = std::ranges::find(robes, &p, &Robe::below);
        Part seam = p; /* the cloth around his seat is never in tatters */

        seam.torn = 0;
        if (cloak != cloaks.end()) {
            lay_on_him(*cloak, skin, arms, hips, torso);
            add_skin(out, cloak->hinge, hips, seam, Side::Middle);
            add_skin(out, cloak->upper, torso, *cloak->above, Side::Right); /* as all that does not hang */
        }
        if (robe != robes.end()) {
            add_skin(out, robe->hinge, hips, seam, Side::Middle);
        }
        add_skin(out, skin, hips, robe != robes.end() ? robe->whole : p, Side::Middle);
        return skin;
    }

    /* what is farther out over the rest, a cloak over all the others; the points of a skirt under the skirt */
    void hang_cloth(Surface &out)
    {
        const auto order = [](const Part *p) {
            return std::tuple(layer_of(*p), p->hang != Hang::Flap, p->hang);
        };
        std::vector<const Part *> cloth;

        for (const Part &p : figure.parts) {
            if (p.hang != Hang::No) {
                cloth.push_back(&p);
            }
        }
        std::ranges::stable_sort(cloth, {}, order);
        for (size_t i = 0; i < cloth.size();) {
            const auto layer = order(cloth[i]);
            Lines more; /* those of one layer do not push each other */

            for (; i < cloth.size() && order(cloth[i]) == layer; i++) {
                hangs_over(more, hang(out, *cloth[i]));
            }
            under.insert(under.end(), more.begin(), more.end());
        }
    }

    const Pose &pose;
    const Mesh &mesh;
    Figure figure; /* as it is seen; the others point into it */
    Skeleton skeleton;
    const PlacedBone &hips, &torso;
    std::vector<Cloak> cloaks;
    std::vector<Robe> robes;
    std::vector<Dressed> dressed;
    Lines under;                                  /* what pushes the cloth that hangs */
    std::vector<Lines> arms = {Lines(), Lines()}; /* right and left */
};

} // namespace

int Surface::Emblem::material_at(double aside, double down, int cloth) const
{
    const auto columns = (double)drawing.rows.front().size();
    const double square = drawing.wide / columns; /* pixels to a side */
    /* his right is on the left for who looks at his chest; so is his front, at his left sleeve */
    const bool turned = place == Place::OnChest || place == Place::OnLeftSleeve;
    const double x = ((turned ? -aside : aside) - drawing.aside) / square + columns / 2;
    const double y = (down - middle + drawing.up) / square + (double)drawing.rows.size() / 2;

    if (!(x >= 0 && x < columns && y >= 0 && y < (double)drawing.rows.size())) {
        return cloth;
    }
    const char c = drawing.rows[(size_t)y][(size_t)x];

    return c == '.' ? cloth : (int)drawing.materials[(size_t)(c - '1')];
}

void add_part(Surface &surface, const Part &part, const PlacedBone &bone, const Mesh &mesh)
{
    add_skin(surface, skin_of(part, bone, mesh), bone, part, part.side);
}

Surface figure_surface(const Figure &figure, const Pose &pose, const Mesh &mesh, const ArmTurns &arms)
{
    return Dressing(figure, pose, mesh, arms).surface();
}
