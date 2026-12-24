/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "core/compat.h"
#include <math.h>
#include <algorithm>
#include "Common/spell_visuals.h"
#include "gfx/fx_bits.h"
#include "gfx/spell_pictures.h"

static constexpr float TAU = 6.2831853f;

/* 0 up to a, 1 from b on, even between them */
static float ramp(float a, float b, float x)
{
    return x <= a ? 0.0f : x >= b ? 1.0f : (x - a) / (b - a);
}

/* there between two times, coming and going softly */
static float shown(float in_from, float in_to, float out_from, float out_to, float t)
{
    return ramp(in_from, in_to, t) * (1.0f - ramp(out_from, out_to, t));
}

/* a pseudo-random number 0..1 from small integers (the same on every client) */
static float noise(unsigned int a, unsigned int b, unsigned int c = 0)
{
    unsigned int h = a * 73856093u ^ b * 19349663u ^ c * 83492791u;

    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return (float)(h & 1023u) / 1023.0f;
}

/* a path of points: the piece between every two of them is handed on */
struct PathPoint {
    float x, y;
    float depth; /* > 0: in front of the character */
};
template <typename Point, typename Piece> static void along(int parts, Point point, Piece piece)
{
    PathPoint before = {};

    for (int k = 0; k <= parts; k++) {
        const PathPoint now = point(k);

        if (k > 0) {
            piece(k, before, now);
        }
        before = now;
    }
}

/* the circle's lines and their under-lines, the glow, the sparks' tails, light and heads; shade is taken out of the
   ground under the glow first, so a harmful spell's colour holds on grass and a pale floor (0 = none) */
struct SpellPictures::Colours {
    color_t core, edge, glow, tail, light, head, shade;
};

/* by kind (Common/spell_visuals.h) */
static constexpr SpellPictures::Colours colours[] = {
        {},
        {0xC0C8D0, 0x384048, 0x8890A0, 0x9098A8, 0xA8B0C0, 0xF0F4F8, 0},        /* Protect: silver */
        {0xB0E4FF, 0x085888, 0x50C0FF, 0x40B0F0, 0x60C8FF, 0xECF8FF, 0},        /* Bless: light blue */
        {0xFF6834, 0x740C00, 0xFF3C10, 0xF03408, 0xFF4414, 0xFFD8C4, 0},        /* Enhance: red orange */
        {0xFF4838, 0x500000, 0xFF2418, 0xD81808, 0xFF3018, 0xFFC0B0, 0x509090}, /* Curse: red */
        {0x60F8F0, 0x004850, 0x18D8D8, 0x10C0C8, 0x20E8E8, 0xE0FFFF, 0x905050}, /* Stun: teal */
        {0xFFA828, 0x602800, 0xFF8800, 0xF07800, 0xFF9408, 0xFFE8B0, 0x406090}, /* Blast: fiery orange */
        {0xFF4838, 0x500000, 0xFF2418, 0xD81808, 0xFF3018, 0xFFC0B0, 0x509090}, /* who casts Curse */
        {0xFFF8A8, 0x686028, 0xFFF280, 0xF0E270, 0xFFF690, 0xFFFDE8, 0},        /* Light: pale yellow */
        {0xB86034, 0x341004, 0x8C3C14, 0x803410, 0x944418, 0xE8AC88, 0},        /* Magic Shield: dark copper */
        {0xC890FF, 0x34087C, 0x8830FF, 0x9040F0, 0x9848FF, 0xF0E0FF, 0},        /* Identify: violet */
        {0xFF80E0, 0x6C0458, 0xFF20C0, 0xE818B0, 0xFF30C8, 0xFFE0F6, 0},        /* Recall: magenta */
        {0xFFC828, 0x684400, 0xF0A810, 0xE09808, 0xFFB418, 0xFFF0B8, 0},        /* Guardian Angel: gold */
        {0x80FF90, 0x046018, 0x20E048, 0x18C840, 0x30F058, 0xE4FFE8, 0},        /* Heal: green */
        {0x8C90FF, 0x10106C, 0x2830E0, 0x3038D8, 0x3840F0, 0xD8DCFF, 0},        /* Dispel Magic: indigo */
        {0x60F8F0, 0x004850, 0x18D8D8, 0x10C0C8, 0x20E8E8, 0xE0FFFF, 0x905050}, /* who casts Stun */
        {0xFFA828, 0x602800, 0xFF8800, 0xF07800, 0xFF9408, 0xFFE8B0, 0x406090}, /* who casts Blast */
        {0xB8F020, 0x304800, 0x80C808, 0x70B000, 0x90D810, 0xECFFC0, 0x704090}, /* a Dispel that harms: acid lime */
        {0xB8F020, 0x304800, 0x80C808, 0x70B000, 0x90D810, 0xECFFC0, 0x704090}, /* who casts it */
        {0xFF80E0, 0x6C0458, 0xFF20C0, 0xE818B0, 0xFF30C8, 0xFFE0F6, 0},        /* Recall's arrival: magenta */
        {0xD8FFF4, 0x385850, 0x90D8C8, 0x98D0C0, 0xB0F0E0, 0xF4FFFC, 0x403028}, /* a new ghost: pale */
        {0xF0D098, 0x584018, 0xD0A050, 0xC09048, 0xD8A858, 0xFFF0D0, 0x304060}, /* Warcry: brass */
        {}, /* Blast's kill, the transfer and the ghost's leaving: no circle */
        {},
        {},
        {0xFF6080, 0x500018, 0xE81848, 0xC81038, 0xF02050, 0xFFC8D4, 0x508080}, /* a warcry's victim: crimson */
        {}, /* where a teleport left: drawn as Recall */
        {0xB0C850, 0x283000, 0x789018, 0x6C8410, 0x86A020, 0xE0EAA8, 0x804880}, /* who uses the staff */
        {0xB0C850, 0x283000, 0x789018, 0x6C8410, 0x86A020, 0xE0EAA8, 0x804880}, /* an undead it hits */
        {},                                                                     /* the staff's kill: drawn as its hit */
        {0x9848C8, 0x180028, 0x580C90, 0x500880, 0x6814A0, 0xC8A0E8,
         0x60A060}, /* a priest's killer, turning purple: dark purple */
        {0xD8B8FF, 0x483070, 0xB080F0, 0xA878E8, 0xBC90F8, 0xF4ECFF, 0},        /* a shrine's mana: light purple */
        {0x5080FF, 0x081860, 0x2048D8, 0x1C40C8, 0x2854E8, 0xB8CCFF, 0x606030}, /* back to Skua: royal blue */
        {0x5080FF, 0x081860, 0x2048D8, 0x1C40C8, 0x2854E8, 0xB8CCFF, 0},        /* calling on Skua */
        {0x5080FF, 0x081860, 0x2048D8, 0x1C40C8, 0x2854E8, 0xB8CCFF, 0x403010}, /* a Shadow of Peace comes */
};
static_assert(sizeof colours / sizeof colours[0] == SPELL_VISUAL_SKUA_SUMMON + 1);

