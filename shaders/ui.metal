// shaders/ui.metal
//
// Clean-room Metal Shading Language (MSL) shaders for OpenTS4 2D overlays
// and Scaleform GFx sprite rendering.

#include <metal_stdlib>
using namespace metal;

struct UiIn {
    float2 pos   [[attribute(0)]];
    float4 color [[attribute(1)]];
};

struct UiOut {
    float4 position [[position]];
    float4 color;
};

vertex UiOut ui_vs_main(UiIn in [[stage_in]]) {
    UiOut out;
    out.position = float4(in.pos, 0.0, 1.0);
    out.color = in.color;
    return out;
}

fragment float4 ui_fs_main(UiOut in [[stage_in]]) {
    return in.color;
}

struct SpriteIn {
    float2 pos   [[attribute(0)]];
    float2 uv    [[attribute(1)]];
    float4 tint  [[attribute(2)]];
};

struct SpriteOut {
    float4 position [[position]];
    float2 uv;
    float4 tint;
};

vertex SpriteOut sprite_vs_main(SpriteIn in [[stage_in]]) {
    SpriteOut out;
    out.position = float4(in.pos, 0.0, 1.0);
    out.uv = in.uv;
    out.tint = in.tint;
    return out;
}

fragment float4 sprite_fs_main(
    SpriteOut in [[stage_in]],
    texture2d<float> tex [[texture(0)]],
    sampler samp [[sampler(0)]]
) {
    return tex.sample(samp, in.uv) * in.tint;
}
