// shaders/scene.metal
//
// Clean-room Metal Shading Language (MSL) shaders for OpenTS4 3D world,
// object, and Sim rendering.
//
// Base visual parity pass targeting The Sims 4's bright, stylized look:
//   - Hemisphere sky/ground ambient lighting (warm sky, muted ground bounce)
//   - Key sun light + subtle cool fill light with wrap diffuse
//   - View-dependent Blinn-Phong specular highlights (materials & Sim hair/clothes)
//   - Subtle Fresnel rim light for clean silhouette separation
//   - Alpha cutout discard for foliage, curtains, and hair cards
//   - Soft horizon distance fog + gentle filmic tone curve

#include <metal_stdlib>
using namespace metal;

struct VsIn {
    float3 pos    [[attribute(0)]];
    float3 normal [[attribute(1)]];
    float2 uv     [[attribute(2)]];
};

struct VsOut {
    float4 position  [[position]];
    float3 world_pos;
    float3 world_n;
    float2 uv;
};

struct VsUniforms {
    float4x4 mvp;
    float4x4 model;
};

struct FsUniforms {
    float4 tint;
    float4 light_dir; // xyz = normalized sun direction, w = double_sided (1/0)
    float4 params;    // x = alpha_cutout (1/0), y = wireframe (1/0), z = spec_power, w = spec_strength
    float4 cam_pos;   // xyz = camera world position, w = fog_density
    float4 sky_color; // xyz = hemisphere sky ambient tint, w = exposure
    float4 gnd_color; // xyz = hemisphere ground bounce tint, w = unused
};

vertex VsOut vs_main(VsIn in [[stage_in]], constant VsUniforms& u [[buffer(0)]]) {
    VsOut out;
    float4 wp = u.model * float4(in.pos, 1.0);
    out.world_pos = wp.xyz;
    out.position = u.mvp * float4(in.pos, 1.0);
    float3x3 nmat = float3x3(u.model[0].xyz, u.model[1].xyz, u.model[2].xyz);
    out.world_n = normalize(nmat * in.normal);
    out.uv = in.uv;
    return out;
}

// Perturb the interpolated surface normal using a tangent-space normal map
// and screen-space derivatives (no tangent vertex attribute required).
float3 perturb_normal(float3 n, float3 world_pos, float2 uv, float3 map_n, float strength) {
    float3 q0 = dfdx(world_pos);
    float3 q1 = dfdy(world_pos);
    float2 st0 = dfdx(uv);
    float2 st1 = dfdy(uv);
    float det = st0.x * st1.y - st1.x * st0.y;
    if (abs(det) < 1e-8) {
        return n;
    }
    float3 t = normalize((q0 * st1.y - q1 * st0.y) / det);
    float3 b = normalize(cross(n, t));
    t = normalize(cross(b, n));
    float3 ts = normalize(float3(map_n.xy * strength, max(map_n.z, 0.05)));
    return normalize(t * ts.x + b * ts.y + n * ts.z);
}

fragment float4 fs_main(
    VsOut in [[stage_in]],
    constant FsUniforms& u [[buffer(0)]],
    texture2d<float> tex      [[texture(0)]],
    texture2d<float> norm_tex [[texture(1)]],
    texture2d<float> spec_tex [[texture(2)]],
    sampler samp [[sampler(0)]]
) {
    // Wireframe / debug solid pass bypasses lighting and textures.
    if (u.params.y > 0.5) {
        return u.tint;
    }

    float4 texel = tex.sample(samp, in.uv);
    float4 albedo = texel * u.tint;
    if (u.params.x > 0.5 && albedo.a < 0.5) {
        discard_fragment();
    }

    float3 n = normalize(in.world_n);
    float3 v = normalize(u.cam_pos.xyz - in.world_pos);
    float3 sun_dir = normalize(u.light_dir.xyz);

    // For double-sided cards (foliage, curtains, hair), flip normal toward camera.
    if (u.light_dir.w > 0.5 && dot(n, v) < 0.0) {
        n = -n;
    }

    // Apply tangent-space normal map (fallback 1x1 texture is neutral (0,0,1)).
    float3 raw_n = norm_tex.sample(samp, in.uv).xyz * 2.0 - 1.0;
    if (u.gnd_color.w > 0.5) {
        n = perturb_normal(n, in.world_pos, in.uv, raw_n, 0.85);
    }

    // 1. Hemisphere ambient: blends warm sky bounce (+Y) with soft ground bounce (-Y).
    float hemi = n.y * 0.5 + 0.5;
    float3 ambient = mix(u.gnd_color.rgb, u.sky_color.rgb, hemi);

    // 2. Stylized key sun light with gentle wrap diffuse (prevents harsh black shadows).
    float raw_ndl = dot(n, sun_dir);
    float wrap_ndl = saturate((raw_ndl + 0.22) / 1.22);
    float3 sun_color = float3(1.0, 0.96, 0.89);
    float3 diffuse = sun_color * wrap_ndl * 0.78;

    // 3. Soft cool opposite fill light so shadowed sides keep readable shape.
    float3 fill_dir = normalize(float3(-sun_dir.x, 0.35, -sun_dir.z));
    float fill_ndl = saturate(dot(n, fill_dir));
    float3 fill = float3(0.55, 0.68, 0.88) * fill_ndl * 0.16;

    // 4. View-dependent Blinn-Phong specular highlight driven by optional specular map.
    float4 spec_sample = spec_tex.sample(samp, in.uv);
    float spec_mask = spec_sample.r;
    float spec_power = (u.params.z > 1.0) ? u.params.z : 24.0;
    spec_power = mix(12.0, 64.0, spec_sample.g);
    float spec_strength = (u.params.w > 0.0) ? u.params.w : 0.14;
    float3 h = normalize(sun_dir + v);
    float spec = pow(saturate(dot(n, h)), spec_power) * saturate(raw_ndl * 3.0) * spec_strength * spec_mask;

    // 5. Subtle Fresnel rim light for clean Sims 4 silhouette separation.
    float fresnel = pow(1.0 - saturate(dot(n, v)), 3.5);
    float3 rim = u.sky_color.rgb * fresnel * 0.12;

    float3 lit = albedo.rgb * (ambient + diffuse + fill) + sun_color * spec + rim;

    // 6. Soft horizon fog blending distant geometry gently toward the daylight sky.
    float dist = length(in.world_pos - u.cam_pos.xyz);
    float fog_density = u.cam_pos.w;
    if (fog_density > 0.0) {
        float fog_factor = 1.0 - exp(-dist * fog_density);
        fog_factor = clamp(fog_factor, 0.0, 0.55);
        float3 fog_col = float3(0.56, 0.74, 0.92);
        lit = mix(lit, fog_col, fog_factor);
    }

    // 7. Gentle ACES-lite shoulder tone curve to preserve bright sunlit highlights.
    float exposure = (u.sky_color.w > 0.0) ? u.sky_color.w : 1.0;
    lit *= exposure;
    lit = (lit * (2.51 * lit + 0.03)) / (lit * (2.43 * lit + 0.59) + 0.14);
    lit = clamp(lit, 0.0, 1.0);

    return float4(lit, 1.0);
}
