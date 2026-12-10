// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

// Internal to UiBackendWebGPU. WGSL port of the SDF shape and SDF text shaders of UiBackendDX12
// (UiBackendDX12Shaders.h). Keep the two in step: both backends must draw the same pixels.
//
// One module serves all four pipelines through two override constants:
//   WORLD_SPACE  false: canvas pixels map straight to the viewport.  true: u.canvasToScreen projects them, and the
//                batch clip rect is applied in the fragment shader because scissor rects cannot follow a 3D canvas.
//   SDF_TEXT     false: rounded box / border / shadow / dot-grid shapes (vertex sdfCoord.z selects the mode).
//                true: 4-tap supersampled SDF glyphs with optional outline (sdfParams.x) and soft shadow (sdfCoord.z).
//
// Vertex colours arrive as sRGB bytes and are converted to linear here, so blending happens in linear light on the
// sRGB view of the render target.
//
// WGSL only allows texture sampling and derivatives in uniform control flow. Branches on override constants are
// uniform, branches on vertex data are not, so every sample and fwidth() runs before the per-mode branches and the
// shaders discard at the very end.

namespace plUiWebGPU
{
  inline constexpr const char* kUiShaderSource = R"(
override WORLD_SPACE : bool = false;
override SDF_TEXT : bool = false;

struct UiDrawConstants
{
  canvasToScreen : mat4x4f,
  clipRect : vec4f,
  viewportParams : vec4f,
};

@group(0) @binding(0) var<uniform> u : UiDrawConstants;
@group(1) @binding(0) var baseTexture : texture_2d<f32>;
@group(1) @binding(1) var baseSampler : sampler;

struct VsIn
{
  @location(0) position : vec3f,
  @location(1) texCoord0 : vec2f,
  @location(2) color0 : vec4f,
  @location(3) sdfCoord : vec4f,
  @location(4) sdfParams : vec4f,
  @location(5) sdfRadii : vec4f,
  @location(6) colorB : vec4f,
};

struct VsOut
{
  @builtin(position) position : vec4f,
  @location(0) texCoord0 : vec2f,
  @location(1) color0 : vec4f,
  @location(2) sdfCoord : vec4f,
  @location(3) sdfParams : vec4f,
  @location(4) sdfRadii : vec4f,
  @location(5) colorB : vec4f,
  @location(6) canvasPos : vec2f,
};

fn srgbChannelToLinear(c : f32) -> f32
{
  return select(pow(max(c / 1.055 + 0.0521327, 0.0), 2.4), c / 12.92, c < 0.04045);
}

fn srgbToLinear(c : vec3f) -> vec3f
{
  return vec3f(srgbChannelToLinear(c.r), srgbChannelToLinear(c.g), srgbChannelToLinear(c.b));
}

@vertex
fn vsMain(input : VsIn) -> VsOut
{
  var output : VsOut;

  if (WORLD_SPACE)
  {
    output.position = u.canvasToScreen * vec4f(input.position.xy, 0.0, 1.0);
  }
  else
  {
    let screenPosition = (input.position.xy * u.viewportParams.xy) * vec2f(2.0, -2.0) + vec2f(-1.0, 1.0);
    output.position = vec4f(screenPosition, input.position.z, 1.0);
  }

  output.canvasPos = input.position.xy;
  output.texCoord0 = input.texCoord0;
  output.color0 = vec4f(srgbToLinear(input.color0.rgb), input.color0.a);
  output.sdfCoord = input.sdfCoord;
  output.sdfParams = input.sdfParams;
  output.sdfRadii = input.sdfRadii;
  output.colorB = vec4f(srgbToLinear(input.colorB.rgb), input.colorB.a);
  return output;
}

fn roundedBoxSdf(p : vec2f, halfSize : vec2f, radii : vec4f) -> f32
{
  let r = select(select(radii.z, radii.y, p.y < 0.0), select(radii.w, radii.x, p.y < 0.0), p.x < 0.0);
  let q = abs(p) - (halfSize - vec2f(r));
  return length(max(q, vec2f(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

fn coverage(distances : vec4f, threshold : f32, w : f32) -> f32
{
  return dot(saturate((distances - vec4f(threshold)) / w + vec4f(0.5)), vec4f(0.25));
}

struct Shaded
{
  color : vec4f,
  kill : bool,
};

fn shadeText(input : VsOut) -> Shaded
{
  let uv = input.texCoord0;
  let dist = textureSample(baseTexture, baseSampler, uv).r;
  let w = max(fwidth(dist) * 0.5, 0.006);
  let dx = dpdx(uv) * 0.25;
  let dy = dpdy(uv) * 0.25;
  let distances = vec4f(
    textureSample(baseTexture, baseSampler, uv - dx - dy).r,
    textureSample(baseTexture, baseSampler, uv + dx - dy).r,
    textureSample(baseTexture, baseSampler, uv - dx + dy).r,
    textureSample(baseTexture, baseSampler, uv + dx + dy).r);

  let outlineWidth = input.sdfParams.x;
  let edge = 0.5 - outlineWidth;

  if (input.sdfCoord.z > 0.5)
  {
    let softness = max(input.sdfCoord.w, w);
    let shadow = smoothstep(edge - softness, edge + softness, dist);
    return Shaded(vec4f(input.color0.rgb, input.color0.a * shadow), false);
  }

  let alpha = coverage(distances, 0.5, w);

  if (outlineWidth > 0.0)
  {
    let outer = coverage(distances, edge, w);
    let rgb = mix(input.colorB.rgb, input.color0.rgb, alpha);
    return Shaded(vec4f(rgb, outer * mix(input.colorB.a, input.color0.a, alpha)), false);
  }

  return Shaded(vec4f(input.color0.rgb, input.color0.a * alpha), false);
}

fn shadeShape(input : VsOut) -> Shaded
{
  var color = textureSample(baseTexture, baseSampler, input.texCoord0) * input.color0;
  let mode = input.sdfCoord.z;

  let halfSize = input.sdfParams.xy;
  let p = (input.sdfCoord.xy - 0.5) * 2.0 * halfSize;
  let d = roundedBoxSdf(p, halfSize, input.sdfRadii);
  let aa = max(fwidth(d), 0.0001);
  let dotAa = max(0.25 * (length(dpdx(input.canvasPos)) + length(dpdy(input.canvasPos))), 0.0001);

  if (mode > 0.5)
  {
    if (mode < 1.5)
    {
      color.a *= 1.0 - smoothstep(-aa, aa, d);
    }
    else if (mode < 2.5)
    {
      let borderWidth = max(input.sdfParams.z, aa);
      let band = (1.0 - smoothstep(-aa, aa, d)) * smoothstep(-borderWidth - aa, -borderWidth + aa, d);
      color = vec4f(input.colorB.rgb, input.colorB.a * input.color0.a * band);
    }
    else if (mode < 3.5)
    {
      let softness = max(input.sdfCoord.w, aa);
      let falloff = saturate(-d / softness);
      color.a *= falloff * falloff;
    }
    else if (mode < 4.5)
    {
      let origin = input.sdfParams.xy;
      let pitch = max(input.sdfParams.z, 0.0001);
      let radius = input.sdfParams.w;
      let cell = fract((input.canvasPos - origin) / pitch + vec2f(0.5)) * pitch - vec2f(pitch * 0.5);
      let dotDist = length(cell) - radius;
      if (dotDist >= dotAa)
      {
        return Shaded(color, true);
      }
      color.a *= 1.0 - smoothstep(-dotAa, dotAa, dotDist);
    }
    else
    {
      return Shaded(color, true);
    }
  }

  return Shaded(color, false);
}

@fragment
fn fsMain(input : VsOut) -> @location(0) vec4f
{
  var shaded : Shaded;
  if (SDF_TEXT)
  {
    shaded = shadeText(input);
  }
  else
  {
    shaded = shadeShape(input);
  }

  var clipped = false;
  if (WORLD_SPACE)
  {
    clipped = any(input.canvasPos < u.clipRect.xy) || any(input.canvasPos > u.clipRect.zw);
  }

  if (clipped || shaded.kill)
  {
    discard;
  }

  return shaded.color;
}
)";
} // namespace plUiWebGPU