/* how strong a kind shines, by kind: while its circle is there, and in the flash it begins with (SpellLight). Its colour
   is the glow's */
struct Shine {
    float steady, flash;
};
static constexpr Shine shines[] = {
        {0, 0},    {50, 0}, /* Protect */
        {55, 0},            /* Bless */
        {55, 0},            /* Enhance */
        {55, 0},            /* Curse */
        {75, 0},            /* Stun: its lightning flickers */
        {35, 220},          /* Blast: the fire */
        {40, 0},            /* who casts Curse */
        {100, 40},          /* Light */
        {45, 0},            /* Magic Shield */
        {45, 0},            /* Identify */
        {55, 0},            /* Recall */
        {65, 0},            /* Guardian Angel */
        {55, 40},           /* Heal: its pulse */
        {50, 40},           /* Dispel Magic: its ring bursts */
        {40, 0},            /* who casts Stun */
        {50, 0},            /* who casts Blast */
        {50, 40},           /* a Dispel that harms */
        {40, 0},            /* who casts it */
        {40, 160},          /* Recall's arrival: the column of light */
        {40, 0},            /* a new ghost */
        {0, 0},             /* Warcry: that is sound */
        {35, 220},          /* Blast's kill */
        {40, 0},            /* the transfer */
        {40, 0},            /* the ghost's leaving */
        {0, 0},             /* a warcry's victim */
        {55, 0},            /* where a teleport left */
        {45, 0},            /* who uses the staff */
        {30, 180},          /* an undead it hits */
        {30, 180},          /* the staff's kill */
        {35, 0},            /* turning purple */
        {55, 0},            /* a shrine's mana */
        {55, 0},            /* back to Skua */
        {55, 0},            /* calling on Skua */
        {50, 0},            /* a Shadow of Peace comes */
};
static_assert(sizeof shines / sizeof shines[0] == SPELL_VISUAL_SKUA_SUMMON + 1);
static constexpr color_t WISPS = 0x90E8D8; /* the glow of those without a circle */

/* what falls on somebody: the harmful ones */
static bool falls(int kind)
{
    return kind == SPELL_VISUAL_CURSE || kind == SPELL_VISUAL_STUN || kind == SPELL_VISUAL_BLAST ||
           kind == SPELL_VISUAL_DISPEL_HARM || kind == SPELL_VISUAL_WARCRY_HIT || kind == SPELL_VISUAL_UNDEAD_HIT ||
           kind == SPELL_VISUAL_PURPLE || kind == SPELL_VISUAL_SKUA;
}

/* the lasting protections, and a ghost that comes: a glowing edge round them */
static bool has_outline(int kind)
{
    return kind == SPELL_VISUAL_PROTECT || kind == SPELL_VISUAL_ENHANCE || kind == SPELL_VISUAL_MSHIELD ||
           kind == SPELL_VISUAL_GUARDIAN || kind == SPELL_VISUAL_LIGHT || kind == SPELL_VISUAL_BLESS ||
           kind == SPELL_VISUAL_GHOST || kind == SPELL_VISUAL_SKUA_SUMMON;
}

