/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "gfx/gpu_pipelines.h"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include "gfx/gpu_textures.h"
#include "gfx/shaders/sprite_shaders.h"

namespace {

SDL_GPUShader *make_shader(SDL_GPUDevice *device, SDL_GPUShaderStage stage, const unsigned char *code, size_t size,
                           int samplers, int uniforms)
{
    SDL_GPUShaderCreateInfo info = {};

    info.code = code;
    info.code_size = size;
    info.entrypoint = "main";
    info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    info.stage = stage;
    info.num_samplers = (Uint32)samplers;
    info.num_uniform_buffers = (Uint32)uniforms;
    return SDL_CreateGPUShader(device, &info);
}

template <size_t N> SDL_GPUShader *fragment(SDL_GPUDevice *device, const unsigned char (&code)[N])
{
    return make_shader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, code, N, GpuPipelines::SAMPLERS, 2);
}

template <size_t N>
SDL_GPUShader *vertex(SDL_GPUDevice *device, const unsigned char (&code)[N], int samplers, int uniforms)
{
    return make_shader(device, SDL_GPU_SHADERSTAGE_VERTEX, code, N, samplers, uniforms);
}

/* how each way of blending mixes what is drawn (src) with what is there (dst); only Normal changes the canvas's alpha */
SDL_GPUColorTargetBlendState blending(Blend how)
{
    SDL_GPUColorTargetBlendState b = {};

    b.enable_blend = true;
    b.color_blend_op = b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    b.src_color_blendfactor = b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    switch (how) {
    case Blend::Normal: /* straight alpha */
        b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        break;
    case Blend::Add:
        break;
    case Blend::Subtract:
        b.color_blend_op = SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
        break;
    case Blend::Multiply:
        b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_COLOR;
        break;
    case Blend::Darker:
        b.color_blend_op = SDL_GPU_BLENDOP_MIN;
        break;
    case Blend::Over:
        b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        break;
    }
    return b;
}

/* what the game draws with; under_weather: also in the world while weather lies over it, which wants to know where things
   stand */
constexpr struct {
    Program program;
    Blend blend;
    bool under_weather;
} usual[] = {{Program::Sprites, Blend::Normal, true},        /* nearly everything */
             {Program::Sprites, Blend::Over, false},         /* the world shown smaller than it is */
             {Program::Sprites, Blend::Multiply, false},     /* a bar: what is there made darker */
             {Program::Sprites, Blend::Add, false},          /* and then its colour */
             {Program::Weather, Blend::Normal, true},        /* fog and clouds; puddles and snow on the ground */
             {Program::Falling, Blend::Normal, true},        /* rain, snow, embers; the rings of the drops */
             {Program::Spells, Blend::Normal, true},         /* fire */
             {Program::Spells, Blend::Add, true},            /* light */
             {Program::Spells, Blend::Subtract, true},       /* and shade */
             {Program::Shadows, Blend::Darker, false},       /* on the ground */
             {Program::WallShadows, Blend::Multiply, true}}; /* and up the walls */

} // namespace

bool GpuPipelines::load_shaders(SDL_GPUDevice *device)
{
    device_ = device;
    quads_ = vertex(device, sprite_vert_spv, 0, 1);
    cells_ = vertex(device, falling_vert_spv, 1, 3);
    shadows_ = vertex(device, shadow_vert_spv, 0, 1);

    SDL_GPUShader *const looks[PROGRAMS] = {/* in the order of enum class Program */
                                            fragment(device, sprite_frag_spv), fragment(device, weather_frag_spv),
                                            fragment(device, spells_frag_spv), fragment(device, shadow_frag_spv),
                                            fragment(device, shadow_frag_spv), fragment(device, falling_frag_spv)};

    std::ranges::copy(looks, shaders_);
    return quads_ && cells_ && shadows_ && !std::ranges::count(shaders_, nullptr);
}

bool GpuPipelines::make_usual(void)
{
    for (const auto &u : usual) {
        if (!get(u.program, u.blend, false) || (u.under_weather && !get(u.program, u.blend, true))) {
            return false;
        }
    }
    late_ = 0;
    return make_light();
}

