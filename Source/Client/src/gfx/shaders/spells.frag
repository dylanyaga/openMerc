// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

#version 450
// The pictures of the spells (gfx/spell_pictures.h). Their colour and strength are the quad's.
#extension GL_GOOGLE_include_directive : require
#include "fragment.glsl"

// from the middle of the quad, -1..1
vec2 from_middle()
{
    return vec2(v_uv.x * 2.0 - 1.0, v_uv.y * 2.0 - 1.0);
}

// a soft blob of light with a longer tail below (a glow that is rising)
vec4 glow()
{
    vec2 e = from_middle();
    float tail = e.y > 0.0 ? 0.9 : 0.3;
    float k = exp(-(e.x * e.x / 0.3 + e.y * e.y / tail)) * (1.0 - smoothstep(0.55, 1.0, abs(e.x))) *
              (1.0 - smoothstep(0.55, 1.0, abs(e.y)));
    return vec4(v_col.rgb * k * v_col.a, 1.0);
}

// Blast's ball of fire bursting open, how far SPELL_PROGRESS says
vec4 fireball()
{
    vec2 e = from_middle();
    float p = float(v_fx >> SPELL_PROGRESS_AT) / float(SPELL_PROGRESS_STEPS);
    float r = length(e);
    float ang = atan(e.y, e.x);
    float wob = 0.5 + 0.5 * sin(ang * 5.0 + p * 6.0) * sin(ang * 3.0 - p * 4.0 + 1.0); // ragged flames
    float big = 0.15 + 0.85 * (1.0 - pow(1.0 - p, 2.5));                                // the ball slows as it grows
    float rr = r / max(big, 0.01) + (wob - 0.5) * 0.3;
    float body = (1.0 - smoothstep(0.5, 1.0, rr)) * pow(1.0 - p, 1.2);
    float heat = clamp(1.0 - rr, 0.0, 1.0);                                              // white-hot inside, red outside
    float ring = exp(-pow((rr - 0.97) / 0.13, 2.0)) * (1.0 - p);
    float flash = exp(-r * r / 0.06) * pow(max(1.0 - p * 5.0, 0.0), 2.0) * 2.0;
    // drawn over the ground (alpha blended), not added to it: fire added to a pale floor only turns it white
    float cover = clamp(body * 1.5 + ring * 0.9 + flash, 0.0, 1.0);
    vec3 col = mix(mix(vec3(0.75, 0.10, 0.02), vec3(1.0, 0.45, 0.06), clamp(heat * 2.0, 0.0, 1.0)),
                   vec3(1.0, 0.92, 0.55), clamp(heat * 2.0 - 1.0, 0.0, 1.0));
    col = mix(col, vec3(1.0, 0.97, 0.85), clamp(flash, 0.0, 1.0));
    if (v_col.r < 0.5) { // asked for in green: the same fire turned sickly
        col = vec3(col.g * 0.7, col.r * 0.72, col.b * 0.6);
    }
    return vec4(col, cover * (1.0 - smoothstep(0.85, 1.0, r)) * v_col.a);
}

void main()
{
    out_stand = vec4(0.0);
    switch (v_fx & SPELL_KIND_MASK) {
    case SPELL_GLOW:
        out_col = glow();
        break;
    case SPELL_SHAPE:
        out_col = vec4(v_col.rgb, picture(v_uv).a * v_col.a);
        break;
    case SPELL_FIREBALL:
        out_col = fireball();
        break;
    default:
        out_col = v_col;
        break;
    }
    out_col.rgb = with_gamma(out_col.rgb);
}