/* ---- the brushes ---- */

void SpellPictures::stick(float xa, float ya, float xb, float yb, float wd, color_t colour, int alpha)
{
    const float dx = xb - xa, dy = yb - ya, len = sqrtf(dx * dx + dy * dy);

    if (len > 0.01f) {
        q_.turned(PLAIN_COLOUR, (xa + xb) / 2, (ya + yb) / 2, wd, len + 0.5f, dx / len, -dy / len, colour, alpha);
    }
}

void SpellPictures::bar(float xa, float ya, float xb, float yb, float wd, color_t colour, float alpha)
{
    if (alpha > 0.0f) {
        stick(xa, ya, xb, yb, wd, colour, (int)(std::min(alpha, 1.0f) * 255.0f));
    }
}

void SpellPictures::line(float xa, float ya, float xb, float yb, float alpha)
{
    bar(xa, ya, xb, yb, 2.8f, glow, alpha * 0.4f);
    bar(xa, ya, xb, yb, 1.1f, head, alpha);
}

void SpellPictures::blob(float x, float y, float w, float h, color_t colour, float alpha)
{
    if (alpha <= 0.0f) {
        return;
    }
    q_.blend = Blend::Add;
    q_.fx = SPELL_GLOW;
    q_.quad(PLAIN_COLOUR, x - w / 2, y - h / 2, w, h, 0, 0, 1, 1, colour, (int)(std::min(alpha, 1.0f) * 255.0f));
    q_.blend = Blend::Normal;
    q_.fx = SPELL_PLAIN;
}

/* a level ring round x, y: the half of it that this pass draws */
void SpellPictures::ring(float x, float y, float rx, float ry, float alpha)
{
    const int sides = 28;

    for (int i = 0; i < sides; i++) {
        const float p = TAU * (float)i / (float)sides, q = TAU * (float)(i + 1) / (float)sides;

        if ((sinf((p + q) / 2) > 0.0f) == front_) {
            line(x + rx * cosf(p), y + ry * sinf(p), x + rx * cosf(q), y + ry * sinf(q), alpha);
        }
    }
}

/* the runes, 3 x 4 pixels each (a row per three bits, the top row first) */
static constexpr unsigned short runes[] = {05272, 02722, 05255, 07427, 02757, 06426, 07252, 04654};

void SpellPictures::rune(int which, float x, float y, color_t colour, int alpha)
{
    for (int row = 0; row < 4; row++) {
        for (int column = 0; column < 3; column++) {
            if (runes[which & 7] & (1u << ((3 - row) * 3 + (2 - column)))) {
                q_.quad(PLAIN_COLOUR, x + (float)column, y + (float)row, 1, 1, 0, 0, 1, 1, colour, alpha);
            }
        }
    }
}

/* a few whole pixels of one colour */
void SpellPictures::pixels(float x, float y, int w, int h, color_t colour, float alpha)
{
    if (alpha > 0.0f && w > 0 && h > 0) {
        q_.quad(PLAIN_COLOUR, floorf(x), floorf(y), (float)w, (float)h, 0, 0, 1, 1, colour,
                (int)(std::min(alpha, 1.0f) * 255.0f));
    }
}

/* a mote of a ghost: a bright square with a dark edge below it, and what it leaves on its way (from: where it was) */
void SpellPictures::mote(float x, float y, float from_x, float from_y, int size, float alpha)
{
    for (int k = 3; k >= 1; k--) {
        const float back = (float)k / 3.0f;

        pixels(x + (from_x - x) * back, y + (from_y - y) * back, 1, 1, glow, alpha * (0.75f - 0.2f * (float)k));
    }
    pixels(x, y + 1.0f, size, size, 0x286058, alpha * 0.6f);
    pixels(x, y, size, size, head, alpha);
}

/* ---- what all have ---- */

/* two rings with runes between them and a pentagram inside, lying flat (an ellipse twice as wide as tall) and slowly
   turning. It is drawn over the floor, not added to it, with a darker line under each bright one so it shows on pale
   floors too */
