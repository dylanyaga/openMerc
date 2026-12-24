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
 * The pictures spells draw round a character (Common/spell_visuals.h), two
 * seconds each: a circle of runes with a pentagram turning in it, sparks with
 * tails in a soft glow, and what each kind has of its own. On who a harmful
 * spell hits they are turned over: the circle hangs above the head and the
 * sparks fall. Drawn in two passes, behind the character and in front of it,
 * into the frame's quads: no GPU is needed here.
 */
#ifndef OPENMERC_SPELL_PICTURES_H
#define OPENMERC_SPELL_PICTURES_H

#include "gfx/quad_batch.h"

/* the light a spell's picture throws round it: its strength (the server's units, 64 a tile away is full light; 0 = none),
   how high over the ground it is in tiles, its colour */
struct SpellLight {
    float strength = 0, height = 0;
    color_t colour = 0;
};

class SpellPictures {
  public:
    struct Colours;

    explicit SpellPictures(QuadBatch &quads) : q_(quads)
    {}
    /* body: the character's own sprite, for the glowing edge some spells put round it; no texture: nobody */
    /* kind at age16 (sixteenths of a tick) on the character whose tile has its foot there (game/iso.h) */
    void draw(int kind, int age16, bool front, Foot foot, const Texture &body);
    /* what it shines with at that age */
    static SpellLight light(int kind, int age16);

  private:
    QuadBatch &q_;

    /* the picture being drawn: its time in seconds, the pass, the column it is round, the tile's top and feet */
    float t = 0, cx = 0, top = 0, feet = 0, chest = 0;
    bool front_ = false;
    color_t glow = 0, head = 0;

    void draw_parts(int kind, int age16, bool front, Foot foot, const Texture &body);
    void circle(float y, float alpha, const Colours &c);
    void glow_round(float alpha, const Colours &c);
    void sparks(bool fall, const Colours &c);
    void outline(const Texture &body, Foot foot, float alpha, color_t inner, color_t outer);
    void own_part(int kind);
    void electricity(int age16, const Colours &c);
    void fireball(bool sickly);
    void scan(void);
    void spiral_away(void);
    void arrive(void);
    void pulse(void);
    void burst(void);
    void runes_down(void);
    void runes_up(void);
    void transfer(void);
    void motes_away(void);
    void sound_rings(bool closing);

    /* a straight stick of light, wd wide; the same with an alpha of 0..1; a bright line in a faint wide one */
    void stick(float xa, float ya, float xb, float yb, float wd, color_t colour, int alpha);
    void bar(float xa, float ya, float xb, float yb, float wd, color_t colour, float alpha);
    void line(float xa, float ya, float xb, float yb, float alpha);
    void rune(int which, float x, float y, color_t colour, int alpha);
    void pixels(float x, float y, int w, int h, color_t colour, float alpha);
    void mote(float x, float y, float from_x, float from_y, int size, float alpha);
    /* a soft round light */
    void blob(float x, float y, float w, float h, color_t colour, float alpha);
    void ring(float x, float y, float rx, float ry, float alpha);
};

#endif
