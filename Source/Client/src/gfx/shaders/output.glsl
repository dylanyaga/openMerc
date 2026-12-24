// This file is part of 'Mercenaries of Astonia v2'
// Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
// All rights reserved.
//
// openMerc, the 2026 modernization: Dylan Yaga.
// If you use this version, please credit both: "based on the Mercenaries
// of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
// Non-commercial use only, as the original licence asks.

// What every fragment shader writes.
layout(location = 0) out vec4 out_col;
// where the thing that is seen at this pixel stands (canvas pixels at zoom 1), alpha 1 = something does; only while the
// world is drawn (GpuRenderer::draw_canvas), and what the weather over it reads as `stands`
layout(location = 1) out vec4 out_stand;

// F10's brightness, which goes for the whole canvas
vec3 with_gamma(vec3 colour)
{
    return min(colour * (g.gamma / 5000.0), 1.0);
}