void SpellPictures::circle(float cy, float alpha, const Colours &c)
{
    if (alpha <= 0.0f) {
        return;
    }
    const float angle = 0.9f * t;
    const color_t core = c.core, edge = c.edge;
    const float rx = 18.0f, ry = 9.0f, inner = 0.64f;
    const int a = (int)(alpha * 255.0f);
    q_.blend = Blend::Add; /* a faint light inside the circle */
    q_.fx = SPELL_GLOW;
    q_.quad(PLAIN_COLOUR, cx - rx - 4.0f, cy - ry - 3.0f, 2 * rx + 8, 2 * ry + 6, 0, 0, 1, 1, core, a / 5);
    q_.blend = Blend::Normal;
    q_.fx = SPELL_PLAIN;
    for (int pass = 0; pass < 2; pass++) { /* the dark under-lines first, then the bright ones */
        const float wd = pass ? 1.0f : 2.2f;
        const color_t col = pass ? core : edge;
        const int al = pass ? a : a * 2 / 3;
        const int sides = 40;
        for (float r : {1.0f, inner}) {
            for (int i = 0; i < sides; i++) {
                const float p = TAU * (float)i / (float)sides, q = TAU * (float)(i + 1) / (float)sides;
                stick(cx + rx * r * cosf(p), cy + ry * r * sinf(p), cx + rx * r * cosf(q), cy + ry * r * sinf(q), wd,
                      col, al);
            }
        }
        for (int i = 0; i < 5; i++) { /* the pentagram: every second corner of the five on the inner ring */
            const float p = angle + TAU * (float)i / 5.0f, q = angle + TAU * (float)(i + 2) / 5.0f;
            stick(cx + rx * inner * cosf(p), cy + ry * inner * sinf(p), cx + rx * inner * cosf(q),
                  cy + ry * inner * sinf(q), wd, col, al);
        }
    }
    /* its eight runes, going round with the star */
    const int count = (int)(sizeof runes / sizeof runes[0]);
    for (int i = 0; i < count; i++) {
        const float p = angle + TAU * (float)i / (float)count;
        const float r = (1.0f + inner) / 2;
        const float x = floorf(cx + rx * r * cosf(p)) - 1.0f, y = floorf(cy + ry * r * sinf(p)) - 2.0f;
        rune(i, x, y, core, a);
    }
}

/* the light the sparks move in */
void SpellPictures::glow_round(float alpha, const Colours &c)
{
    if (alpha <= 0.0f) {
        return;
    }
    const int al = (int)(alpha * (front_ ? 0.12f : 0.4f) * 255.0f);

    q_.fx = SPELL_GLOW;
    if (c.shade) {
        q_.blend = Blend::Subtract;
        q_.quad(PLAIN_COLOUR, cx - 22.0f, top - 8.0f, 44, 76, 0, 0, 1, 1, c.shade, al);
    }
    q_.blend = Blend::Add;
    q_.quad(PLAIN_COLOUR, cx - 22.0f, top - 8.0f, 44, 76, 0, 0, 1, 1, c.glow, al);
    q_.blend = Blend::Normal;
    q_.fx = SPELL_PLAIN;
}

/* each spark has its own spot on the floor, starting time, speed and length */
void SpellPictures::sparks(bool fall, const Colours &c)
{
    const int count = 28;

    for (int i = 0; i < count; i++) {
        const unsigned n = (unsigned)i;
        const float ang = TAU * ((float)i + 0.7f * noise(n, 1u)) / (float)count * 11.0f;
        const float depth = sinf(ang);

        if ((depth > 0.0f) != front_) {
            continue;
        }
        const float born = 1.25f * (float)i / (float)count, life = 0.55f + 0.25f * noise(n, 2u);
        const float u = (t - born) / life; /* 0..1 on its way */

        if (u <= 0.0f || u >= 1.0f) {
            continue;
        }
        const float r = 9.0f + 13.0f * noise(n, 3u);
        const float x = floorf(cx + r * cosf(ang));
        const float ground = feet + 0.5f * r * depth, above = top + 2.0f + 0.5f * r * depth;
        const float from = fall ? above : ground;
        const float way = fall ? ground - above : 34.0f + 22.0f * noise(n, 4u); /* how far it goes */
        const float y = floorf(fall ? from + u * way : from - u * way);
        const float al = ramp(0.0f, 0.12f, u) * (1.0f - ramp(0.6f, 1.0f, u)) * (front_ ? 1.0f : 0.75f) * 255.0f;
        const float tail = std::min(fabsf(y - from), 7.0f + 6.0f * noise(n, 5u));
        const int parts = 4;

        for (int k = 0; k < parts; k++) { /* the tail behind the head, fainter the further from it */
            const float len = tail / (float)parts, fade = 1.0f - (float)k / (float)parts;
            const float part = fall ? y - (float)(k + 1) * len : y + 2.0f + (float)k * len;

            q_.quad(PLAIN_COLOUR, x, part, 1, len, 0, 0, 1, 1, c.tail, (int)(al * fade * 0.85f));
        }
        q_.blend = Blend::Add;
        q_.fx = SPELL_GLOW;
        q_.quad(PLAIN_COLOUR, x - 3.0f, y - 3.0f, 7, 8, 0, 0, 1, 1, c.light, (int)(al * 0.55f));
        q_.blend = Blend::Normal;
        q_.fx = SPELL_PLAIN;
        q_.quad(PLAIN_COLOUR, x, y, 1, 2, 0, 0, 1, 1, c.head, (int)al); /* the bright head */
    }
}

/* a glowing edge round the character's sprite, drawn behind it: its shape in one colour, pushed a few pixels out all
   round: a faint wide edge, then a bright thin one */
