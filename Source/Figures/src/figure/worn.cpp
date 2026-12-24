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

void change_at(Figure &figure, const Figure &look, Place place)
{
    std::erase_if(figure.parts, [place](const Part &p) { return p.place == place; });
    std::erase_if(figure.worn, [place](const Worn &w) { return w.place == place; });

    const Worn *thing = worn_at(look, place);

    if (!thing) {
        return;
    }
    Worn w = *thing;

    for (Cover &c : w.covers) {
        c.material = material_like(figure, look.materials[c.material]);
    }
    figure.worn.push_back(w);
    std::ranges::sort(figure.worn, {}, &Worn::place);
    for (Part p : look.parts) {
        if (p.place == place) {
            p.material = material_like(figure, look.materials[p.material]);
            figure.parts.push_back(p);
        }
    }
    if (place == Place::Weapon) {
        figure.body.weapon = look.body.weapon;
    }
}

/* what covers this part of his body: the last thing that does, or nullptr */
const Worn *cover_of(const Figure &figure, const Part &part)
{
    const Worn *last = nullptr;

    for (const Worn &w : figure.worn) {
        if (std::ranges::find(w.covers, part.name, &Cover::part) != w.covers.end()) {
            last = &w;
        }
    }
    return last;
}

/* in his shape, covered by what he wears, without what it hides */
Figure dressed(const Figure &figure)
{
    Figure out = shaped(figure);

    for (Part &p : out.parts) {
        const Worn *w = p.place == Place::Body ? cover_of(out, p) : nullptr;

        if (w) {
            p.material = std::ranges::find(w->covers, p.name, &Cover::part)->material;
        }
    }
    for (const Worn &w : out.worn) {
        std::erase_if(out.parts, [&w](const Part &p) {
            return p.place != w.place && std::ranges::find(w.hides, p.name) != w.hides.end();
        });
    }
    return out;
}

} // namespace

const Worn *worn_at(const Figure &figure, Place place)
{
    const auto found = std::ranges::find(figure.worn, place, &Worn::place);

    return found == figure.worn.end() ? nullptr : &*found;
}

void put_on(Figure &figure, const Figure &look, Place place)
{
    change_at(figure, look, place);
    drop_unused(figure);
}

void take_look(Figure &figure, const Figure &look, bool shape, bool clothes)
{
    if (shape) {
        figure.shape = look.shape;
    }
    if (!clothes) {
        return;
    }
    for (int place = (int)Place::Body + 1; place < PLACES; place++) {
        change_at(figure, look, (Place)place);
    }
    drop_unused(figure);
    for (Material &m : figure.materials) {
        const auto like = std::ranges::find(look.materials, m.name, &Material::name);

        if (like != look.materials.end()) {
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
    Figure out = dressed(figure);

    for (Part &p : out.parts) {
        p.place = Place::Body;
    }
    out.worn.clear();
    return out;
}

std::vector<std::vector<std::string>> seen_on(const Figure &figure)
{
    std::vector<std::vector<std::string>> out(figure.materials.size());
    const Figure he = dressed(figure);

    for (int place = 0; place < PLACES; place++) {
        for (const Part &p : he.parts) {
            const Worn *thing = p.place == Place::Body ? cover_of(he, p) : worn_at(he, p.place);

            if (place == (int)(thing ? thing->place : Place::Body)) {
                std::vector<std::string> &names = out[p.material];
                const std::string name = thing ? thing->name : "body";

                if (std::ranges::find(names, name) == names.end()) {
                    names.push_back(name);
                }
            }
        }
    }
    return out;
}
