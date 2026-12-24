/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/worn.h"

#include <algorithm>

namespace {

/* the material of this name: his own, or this one added */
size_t material_like(Figure &figure, const Material &material)
{
    const auto found = std::ranges::find(figure.materials, material.name, &Material::name);

    if (found != figure.materials.end()) {
        return (size_t)(found - figure.materials.begin());
    }
    figure.materials.push_back(material);
    return figure.materials.size() - 1;
}

/* everything that names a material */
template <class F> void each_material(Figure &figure, F use)
{
    for (Part &p : figure.parts) {
        use(p.material);
    }
    for (Worn &w : figure.worn) {
        for (Cover &c : w.covers) {
            use(c.material);
        }
    }
}

/* materials nothing is made of any more go */
void drop_unused(Figure &figure)
{
    std::vector<size_t> place(figure.materials.size(), 0);
    std::vector<Material> kept;

    each_material(figure, [&](size_t &m) { place[m] = 1; });
    for (size_t i = 0; i < place.size(); i++) {
        if (place[i]) {
            place[i] = kept.size();
            kept.push_back(figure.materials[i]);
        }
    }
    each_material(figure, [&](size_t &m) { m = place[m]; });
    figure.materials = kept;
}

/* he gets there what the look has `from` */
void change_at(Figure &figure, const Figure &look, Place place, Place from)
{
    std::erase_if(figure.parts, [place](const Part &p) { return p.place == place; });
    std::erase_if(figure.worn, [place](const Worn &w) { return w.place == place; });

    const Worn *thing = worn_at(look, from);

    if (!thing) {
        return;
    }
    Worn w = *thing;

    w.place = place;
    for (Cover &c : w.covers) {
        c.material = material_like(figure, look.materials[c.material]);
    }
    figure.worn.push_back(w);
    std::ranges::sort(figure.worn, {}, &Worn::place);
    for (Part p : look.parts) {
        if (p.place == from) {
            p.place = place;
            p.material = material_like(figure, look.materials[p.material]);
            figure.parts.push_back(p);
        }
    }
    if (place == Place::Weapon) {
        figure.body.weapon = look.body.weapon;
    }
}

/* a part as it is seen, and what it belongs to: nullptr is he himself */
struct Seen {
    Part part;
    const Worn *of;
};

/* what comes below a bone; the bone itself where nothing does */
Bone below(Bone b)
{
    switch (b) {
    case Bone::Head:
        return Bone::Neck;
    case Bone::Neck:
        return Bone::Torso;
    case Bone::Torso:
        return Bone::Hips;
    case Bone::Hips:
        return Bone::Thigh;
    case Bone::UpperArm:
        return Bone::Forearm;
    case Bone::Forearm:
        return Bone::Hand;
    case Bone::Thigh:
        return Bone::Shin;
    case Bone::Shin:
        return Bone::Foot;
    default:
        return b;
    }
}

bool covers(const Worn &w, const std::string &part)
{
    return std::ranges::find(w.covers, part, &Cover::part) != w.covers.end();
}
bool hides(const Worn &w, const std::string &part)
{
    return std::ranges::find(w.hides, part) != w.hides.end();
}

class Dressing {
  public:
    explicit Dressing(const Figure &shaped_figure) : he(shaped_figure)
    {
        for (const Part &p : he.parts) {
            const Worn *w = worn_at(he, p.place);

            if (!w) {
                body_part(p);
            } else if (is_limb(p.place)) {
                out.push_back({on_side(p, side_of(p.place)), w});
            } else {
                out.push_back({torn(p, *w), w});
            }
        }
        for (const Worn &w : he.worn) {
            if (!is_limb(w.place)) {
                std::erase_if(out, [&w](const Seen &s) { return s.part.place != w.place && hides(w, s.part.name); });
            }
        }
    }
    const std::vector<Seen> &parts() const
    {
        return out;
    }

  private:
    static constexpr double CLOTH_OVER_SKIN = 0.4; /* pixels: where skin is seen through the holes */