void SpellPictures::outline(const Texture &body, Foot foot, float alpha, color_t inner, color_t outer)
{
    if (!body.gpu || alpha <= 0.0f) {
        return;
    }
    const float x = (float)(foot.x - body.w / 32 * 16), y = (float)(foot.y - body.h / 32 * 32);

    q_.blend = Blend::Normal;
    q_.fx = SPELL_SHAPE;
    for (int far = 3; far >= 1; far--) {
        const int steps = far == 1 ? 8 : 16;
        const int a = (int)(alpha * (far == 1 ? 150.0f : far == 2 ? 50.0f : 22.0f));

        for (int i = 0; i < steps; i++) {
            const float p = TAU * (float)i / (float)steps;

            q_.quad(body, x + (float)far * cosf(p), y + (float)far * sinf(p), (float)body.w, (float)body.h, 0, 0, 1, 1,
                    far == 1 ? inner : outer, a);
        }
    }
    q_.fx = SPELL_PLAIN;
}

void SpellPictures::draw(int kind, int age16, bool front, Foot foot, const Texture &body)
{
    q_.program = Program::Spells;
    q_.fx = SPELL_PLAIN;
    draw_parts(kind, age16, front, foot, body);
    q_.program = Program::Sprites;
}

void SpellPictures::draw_parts(int kind, int age16, bool front, Foot foot, const Texture &body)
{
    const bool casting = (kind & SPELL_VISUAL_CASTER) != 0; /* a good spell's caster: the circle and sparks only */

    kind &= ~SPELL_VISUAL_CASTER;
    if (kind <= SPELL_VISUAL_NONE || kind > SPELL_VISUAL_SKUA_SUMMON || kind == SPELL_VISUAL_BLAST_KILL) {
        return;
    }
    t = (float)age16 / (16.0f * 18.0f);
    cx = (float)foot.x;
    top = (float)(foot.y - 64);
    feet = top + 56.0f;
    chest = top + 32.0f;
    front_ = front;

    if (kind == SPELL_VISUAL_TRANSFER || kind == SPELL_VISUAL_GHOST_LEAVE) { /* no circle and no sparks, only motes */
        glow = WISPS;
        head = 0xF4FFFC;
        if (kind == SPELL_VISUAL_TRANSFER && !front) {
            outline(body, foot, shown(0.7f, 1.1f, 1.5f, 2.0f, t), head, glow);
        }
        own_part(kind);
        return;
    }
    const Colours &c = colours[kind];
    const float there = shown(0.0f, 0.3f, 1.5f, 2.0f, t);
    const bool fall = falls(kind);

    glow = c.glow;
    head = c.head;
    if (!front && !fall) {
        circle(feet, there, c);
    }
    glow_round(there, c);
    sparks(fall, c);
    if (front && fall) {
        circle(top + 2.0f, there, c);
    }
    if (kind == SPELL_VISUAL_STUN) {
        electricity(age16, c);
    }
    if (front && (kind == SPELL_VISUAL_BLAST || kind == SPELL_VISUAL_UNDEAD_HIT)) {
        fireball(kind == SPELL_VISUAL_UNDEAD_HIT);
    }
    if (casting) {
        return;
    }
    if (!front && has_outline(kind)) {
        outline(body, foot, shown(0.0f, 0.2f, 1.5f, 2.0f, t) * (0.85f + 0.15f * sinf(7.0f * t)), c.core, c.glow);
    }
    own_part(kind);
}

SpellLight SpellPictures::light(int kind, int age16)
{
    kind &= ~SPELL_VISUAL_CASTER;
    if (kind <= SPELL_VISUAL_NONE || kind > SPELL_VISUAL_SKUA_SUMMON) {
        return {};
    }
    const float t = (float)age16 / (16.0f * 18.0f);
    const Shine &s = shines[kind];
    float steady = s.steady * shown(0.0f, 0.3f, 1.5f, 2.0f, t);

    if (kind == SPELL_VISUAL_STUN) { /* gently: it must not flash */
        steady *= 0.8f + 0.2f * noise((unsigned)age16 >> 6, 41u);
    }
    return {steady + s.flash * ramp(0.0f, 0.08f, t) * (1.0f - ramp(0.2f, 1.1f, t)),
            s.flash > 50  ? 1.2f /* the fire, the column */
            : falls(kind) ? 2.7f
                          : 0.8f,
            colours[kind].glow ? colours[kind].glow : WISPS};
}

/* ---- what each kind has of its own ---- */

void SpellPictures::own_part(int kind)
{
    switch (kind) {
    case SPELL_VISUAL_IDENTIFY:
        scan();
        break;
    case SPELL_VISUAL_RECALL:
        spiral_away();
        break;
    case SPELL_VISUAL_RECALL_ARRIVE:
        arrive();
        break;
    case SPELL_VISUAL_HEAL:
        pulse();
        break;
    case SPELL_VISUAL_DISPEL:
    case SPELL_VISUAL_DISPEL_HARM:
        burst();
        break;
    case SPELL_VISUAL_CURSE:
        runes_down();
        break;
    case SPELL_VISUAL_GHOST:
    case SPELL_VISUAL_SKUA_SUMMON:
        runes_up();
        break;
    case SPELL_VISUAL_TRANSFER:
        transfer();
        break;
    case SPELL_VISUAL_GHOST_LEAVE:
        motes_away();
        break;
    case SPELL_VISUAL_WARCRY:
    case SPELL_VISUAL_WARCRY_HIT:
        sound_rings(kind == SPELL_VISUAL_WARCRY_HIT);
        break;
    default:
        break;
    }
}

