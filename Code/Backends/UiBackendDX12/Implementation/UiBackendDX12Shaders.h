// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

// Internal to UiBackendDX12. Embedded SM 5.0 HLSL for the UI shape and SDF text pipelines.
//
// Compiled four times by plUiBackendDX12::Impl::CreatePipelines() with two macros:
//   WORLD_SPACE  0: canvas pixels map straight to the viewport.  1: g_CanvasToScreen projects them, and the
//                   batch clip rect is applied in the pixel shader because scissor rects cannot follow a 3D canvas.
//   SDF_TEXT     0: rounded box / border / shadow / dot-grid shapes (vertex SdfCoord.z selects the mode).
//                1: 4-tap supersampled SDF glyphs with optional outline (SdfParams.x) and soft shadow (SdfCoord.z).
//
// Vertex colours arrive as sRGB bytes and are converted to linear here, so blending happens in linear light on
// the sRGB render target.

namespace plUiDX12
{
  inline constexpr const char* kUiShaderSource = R"(
cbuffer UiDrawConstants : register(b0)
{
  column_major float4x4 g_CanvasToScreen;
  float4 g_ClipRect;
  float4 g_ViewportParams;
};

Texture2D g_BaseTexture : register(t0);
SamplerState g_BaseSampler : register(s0);

struct VS_IN
{
  float3 Position : POSITION;
  float2 TexCoord0 : TEXCOORD0;
  float4 Color0 : COLOR0;
  float4 SdfCoord : TEXCOORD1;
  float4 SdfParams : TEXCOORD2;
  float4 SdfRadii : TEXCOORD3;
  float4 ColorB : COLOR1;
};

struct VS_OUT
{
  float4 Position : SV_Position;
  float2 TexCoord0 : TEXCOORD0;
  float4 Color0 : COLOR0;
  float4 SdfCoord : TEXCOORD1;
  float4 SdfParams : TEXCOORD2;
  float4 SdfRadii : TEXCOORD3;
  float4 ColorB : COLOR1;
  float2 CanvasPos : TEXCOORD4;
};

float SrgbChannelToLinear(float c)
{
  return (c < 0.04045) ? (c / 12.92) : pow(max(c / 1.055 + 0.0521327, 0.0), 2.4);
}

float3 SrgbToLinear(float3 c)
{
  return float3(SrgbChannelToLinear(c.r), SrgbChannelToLinear(c.g), SrgbChannelToLinear(c.b));
}

VS_OUT VSMain(VS_IN Input)
{
  VS_OUT RetVal;

#if WORLD_SPACE
  RetVal.Position = mul(g_CanvasToScreen, float4(Input.Position.xy, 0.0, 1.0));
#else
  float2 screenPosition = (Input.Position.xy * g_ViewportParams.xy) * float2(2.0, -2.0) + float2(-1.0, 1.0);
  RetVal.Position = float4(screenPosition, Input.Position.z, 1.0);
#endif

  RetVal.CanvasPos = Input.Position.xy;
  RetVal.TexCoord0 = Input.TexCoord0;
  RetVal.Color0 = float4(SrgbToLinear(Input.Color0.rgb), Input.Color0.a);
  RetVal.SdfCoord = Input.SdfCoord;
  RetVal.SdfParams = Input.SdfParams;
  RetVal.SdfRadii = Input.SdfRadii;
  RetVal.ColorB = float4(SrgbToLinear(Input.ColorB.rgb), Input.ColorB.a);
  return RetVal;
}

float UiRoundedBoxSdf(float2 p, float2 halfSize, float4 radii)
{
  float r = (p.x < 0.0) ? ((p.y < 0.0) ? radii.x : radii.w) : ((p.y < 0.0) ? radii.y : radii.z);
  float2 q = abs(p) - (halfSize - r.xx);
  return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

float Coverage(float4 distances, float threshold, float w)
{
  return dot(saturate((distances - threshold) / w + 0.5), float4(0.25, 0.25, 0.25, 0.25));
}

float4 PSMain(VS_OUT Input) : SV_Target
{
#if WORLD_SPACE
  if (any(Input.CanvasPos < g_ClipRect.xy) || any(Input.CanvasPos > g_ClipRect.zw))
    discard;
#endif

#if SDF_TEXT
  float dist = g_BaseTexture.Sample(g_BaseSampler, Input.TexCoord0.xy).r;
  float w = max(fwidth(dist) * 0.5, 0.006);
  float2 dx = ddx(Input.TexCoord0.xy) * 0.25;
  float2 dy = ddy(Input.TexCoord0.xy) * 0.25;
  float4 distances = float4(
    g_BaseTexture.Sample(g_BaseSampler, Input.TexCoord0.xy - dx - dy).r,
    g_BaseTexture.Sample(g_BaseSampler, Input.TexCoord0.xy + dx - dy).r,
    g_BaseTexture.Sample(g_BaseSampler, Input.TexCoord0.xy - dx + dy).r,
    g_BaseTexture.Sample(g_BaseSampler, Input.TexCoord0.xy + dx + dy).r);

  const float outlineWidth = Input.SdfParams.x;
  const float edge = 0.5 - outlineWidth;

  if (Input.SdfCoord.z > 0.5)
  {
    const float softness = max(Input.SdfCoord.w, w);
    const float shadow = smoothstep(edge - softness, edge + softness, dist);
    return float4(Input.Color0.rgb, Input.Color0.a * shadow);
  }

  float alpha = Coverage(distances, 0.5, w);

  if (outlineWidth > 0.0)
  {
    const float outer = Coverage(distances, edge, w);
    const float3 rgb = lerp(Input.ColorB.rgb, Input.Color0.rgb, alpha);
    return float4(rgb, outer * lerp(Input.ColorB.a, Input.Color0.a, alpha));
  }

  return float4(Input.Color0.rgb, Input.Color0.a * alpha);
#else
  float4 color = g_BaseTexture.Sample(g_BaseSampler, Input.TexCoord0.xy) * Input.Color0;
  const float mode = Input.SdfCoord.z;

  if (mode > 0.5)
  {
    if (mode < 3.5)
    {
      const float2 halfSize = Input.SdfParams.xy;
      const float2 p = (Input.SdfCoord.xy - 0.5) * 2.0 * halfSize;
      const float d = UiRoundedBoxSdf(p, halfSize, Input.SdfRadii);
      const float aa = max(fwidth(d), 0.0001);

      if (mode < 1.5)
      {
        color.a *= 1.0 - smoothstep(-aa, aa, d);
      }
      else if (mode < 2.5)
      {
        const float borderWidth = max(Input.SdfParams.z, aa);
        const float band = (1.0 - smoothstep(-aa, aa, d)) * smoothstep(-borderWidth - aa, -borderWidth + aa, d);
        color.rgb = Input.ColorB.rgb;
        color.a = Input.ColorB.a * Input.Color0.a * band;
      }
      else
      {
        const float softness = max(Input.SdfCoord.w, aa);
        const float falloff = saturate(-d / softness);
        color.a *= falloff * falloff;
      }
    }
    else if (mode < 4.5)
    {
      const float2 origin = Input.SdfParams.xy;
      const float pitch = max(Input.SdfParams.z, 0.0001);
      const float radius = Input.SdfParams.w;
      const float dotAa = max(0.25 * (length(ddx(Input.CanvasPos)) + length(ddy(Input.CanvasPos))), 0.0001);
      const float2 cell = frac((Input.CanvasPos - origin) / pitch + 0.5) * pitch - pitch * 0.5;
      const float dotDist = length(cell) - radius;
      if (dotDist >= dotAa)
        discard;
      color.a *= 1.0 - smoothstep(-dotAa, dotAa, dotDist);
    }
    else
    {
      discard;
    }
  }

  return color;
#endif
}
)";
} // namespace plUiDX12
