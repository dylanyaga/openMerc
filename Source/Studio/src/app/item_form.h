/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The right panel's form of the selected placed item, in the parts every workflow's form is put together from: which
   item it is and its buttons, its name, the mine walls it needs, a free bit, its look and all its fields. A change is
   applied to the map at once, as one undo step. */
#ifndef STUDIO_ITEM_FORM_H
#define STUDIO_ITEM_FORM_H

#include <string>
#include "app/item_panel.h"
#include "view/map_view.h"

/* While a template is armed: what the next click places, and Stop. `more` is added to its name. True while it is. */
bool armed_template(const MapData &map, ItemUi &ui, const std::string &more = "");

/* lines from the item to the mine walls it needs: green to the ones that stand, red to the ones that are gone */
void mine_wall_wires(const MapData &map, const PlacedItem &it, MapView &view);

class ItemForm {
  public:
    ItemForm(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui);

    ItemPanelResult out;

    /* false when no item is selected: then `hint` says how to select one */
    bool selected(const char *hint);
    PlacedItem &item() const;
    /* the title (the item's name when empty), its number and place, `kind` below it when given, Delete and Go to; false
       when it was just deleted: the form ends there */
    bool heading(const std::string &kind = "", const std::string &title = "");
    /* what the user changed in the form goes to the map */
    void apply();
    void name();
    /* the mine walls that must stand, picked on the map one by one; nothing for an item that needs none */
    void walls(const char *title);
    /* a button that gives the item the bit `bit` (-1: all of them are taken, which `all_used` says) */
    void free_bit(int bit, const char *all_used, const char *told, const char *help = nullptr);
    /* the end of every form: how it looks, and every field it has */
    void look_and_fields();

  private:
    Editor &ed;
    MapData &map;
    SpriteStore &store;
    ItemUi &ui;
};

#endif