/* Stun: thin electricity crackling round the body, broken rings that jump to a new shape every tick */
void SpellPictures::electricity(int age16, const Colours &c)
{
    const float alive = shown(0.0f, 0.1f, 1.6f, 2.0f, t), lit = alive * (front_ ? 1.0f : 0.6f);
    const unsigned int beat = (unsigned int)age16 >> 4;
    const int parts = 10;

    for (unsigned a = 0; a < 4; a++) {
        const float height = top + 16.0f + 12.0f * (float)a + 6.0f * (noise(beat, a, 1u) - 0.5f);
        const float from = TAU * noise(beat, a, 2u);
        const float span = 2.0f + 2.2f * noise(beat, a, 3u);
        const float tilt = 8.0f * (noise(beat, a, 4u) - 0.5f);

        along(
                parts,
                [&](int k) {
                    const float ang = from + span * (float)k / (float)parts;
                    const float jag = noise(beat, a, 10u + (unsigned)k) - 0.5f;

                    return PathPoint{cx + (14.0f + 5.0f * jag) * cosf(ang),
                                     height + 5.0f * sinf(ang) + tilt * cosf(ang) +
                                             6.0f * (noise(beat, a, 30u + (unsigned)k) - 0.5f),
                                     sinf(ang)};
                },
                [&](int, const PathPoint &p, const PathPoint &q) {
                    const float dx = q.x - p.x, dy = q.y - p.y, len = sqrtf(dx * dx + dy * dy);

                    if (((q.depth + p.depth) > 0.0f) == front_ && len > 0.01f) {
                        q_.turned(PLAIN_COLOUR, (p.x + q.x) / 2, (p.y + q.y) / 2, 2.6f, len + 1.0f, dx / len, -dy / len,
                                  c.glow, (int)(lit * 40.0f));
                        q_.turned(PLAIN_COLOUR, (p.x + q.x) / 2, (p.y + q.y) / 2, 1.0f, len + 0.5f, dx / len, -dy / len,
                                  c.head, (int)(lit * 120.0f));
                    }
                });
    }
}

/* Blast: a small ball of fire bursts open on the chest; the Staff of Kill Undead's is sickly green */
void SpellPictures::fireball(bool sickly)
{
    const float p = ramp(0.0f, 1.1f, t); /* the burst's progress */
    const float middle = top + 34.0f;
    /* the scorch: the ground under the character darkens and glows orange, then dies down */
    const float scorch = ramp(0.0f, 0.08f, t) * (1.0f - ramp(0.2f, 1.4f, t));

    if (scorch > 0.0f) {
        q_.fx = SPELL_GLOW;
        q_.blend = Blend::Subtract;
        q_.quad(PLAIN_COLOUR, cx - 14.0f, top + 48.0f, 28, 13, 0, 0, 1, 1, 0x305060, (int)(scorch * 200.0f));
        q_.blend = Blend::Add;
        q_.quad(PLAIN_COLOUR, cx - 14.0f, top + 48.0f, 28, 13, 0, 0, 1, 1, sickly ? 0x689010 : 0xFF5010,
                (int)(scorch * 90.0f));
    }
    q_.blend = Blend::Normal; /* the ball is drawn over the ground, not added to it: it stays fire on a pale floor */
    if (p < 1.0f) {
        q_.fx = SPELL_FIREBALL | ((unsigned int)(p * (float)SPELL_PROGRESS_STEPS) << SPELL_PROGRESS_AT);
        q_.quad(PLAIN_COLOUR, cx - 20.0f, middle - 20.0f, 40, 40, 0, 0, 1, 1, sickly ? 0x00FF00 : 0xFFFFFF, 255);
    }
    q_.fx = SPELL_PLAIN;
    for (unsigned i = 0; i < 10; i++) { /* sparks thrown outward that fall back */
        const float ang = TAU * noise(i, 1u), speed = 22.0f + 26.0f * noise(i, 2u);
        const float life = 0.45f + 0.35f * noise(i, 3u);
        const float u = t - 0.03f;

        if (u <= 0.0f || u >= life) {
            continue;
        }
        const float vx = cosf(ang) * speed, vy = sinf(ang) * speed * 0.7f - 16.0f;
        const float x = cx + vx * u, y = middle + vy * u + 45.0f * u * u; /* gravity */
        const float fade = 1.0f - ramp(0.5f * life, life, u);
        const float sx = vx, sy = vy + 90.0f * u, sl = sqrtf(sx * sx + sy * sy) + 0.01f;

        q_.turned(PLAIN_COLOUR, x, y, 1.2f, 3.5f, sx / sl, -sy / sl, sickly ? 0x98C020 : 0xFF8A1C,
                  (int)(fade * 255.0f));
    }
}

