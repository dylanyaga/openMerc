// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

#version 450
// The weathers that lie over the view as sheets: one quad over the window's tiles for each (GpuRenderer::weather). v_uv
// is the position in the grid. What falls or rises is falling.vert's.
#extension GL_GOOGLE_include_directive : require
#include "fragment.glsl"
#include "grid.glsl"
#include "stands.glsl"
#include "light.glsl"
#include "light_map.glsl"

vec2 tile; // where this pixel lies on the ground: the tile of the window, with its fraction

// half a step of noise per pixel, so that soft edges do not band
float grain()
{
    return (hash(gl_FragCoord.xy) - 0.5) / 255.0;
}

// The fog: a slow drifting noise that lies on the world thins and thickens it, so it reads as a bank of mist on the
// ground.
vec4 fog()
{
    vec2 at = place(tile);
    float open = reaches(grid_between(at, false)); // (not pushed about: a sheltered tile stays clear up to its edge)
    if (open <= 0.0) {
        return vec4(0.0);
    }
    vec2 wt = tile + g.world;
    // the place the density is read from is pushed about by a slow noise, so a zone's edge wanders like a bank of mist
    // and is not a straight line along the tiles
    vec2 warp = vec2(smooth_noise(wt / 3.0 + g.time * vec2(0.03, -0.02)),
                     smooth_noise(wt / 3.0 + 31.0 - g.time * vec2(0.02, 0.025))) - 0.5;
    vec4 here = grid_between(at + warp * 2.5, true);
    if (here.g <= 0.0) {
        return vec4(0.0);
    }
    // the light blurred over about three tiles (GpuRenderer::grid_picture): the server's light changes in whole steps
    // from tile to tile and would show as straight-edged terraces
    float bright = brightness(here.b * 15.0);
    float n = 0.65 * smooth_noise(wt / 4.0 + g.time * vec2(0.035, 0.02)) +
              0.35 * smooth_noise(wt / 1.6 - g.time * vec2(0.02, 0.05) + 17.0);
    float a = clamp(here.g * (0.5 + 1.0 * n), 0.0, 0.92) * bright * open; // none over ground in the dark
    return vec4(vec3(0.784, 0.816, 0.831) * bright, a + grain());
}

// The shadows of clouds: a noise laid over the world and carried along by the wind makes their shapes; the cover moves
// the level above which the noise is cloud, so more cover is more and bigger shadows. None at night (no light to shade).
vec4 clouds()
{
    vec4 here = grid_between(place(tile), true);
    float cover = here.g;
    if (cover <= 0.0 || reaches(here) <= 0.0) {
        return vec4(0.0);
    }
    vec2 wt = tile + g.world;
    float n = 0.6 * smooth_noise(wt / 9.0 + g.cloud / 3.0) + 0.4 * smooth_noise(wt / 4.5 + g.cloud / 2.0 + 9.0);
    float edge = 0.75 - 0.5 * cover;
    float a = smoothstep(edge, edge + 0.18, n) * 0.42;
    a += (1.0 - a) * 0.3 * cover * cover * cover * cover; // a heavy overcast dims everything
    a *= light(here) * smoothstep(0.0, 0.08, cover) * reaches(here);
    return vec4(0.0, 0.02, 0.06, a + grain());
}

// the light on what lies on the ground here: that of the floor under it, its shadows too
vec3 light_there(vec4 here, float least)
{
    if ((v_fx & WEATHER_LIGHTED) == 0u) {
        return vec3(max(light(here), least));
    }
    return max(lit_by(light_on_ground(on_the_floor(tile))) * texelFetch(shade, ivec2(gl_FragCoord.xy), 0).rgb, least);
}

// Puddles, where their noise is above the level of the wetness, with a paler rim where they are shallow
vec4 puddles()
{
    vec4 here = grid_between(tile, true);
    if (here.g <= 0.05 || reaches(here) <= 0.0) { // (puddle_mask: nothing on ground that is hardly wet)
        return vec4(0.0);
    }
    float n = puddle_noise(pixel_of_tile(tile + g.world));
    float level = puddle_level(here.g);
    float rim = 1.0 - smoothstep(level + 0.03, level + 0.11, n);
    vec3 col = mix(vec3(0.07, 0.10, 0.15), vec3(0.28, 0.33, 0.42), rim * 0.6) * light_there(here, 0.35);
    return vec4(col, puddle_mask(n, here.g) * 0.55 * reaches(here));
}

// Snow lying on the ground: it starts as patches where a noise over the ground is high, spreads and joins as the cover
// grows and ends as an even white blanket; a little blue shadow where it is thin, speckled so it does not look flat.
vec4 snow_ground()
{
    vec4 here = grid_between(tile, true);
    // none on a tile under a roof, cut at the tile's own edge (blending the shelter between tiles let the snow creep
    // half a tile into a room from the open ground beside its wall)
    if (here.g <= 0.0 || grid(floor(tile)).r >= 0.5) {
        return vec4(0.0);
    }
    vec2 pixel = pixel_of_tile(tile + g.world);
    vec2 t = tile + g.world;
    float n = 0.5 * smooth_noise(t * 0.9) + 0.3 * smooth_noise(t * 2.3 + 5.0) + 0.2 * smooth_noise(t * 6.0 + 11.0);
    float cover = here.g;
    float edge = mix(0.85, 0.0, sqrt(cover)); // noise above this is snow: the first flecks at once, all of it at full cover
    float m = smoothstep(edge, edge + 0.1, n) * smoothstep(0.0, 0.03, cover);
    float speckle = hash(floor(pixel / 2.0)) * 0.08;
    vec3 col = mix(vec3(0.80, 0.86, 0.95), vec3(0.96, 0.98, 1.0), smoothstep(0.2, 1.0, n)) - speckle;
    return vec4(col * light_there(here, 0.3), m * (0.6 + 0.35 * cover));
}

void main()
{
    tile = v_uv * grid_size();
    out_stand = vec4(0.0);
    switch (v_fx & WEATHER_KIND_MASK) {
    case WEATHER_FOG:
        out_col = fog();
        break;
    case WEATHER_CLOUDS:
        out_col = clouds();
        break;
    case WEATHER_PUDDLES:
        out_col = puddles();
        break;
    default:
        out_col = snow_ground();
        break;
    }
    out_col.rgb = with_gamma(out_col.rgb);
}
