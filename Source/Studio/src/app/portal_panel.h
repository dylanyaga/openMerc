/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Portals workflow's panels: every portal grouped by what kind of link it is, and a portal's form with where it
   leads, which portals lead back, and "pick on the map" for the destination. The overlay draws each link on the map. */
#ifndef STUDIO_PORTAL_PANEL_H
#define STUDIO_PORTAL_PANEL_H

#include <vector>
#include "app/item_panel.h"
#include "app/portal_wizard.h"
#include "view/map_view.h"
#include "world/portals.h"

struct PortalUi {
    std::vector<Link> links; /* every portal and where it leads (refresh_links) */
    int links_for = -1;      /* the selected item `links` was made for, the map's item count then, and the time */
    size_t links_items = 0;
    double links_at = -1;
    bool problems_only = false;  /* the list shows only links with something wrong */
    bool picking = false;        /* the next click on the map sets where the selected portal leads */
    int jump_cycle = 0;          /* Alt+click on a place several portals lead to: which of them is next */
    bool show_back = false;      /* draw the way back of the selected portal too */
    int opened_for = -1;         /* the selected portal whose group the list has opened */
    bool go_destination = false; /* the form asked for the camera to go to where the selected portal leads */
    /* the guided creation (the Place tool): the recipe, a template for each end (indices into map.item_templates) and
       whether the first click is made (the first end stands at first_x, first_y until the second click says where
       it leads) */
    int recipe = 0;
    int tmpl_a = -1, tmpl_b = -1;
    bool second = false;
    int first_x = 0, first_y = 0;
    PortalWizard wizard;
};

/* the templates (indices) of the portal family that have this driver and a destination that can be set */
std::vector<int> portal_templates(const MapData &map, int driver_nr);
/* the recipe's own template number if it exists, else the first with the driver, else -1 */
int default_template(const MapData &map, int driver_nr, int number);
/* a combo of those templates; true when another was picked */
bool template_combo(const char *label, const MapData &map, int driver_nr, int &chosen);

/* the link of placed item `item`, or nullptr */
const Link *link_of(const PortalUi &ui, int item);

/* makes `links` again when something may have changed: a click, another selection or item count, or half a second
   gone by (making it walks the rooms, too slow for every frame) */
void refresh_links(const MapData &map, PortalUi &portals, int selected_item);

/* the left panel: the filter and the portals by group */
void portal_list(Editor &ed, const MapData &map, ItemUi &ui, PortalUi &portals);
/* the left panel with the Place tool: the recipe, a template for each end, and what the next click does */
void portal_place_panel(const MapData &map, PortalUi &portals);
/* the sprite of item template `tmpl` (an index), or 0 */
int template_sprite(const MapData &map, int tmpl);
/* the right panel: the selected portal */
ItemPanelResult portal_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, PortalUi &portals);
/* each link as an arrow on the map, a ring where it leads, the colour telling pairs from one ways and problems */
void portal_overlay(const MapData &map, const PortalUi &portals, int selected_item, MapView &view);
/* Alt+click: the camera goes to where the portal under (x, y) leads, or to a portal that leads to (x, y);
   false when neither is there */
bool portal_jump(const MapData &map, PortalUi &portals, int x, int y, int &to_x, int &to_y);

#endif