/* Identify: a ring scans head to feet and back */
void SpellPictures::scan(void)
{
    const float down = ramp(0.0f, 0.55f, t) - ramp(0.55f, 1.1f, t);

    if (t < 1.15f) {
        const float y = top + 6.0f + 50.0f * down;

        ring(cx, y, 15.0f, 5.0f, 1.0f);
        blob(cx, y, 34, 8, glow, 0.35f);
    }
}

/* Recall: streaks spiral in and up into a column */
void SpellPictures::spiral_away(void)
{
    const float alive = shown(0.0f, 0.15f, 1.7f, 2.0f, t);

    for (int s = 0; s < 3; s++) {
        along(
                12,
                [&](int k) {
                    const float u = std::max(0.0f, ramp(0.0f, 1.2f, t) - 0.03f * (float)(12 - k));
                    const float a = 9.0f * u + TAU * (float)s / 3.0f + 3.0f * t;
                    const float r = 24.0f * (1.0f - u) + 4.0f;

                    return PathPoint{cx + r * cosf(a), feet - 52.0f * u + 0.4f * r * sinf(a), sinf(a)};
                },
                [&](int k, const PathPoint &p, const PathPoint &q) {
                    if ((q.depth + p.depth > 0.0f) == front_) {
                        line(p.x, p.y, q.x, q.y, alive * (float)k / 12.0f);
                    }
                });
    }
    const float column = shown(1.0f, 1.3f, 1.6f, 2.0f, t);

    if (front_) {
        blob(cx, top + 16.0f, 16, 96, glow, column);
        blob(cx, top + 16.0f, 5, 90, head, column);
    }
}

/* Recall's arrival: a column of light closes up and a ring spreads over the floor */
void SpellPictures::arrive(void)
{
    const float out = ramp(0.0f, 0.8f, t), column = 1.0f - ramp(0.1f, 0.7f, t);

    ring(cx, feet, 4.0f + 30.0f * out, 2.0f + 15.0f * out, 1.0f - ramp(0.4f, 0.9f, t));
    if (front_) {
        blob(cx, top + 10.0f, 4 + 36 * column, 110, glow, column);
        blob(cx, top + 10.0f, 2 + 10 * column, 100, head, column);
    }
}

/* Heal: one pulse from the chest */
void SpellPictures::pulse(void)
{
    if (front_) {
        const float out = ramp(0.0f, 0.5f, t);

        blob(cx, chest, 8 + 44 * out, 8 + 44 * out, glow, (1.0f - out) * 0.9f);
    }
}

/* Dispel: a ring bursts outward and breaks apart */
void SpellPictures::burst(void)
{
    const float out = ramp(0.1f, 1.3f, t), apart = ramp(0.3f, 1.2f, t);
    const float al = ramp(0.0f, 0.1f, t) * (1.0f - ramp(1.0f, 1.6f, t));
    const int pieces = 18;

    for (int i = 0; i < pieces; i++) {
        /* each piece drifts its own way off the ring and shortens, so gaps open between them */
        const unsigned n = (unsigned)i;
        const float mid = TAU * ((float)i + 0.5f) / (float)pieces;

        if ((sinf(mid) > 0.0f) != front_) {
            continue;
        }
        const float half = TAU / (float)pieces * 0.5f * (1.0f - 0.65f * apart);
        const float r = 6.0f + 30.0f * out + 9.0f * apart * (noise(n, 11u) - 0.5f);
        const float lift = 12.0f * apart * (noise(n, 12u) - 0.5f);
        const float turn = 0.7f * apart * (noise(n, 13u) - 0.5f);
        const float mx = cx + r * cosf(mid), my = chest + lift + 0.4f * r * sinf(mid);

        along(
                2,
                [&](int k) {
                    const float a = mid + half * (float)(k - 1);
                    const float ox = cx + r * cosf(a) - mx, oy = chest + lift + 0.4f * r * sinf(a) - my;

                    return PathPoint{mx + ox * cosf(turn) - oy * sinf(turn), my + ox * sinf(turn) + oy * cosf(turn), 0};
                },
                [&](int, const PathPoint &p, const PathPoint &q) {
                    bar(p.x, p.y, q.x, q.y, 3.4f, glow, al * 0.55f);
                    bar(p.x, p.y, q.x, q.y, 1.4f, head, al);
                });
    }
}

/* Curse: its runes come down from the circle and sink into him */
void SpellPictures::runes_down(void)
{
    for (int i = 0; i < 12; i++) {
        const unsigned n = (unsigned)i;
        const float u = (t - 0.15f - 0.1f * (float)i) / 0.6f, a = TAU * noise(n, 61u);

        if (u <= 0.0f || u >= 1.0f || (sinf(a) > 0.0f) != front_) {
            continue;
        }
        const float in = 1.0f - 0.6f * ramp(0.4f, 1.0f, u);
        const float x = floorf(cx + 14.0f * in * cosf(a)) - 1.0f, y = floorf(top + 4.0f + 38.0f * u + 5.0f * sinf(a));
        const float al = ramp(0.0f, 0.15f, u) * (1.0f - ramp(0.8f, 1.0f, u));

        rune(i, x + 1.0f, y + 1.0f, 0x300000, (int)(al * 230.0f));
        rune(i, x, y, head, (int)(al * 255.0f));
        pixels(x + 1.0f, y - 4.0f, 1, 3, glow, al * 0.6f);
    }
}