    static Part on_side(Part p, Side side)
    {
        p.side = p.side == Side::Both ? side : p.side;
        return p;
    }
    /* does this thing go on below the part? */
    bool goes_on(const Worn &w, const Part &part) const
    {
        const Bone next = below(part.bone);

        return next != part.bone && part.hang == Hang::No && std::ranges::any_of(he.parts, [&](const Part &p) {
                   return p.bone == next &&
                          (p.place == Place::Body ? covers(w, p.name) : p.place == w.place && !is_limb(w.place));
               });
    }
    Part torn(Part p, const Worn &by) const
    {
        p.torn = by.torn;
        p.loose = by.torn > 0 && !goes_on(by, p);
        return p;
    }
    Part made_of(const Part &p, const Worn &by) const
    {
        Part made = torn(p, by);

        if (!is_limb(by.place) || he.materials[p.material].name == SKIN) {
            made.material = std::ranges::find(by.covers, p.name, &Cover::part)->material;
        }
        return made;
    }
    /* the limb of rot or bones this part of his flesh is on, on this side */
    const Worn *limb_of(const Part &p, Side side) const
    {
        const auto found = std::ranges::find_if(he.worn, [&](const Worn &w) {
            return is_limb(w.place) && (covers(w, p.name) || hides(w, p.name)) &&
                   (side_of(w.place) == Side::Both || side_of(w.place) == side);
        });

        return found == he.worn.end() ? nullptr : &*found;
    }
    void body_part(const Part &p)
    {
        const Worn *right = limb_of(p, Side::Right), *left = limb_of(p, Side::Left);

        if (p.side != Side::Both || right == left) {
            flesh_and_cloth(p, p.side == Side::Left ? left : right);
        } else {
            flesh_and_cloth(on_side(p, Side::Right), right);
            flesh_and_cloth(on_side(p, Side::Left), left);
        }
    }
    void flesh_and_cloth(const Part &p, const Worn *limb)
    {
        const Worn *cloth = nullptr; /* the last thing that covers it */

        for (const Worn &w : he.worn) {
            if (!is_limb(w.place) && covers(w, p.name)) {
                cloth = &w;
            }
        }
        if ((!cloth || cloth->torn > 0) && !(limb && hides(*limb, p.name))) {
            out.push_back({limb ? made_of(p, *limb) : p, limb});
        }
        if (cloth) {
            Part over = made_of(p, *cloth);

            for (Ring &r : over.rings) {
                const double by = cloth->torn > 0 ? CLOTH_OVER_SKIN : 0;

                r.wide += by;
                r.fore += by;
                r.back += by;
            }
            out.push_back({over, cloth});
        }
    }

    const Figure &he;
    std::vector<Seen> out;
};

} // namespace

const Worn *worn_at(const Figure &figure, Place place)
{
    const auto found = std::ranges::find(figure.worn, place, &Worn::place);

    return found == figure.worn.end() ? nullptr : &*found;
}

void put_on(Figure &figure, const Figure &look, Place place)
{
    change_at(figure, look, place, worn_at(look, place) ? place : twin_of(place));
    drop_unused(figure);
}

void take_look(Figure &figure, const Figure &look, const Taken &taken)
{
    if (taken.shape) {
        figure.shape = look.shape;
    }
    for (int i = (int)Place::Body + 1; i < PLACES; i++) {
        const auto place = (Place)i;

        if (is_limb(place) ? taken.limbs : taken.clothes) {
            change_at(figure, look, place, place);
        }
    }
    drop_unused(figure);
    for (Material &m : figure.materials) {
        const auto like = std::ranges::find(look.materials, m.name, &Material::name);

        if (taken.clothes && like != look.materials.end()) {
            m = *like;
        }
    }
}

Figure look_of(const Figure &figure)
{
    Figure look = figure;
    const Body usual;

    look.poses.clear();
    look.body = usual;
    look.body.weapon = figure.body.weapon;
    std::erase_if(look.parts, [](const Part &p) { return p.place == Place::Body; });
    return look;
}

Figure as_seen(const Figure &figure)
{
    Figure out = shaped(figure);
    const Dressing dressing(out);
    std::vector<Part> parts;

    for (const Seen &s : dressing.parts()) {
        parts.push_back(s.part);
        parts.back().place = Place::Body;
    }
    out.parts = parts;
    out.worn.clear();
    return out;
}

std::vector<std::vector<std::string>> seen_on(const Figure &figure)
{
    std::vector<std::vector<std::string>> out(figure.materials.size());
    const Figure he = shaped(figure);
    const Dressing dressing(he);

    for (int place = 0; place < PLACES; place++) {
        for (const Seen &s : dressing.parts()) {
            if (place == (int)(s.of ? s.of->place : Place::Body)) {
                std::vector<std::string> &names = out[s.part.material];
                const std::string name = s.of ? s.of->name : "body";

                if (std::ranges::find(names, name) == names.end()) {
                    names.push_back(name);
                }
            }
        }
    }
    return out;
}
