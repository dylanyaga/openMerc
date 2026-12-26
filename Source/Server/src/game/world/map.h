/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The map: what changes tiles as a whole, as opposed to one tile's record
 * (the Tile handle, core/entity/tile.h): lights, and characters stepping
 * onto a tile and off it again; and messages to the characters around a
 * place.
 *
 * One Map belongs to the Game (game().map). The tiles themselves are still
 * game().world.map (world.h); sight and movement are game().visibility.
 *
 * Lights: every tile has a light (short, never below 0) that light
 * sources add to: a source of strength s at (xc,yc) adds s to its own tile
 * and s / (d * (|dx| + |dy|)) to each tile within LIGHTDIST that can see
 * it at sight distance d. Indoor tiles also have a daylight share (dlight,
 * 0..256, from the outdoor tiles they can see), which Tile::daylight()
 * turns into the daylight reaching them.
 */
#ifndef OPENMERC_MAP_H
#define OPENMERC_MAP_H

#include <functional>

class Character; /* core/entity.h */

class Map {
  public:
    /* add a light source of <strength> at (xc,yc); a negative strength
	   takes one away (was do_add_light) */
    void add_light(int xc, int yc, int strength);
    /* the light at x, y is now of another strength: the old one is taken away and the new one put there. Adding the
       difference is not the same: each tile gets a whole number, and with every change some were left one off */
    void change_light(int x, int y, int from, int to);
    /* take away / put back the lights of every item and character within
	   LIGHTDIST of (x,y), around a change to the tiles there (a door, a
	   wall); remove_lights clears the daylight shares, add_lights computes
	   them again for indoor tiles */
    void remove_lights(int x, int y);
    void add_lights(int x, int y);
    /* makes a change to what stands at x, y that light, sight or feet get through differently afterwards: a door, a wall */
    void reshape(int x, int y, const std::function<void()> &change);
    /* the daylight share of the indoor tile (xc,yc) (was compute_dlight;
	   only for indoor tiles: an outdoor one would divide by 0) */
    void compute_daylight(int xc, int yc);

    /* c has moved onto its x,y: the tile's step action (which may send c
	   on, back or elsewhere), a tavern (players log out), no-magic, the
	   light, a death trap; then the characters around are told (was
	   plr_map_set). Corpses only take the tile. */
    void place(Character c);
    /* c leaves its x,y: the tile and the one it was moving to forget it, its
	   light goes, the tile's step-off action (was plr_map_remove) */
    void remove(Character c);

    /* messages around (xs,ys) (game/session/messages.cpp); skip1/skip2 are not
	   told (an empty handle skips nobody) */
    /* to the players within 12 tiles (was do_area_log) */
    void area_log(Character skip1, Character skip2, int xs, int ys, int font, const char *format, ...) const
            __attribute__((format(printf, 7, 8)));
    /* <speaker> says <msg>: players within 12 tiles hear it ("Somebody
	   says" from an invisible speaker of a higher level), then the first
	   20 NPCs within 6 tiles who can see the speaker (none for an
	   invisible one), in spiral order (was do_area_say1). Players who
	   #iignore the speaker don't hear it (unless the speaker is a god). */
    void area_say(Character speaker, int xs, int ys, const char *msg) const;
    /* an emote of <speaker>: <text> (a whole line) to the players within 12
       tiles, as area_log, but not to those who #iignore the speaker
       (unless the speaker is a god) */
    void area_emote(Character speaker, int xs, int ys, int font, const char *text) const;
    /* sound <nr> to the players within 8 tiles, quieter with distance and
	   panned by side (was do_area_sound) */
    void area_sound(Character skip1, Character skip2, int xs, int ys, int nr) const;
    /* an NT_ note to every character within 12 tiles (was do_area_notify) */
    void area_notify(Character skip1, Character skip2, int xs, int ys, int type, int dat1, int dat2, int dat3,
                     int dat4) const;
    /* the area notes by type, around who acts (NpcBrain's on_see* and
       on_hit_me say what each means; messages.cpp) */
    void notice_see(Character who) const;
    void notice_see_hit(Character attacker, Character victim) const;
    void notice_see_miss(Character attacker, Character victim) const;
    void notice_see_kill(Character killer, Character victim) const;
    /* who set off something at x, y that the NPCs around it guard */
    void notice_hit_me(Character who, int x, int y) const;

  private:
    static void add_light_at(int x, int y, int v);
};

#endif