/* a new ghost, a Shadow of Peace: the circle's runes leave it and rise into the ghost */
void SpellPictures::runes_up(void)
{
    for (int i = 0; i < 12; i++) {
        const unsigned n = (unsigned)i;
        const float u = (t - 0.15f - 0.1f * (float)i) / 0.7f, a = TAU * noise(n, 81u);

        if (u <= 0.0f || u >= 1.0f || (sinf(a) > 0.0f) != front_) {
            continue;
        }
        const float in = 1.0f - 0.7f * ramp(0.3f, 1.0f, u);
        const float x = floorf(cx + 15.0f * in * cosf(a)) - 1.0f, y = floorf(feet + 7.0f * in * sinf(a) - 44.0f * u);
        const float al = ramp(0.0f, 0.15f, u) * (1.0f - ramp(0.8f, 1.0f, u));

        rune(i, x + 1.0f, y + 1.0f, 0x285048, (int)(al * 200.0f));
        rune(i, x, y, head, (int)(al * 255.0f));
        pixels(x + 1.0f, y + 5.0f, 1, 3, glow, al * 0.6f);
    }
}

/* a ghost's transfer: motes stream in from all round to the chest, then a pulse */
void SpellPictures::transfer(void)
{
    for (int i = 0; i < 22; i++) {
        const unsigned n = (unsigned)i;
        const float a = TAU * noise(n, 31u);
        const float u = (t - 0.04f * (float)i) / 0.6f;

        if (u <= 0.0f || u >= 1.0f || (sinf(a) > 0.0f) != front_) {
            continue;
        }
        const float far = 34.0f + 20.0f * noise(n, 32u);
        const float sx = cx + far * cosf(a), sy = chest - 34.0f * noise(n, 33u) + 0.4f * far * sinf(a);
        const float in = u * u, before = std::max(0.0f, u - 0.16f) * std::max(0.0f, u - 0.16f); /* faster as it nears */

        mote(sx + (cx - sx) * in, sy + (chest - sy) * in, sx + (cx - sx) * before, sy + (chest - sy) * before,
             i % 3 ? 1 : 2, ramp(0.0f, 0.25f, u));
    }
    const float out = ramp(0.9f, 1.4f, t);

    if (front_ && out > 0.0f && out < 1.0f) {
        blob(cx, chest, 10 + 46 * out, 14 + 50 * out, glow, 1.0f - out);
    }
}

/* the ghost goes up and away in motes */
void SpellPictures::motes_away(void)
{
    if (front_) {
        blob(cx, chest, 28, 56, glow, 0.7f * (1.0f - ramp(0.1f, 1.0f, t)));
    }
    for (int i = 0; i < 30; i++) {
        const unsigned n = (unsigned)i;
        const float u = (t - 0.03f * (float)i) / 0.9f, a = TAU * noise(n, 41u);

        if (u <= 0.0f || u >= 1.0f || (sinf(a) > 0.0f) != front_) {
            continue;
        }
        const float base = feet - 44.0f * noise(n, 42u), before = std::max(0.0f, u - 0.12f);
        const auto x = [&](float v) {
            return cx + (5.0f + 11.0f * v) * cosf(a);
        };

        mote(x(u), base - 60.0f * u, x(before), base - 60.0f * before, i % 3 ? 1 : 2,
             ramp(0.0f, 0.1f, u) * (1.0f - ramp(0.5f, 1.0f, u)));
    }
}

/* Warcry: rings of sound spread out at shoulder height; on who is frightened they close in (and stay on his tile) */
void SpellPictures::sound_rings(bool closing)
{
    for (int i = 0; i < 3; i++) {
        const float u = (t - 0.22f * (float)i) / 0.9f;

        if (u <= 0.0f || u >= 1.0f) {
            continue;
        }
        const float rad = closing ? 8.0f + 16.0f * (1.0f - u) : 8.0f + 70.0f * u;
        const float al = closing ? ramp(0.0f, 0.5f, u) : 1.0f - ramp(0.4f, 1.0f, u);

        for (int k = 0; k < 40; k++) {
            const float p = TAU * (float)k / 40.0f, q = TAU * (float)(k + 1) / 40.0f;

            if ((sinf((p + q) / 2) > 0.0f) == front_) {
                const float xa = cx + rad * cosf(p), ya = top + 28.0f + 0.4f * rad * sinf(p);
                const float xb = cx + rad * cosf(q), yb = top + 28.0f + 0.4f * rad * sinf(q);

                bar(xa, ya, xb, yb, closing ? 2.4f : 3.6f, closing ? 0x500018 : 0x503008, al * 0.7f);
                bar(xa, ya, xb, yb, closing ? 1.0f : 1.6f, glow, al);
            }
        }
    }
}