SDL_GPUGraphicsPipeline *GpuPipelines::get(Program program, Blend blend, bool with_stands)
{
    SDL_GPUGraphicsPipeline *&p = made_[with_stands][(int)program][(int)blend];

    if (!p) {
        p = make(program, blend, with_stands);
        late_++;
    }
    return p;
}

SDL_GPUGraphicsPipeline *GpuPipelines::make(Program program, Blend blend, bool with_stands) const
{
    static constexpr SDL_GPUVertexBufferDescription corners = {
            .slot = 0, .pitch = sizeof(QuadBatch::Vertex), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX};
    static constexpr SDL_GPUVertexAttribute members[] = {
            /* by location in sprite.vert */
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(QuadBatch::Vertex, x)},
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(QuadBatch::Vertex, u)},
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(QuadBatch::Vertex, r)},
            {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, offsetof(QuadBatch::Vertex, fx)},
            {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(QuadBatch::Vertex, stand_x)},
            {5, 0, SDL_GPU_VERTEXELEMENTFORMAT_INT, offsetof(QuadBatch::Vertex, layer)}};
    const bool on_ground = program == Program::Shadows;
    SDL_GPUGraphicsPipelineCreateInfo pi = {};
    SDL_GPUColorTargetDescription target[2] = {};

    pi.vertex_shader = program == Program::Falling                    ? cells_
                       : on_ground || program == Program::WallShadows ? shadows_
                                                                      : quads_;
    pi.fragment_shader = shaders_[(int)program];
    if (program != Program::Falling) { /* (whose shader makes its own corners) */
        pi.vertex_input_state = {&corners, 1, members, (Uint32)std::size(members)};
    }
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    target[0].format = on_ground ? SHADE : GpuTextures::FORMAT;
    target[0].blend_state = blending(blend);
    /* the last thing drawn that is not see-through there (the shader's alpha is 0 or 1); light stands nowhere */
    target[1].format = STANDS;
    target[1].blend_state = blending(Blend::Normal);
    target[1].blend_state.enable_color_write_mask = blend != Blend::Normal;
    pi.target_info.color_target_descriptions = target;
    pi.target_info.num_color_targets = with_stands ? 2 : 1;
    return SDL_CreateGPUGraphicsPipeline(device_, &pi);
}

bool GpuPipelines::make_light(void)
{
    SDL_GPUGraphicsPipelineCreateInfo pi = {};
    SDL_GPUColorTargetDescription target[2] = {};

    pi.vertex_shader = vertex(device_, light_vert_spv, 0, 1);
    pi.fragment_shader = fragment(device_, light_frag_spv);
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    for (SDL_GPUColorTargetDescription &t : target) {
        t.format = STANDS;
        t.blend_state = blending(Blend::Add);
        t.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    }
    pi.target_info.color_target_descriptions = target;
    pi.target_info.num_color_targets = 2;
    if (pi.vertex_shader && pi.fragment_shader) {
        light_ = SDL_CreateGPUGraphicsPipeline(device_, &pi);
    }
    SDL_ReleaseGPUShader(device_, pi.vertex_shader);
    SDL_ReleaseGPUShader(device_, pi.fragment_shader);
    return light_ != nullptr;
}

void GpuPipelines::close(void)
{
    for (auto &programs : made_) {
        for (auto &blends : programs) {
            for (SDL_GPUGraphicsPipeline *p : blends) {
                SDL_ReleaseGPUGraphicsPipeline(device_, p);
            }
        }
    }
    SDL_ReleaseGPUGraphicsPipeline(device_, light_);
    for (SDL_GPUShader *shader : {quads_, cells_, shadows_}) {
        SDL_ReleaseGPUShader(device_, shader);
    }
    for (SDL_GPUShader *shader : shaders_) {
        SDL_ReleaseGPUShader(device_, shader);
    }
    *this = GpuPipelines();
}
