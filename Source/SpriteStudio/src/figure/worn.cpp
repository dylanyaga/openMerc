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
#include <optional>

#include "figure/under_hat.h"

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
        for (size_t &m : w.drawing.materials) {
            use(m);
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

/* he gets this thing of the look there; nullptr: nothing */
void change_at(Figure &figure, const Figure &look, Place place, const Worn *thing)
{
    std::erase_if(figure.parts, [place](const Part &p) { return p.place == place; });
    std::erase_if(figure.worn, [place](const Worn &w) { return w.place == place; });

    if (!thing) {
        return;
    }
    Worn w = *thing;

    w.place = place;
    for (Cover &c : w.covers) {
        c.material = material_like(figure, look.materials[c.material]);
    }
    for (size_t &m : w.drawing.materials) {
        m = material_like(figure, look.materials[m]);
    }
    figure.worn.push_back(w);
    std::ranges::sort(figure.worn, {}, &Worn::place);
    for (Part p : look.parts) {
        if (p.place == thing->place) {
            p.place = place;
            p.material = material_like(figure, look.materials[p.material]);
            figure.parts.push_back(p);
        }
    }
    if (place == Place::Weapon) {
        figure.body.weapon = look.body.weapon;
    }
}

/* the look's own colours, where he has materials of the same name */
void colours_of(Figure &figure, const Figure &look)
{
    for (Material &m : figure.materials) {
        const auto like = std::ranges::find(look.materials, m.name, &Material::name);

        if (like != look.materials.end()) {
            m = *like;
        }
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
    explicit Dressing(const Figure &shaped_figure) : figure(shaped_figure)
    {
        for (const Part &p : figure.parts) {
            const Worn *w = worn_at(figure, p.place);

            if (!w) {
                body_part(p);
            } else if (is_limb(p.place)) {
                out.push_back({on_side(p, side_of(p.place)), w});
            } else {
                out.push_back({torn(p, *w), w});
            }
        }
        for (const Worn &w : figure.worn) {
            if (!is_limb(w.place)) {
                std::erase_if(out, [&w](const Seen &s) { return s.part.place != w.place && hides(w, s.part.name); });
            }
        }
        head_under_hat();
        size_t number = 0; /* among the emblems */

        for (const Worn &w : figure.worn) {
            for (Seen &s : out) {
                if (is_emblem(w.place) && lies_on(w.place, s)) {
                    s.part.emblems.push_back(number);
                }
            }
            number += is_emblem(w.place);
        }
    }
    const std::vector<Seen> &parts() const
    {
        return out;
    }

  private:
    static constexpr double CLOTH_OVER_SKIN = 0.4; /* pixels: where skin is seen through the holes */

    /* A hat is made for a head of flesh; what else he has for one, a skull, is taller. */
    void head_under_hat()
    {
        std::vector<Part> hat;

        for (const Part &p : figure.parts) {
            if (p.place == Place::Hat && p.bone == Bone::Head) {
                hat.push_back(p);
            }
        }
        for (Seen &s : out) {
            if (s.part.bone == Bone::Head && s.part.place == Place::Head) {
                s.part = under_hat(s.part, hat, figure.body.head);
            }
        }
    }
    static Part on_side(Part p, Side side)
    {
        p.side = p.side == Side::Both ? side : p.side;
        return p;
    }
    /* Is this what an emblem lies on? It is on his cloak, else on what he wears over his top, else on his top, else on
       his skin; not on a belt or a buckle, which are of another material than the cloth. */
    bool lies_on(Place emblem, const Seen &s) const
    {
        const Worn *const cloak = emblem == Place::OnBack ? worn_at(figure, Place::Back) : nullptr;
        const Worn *const top = worn_at(figure, Place::Top);

        if (figure.kind == BodyKind::Spider) {
            return emblem == Place::OnBack && s.part.bone == Bone::Abdomen;
        }
        if (is_sleeve(emblem) ? s.part.bone != Bone::UpperArm : !is_trunk(s.part.bone)) {
            return false;
        }
        if (cloak) {
            return s.of == cloak;
        }
        const Worn *const over = is_sleeve(emblem) ? nullptr : worn_at(figure, Place::Over);

        if (over) { /* its cloth is what its first part is made of */
            const auto first = std::ranges::find(figure.parts, Place::Over, &Part::place);

            return s.of == over && first != figure.parts.end() && s.part.material == first->material;
        }
        if (!s.of || is_limb(s.of->place)) {
            return !top || !covers(*top, s.part.name);
        }
        return s.of == top && std::ranges::find(top->covers, s.part.material, &Cover::material) != top->covers.end();
    }
    /* does this thing go on below the part? */
    bool goes_on(const Worn &w, const Part &part) const
    {
        const Bone next = below(part.bone);

        return next != part.bone && part.hang == Hang::No && std::ranges::any_of(figure.parts, [&](const Part &p) {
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

        if (!is_limb(by.place) || figure.materials[p.material].name == SKIN) {
            made.material = std::ranges::find(by.covers, p.name, &Cover::part)->material;
        }
        return made;
    }
    /* the limb of rot or bones this part of his flesh is on, on this side */
    const Worn *limb_of(const Part &p, Side side) const
    {
        const auto found = std::ranges::find_if(figure.worn, [&](const Worn &w) {
            return is_limb(w.place) && (covers(w, p.name) || hides(w, p.name)) &&
                   (side_of(w.place) == Side::Both || side_of(w.place) == side);
        });

        return found == figure.worn.end() ? nullptr : &*found;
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

        for (const Worn &w : figure.worn) {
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

    const Figure &figure;
    std::vector<Seen> out;
};

} // namespace

const Worn *worn_at(const Figure &figure, Place place)
{
    const auto found = std::ranges::find(figure.worn, place, &Worn::place);

    return found == figure.worn.end() ? nullptr : &*found;
}

const Worn *fitting(const Figure &look, Place place)
{
    const Worn *const there = worn_at(look, place);

    if (there || !is_emblem(place)) {
        return there ? there : worn_at(look, twin_of(place));
    }
    const auto any = std::ranges::find_if(look.worn, [](const Worn &w) { return is_emblem(w.place); });

    return any == look.worn.end() ? nullptr : &*any;
}

void put_on(Figure &figure, const Figure &look, Place place)
{
    if (!fits(look.kind, figure.kind, place)) { /* made for another kind of body */
        return;
    }
    const Worn *const had = worn_at(figure, place), *const thing = fitting(look, place);
    std::optional<Drawing> lies;

    if (thing && is_emblem(place)) {
        lies = had ? had->drawing : thing->drawing;
        if (!had) {
            lies->wide *= usual_width(place) / usual_width(thing->place);
        }
    }
    change_at(figure, look, place, thing);
    for (Worn &w : figure.worn) {
        if (lies && w.place == place) {
            w.drawing.lie_as(*lies);
        }
    }
    drop_unused(figure);
}

void put_drawing_on(Figure &figure, const Figure &look, Place place)
{
    change_at(figure, look, place, fitting(look, place));
    drop_unused(figure);
    colours_of(figure, look);
}

void take_look(Figure &figure, const Figure &look, const Taken &taken)
{
    if (look.kind != figure.kind) { /* made for another kind of body */
        return;
    }
    if (taken.shape) {
        figure.shape = look.shape;
    }
    for (int i = (int)Place::Body + 1; i < PLACES; i++) {
        const auto place = (Place)i;

        if (is_limb(place) ? taken.limbs : taken.clothes) {
            change_at(figure, look, place, worn_at(look, place));
        }
    }
    drop_unused(figure);
    if (taken.clothes) {
        colours_of(figure, look);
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
        parts.back().worn_at = s.part.place;
        parts.back().cloth_of = s.of ? s.of->place : Place::Body;
        parts.back().place = Place::Body;
    }
    for (Part &p : parts) {
        p.furry = out.materials[p.material].pattern == Pattern::Fur;
    }
    out.parts = parts;
    std::erase_if(out.worn, [](const Worn &w) { return !is_emblem(w.place); });
    return out;
}

std::vector<std::vector<std::string>> seen_on(const Figure &whole)
{
    std::vector<std::vector<std::string>> out(whole.materials.size());
    const Figure figure = shaped(whole);
    const Dressing dressing(figure);
    const auto add = [&out](size_t material, const std::string &name) {
        if (std::ranges::find(out[material], name) == out[material].end()) {
            out[material].push_back(name);
        }
    };

    for (int place = 0; place < PLACES; place++) {
        for (const Seen &s : dressing.parts()) {
            if (place == (int)(s.of ? s.of->place : Place::Body)) {
                add(s.part.material, s.of ? s.of->name : "Body");
            }
        }
    }
    for (const Worn &w : figure.worn) {
        for (const size_t m : w.drawing.materials) {
            add(m, w.name);
        }
    }
    return out;
}
