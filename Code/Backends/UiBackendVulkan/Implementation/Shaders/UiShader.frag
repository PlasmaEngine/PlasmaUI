#version 450

// Fragment stage of the UI shape and SDF text pipelines. GLSL port of UiBackendDX12Shaders.h (PSMain), structured
// like the WGSL port of UiBackendWebGPU: keep all three in step, the backends must draw the same pixels.
//
//   WORLD_SPACE (specialisation constant 0)  true: the batch clip rect is applied here, because scissor rects cannot
//                                            follow a 3D canvas.
//   SDF_TEXT    (specialisation constant 1)  false: rounded box / border / shadow / dot-grid shapes (sdfCoord.z selects the mode).
//                                            true: 4-tap supersampled SDF glyphs with optional outline (sdfParams.x)
//                                            and soft shadow (sdfCoord.z).
//
// Implicit-LOD sampling and derivatives are only defined in uniform control flow. Branches on specialisation
// constants are uniform, branches on vertex data are not, so every sample and fwidth() runs before the per-mode
// branches and the shader discards at the very end. Colours are linear; the sRGB target encodes them.

layout(constant_id = 0) const bool WORLD_SPACE = false;
layout(constant_id = 1) const bool SDF_TEXT = false;

layout(push_constant) uniform UiDrawConstants
{
  mat4 canvasToScreen;
  vec4 clipRect;
  vec4 viewportParams;
} u;

layout(set = 0, binding = 0) uniform sampler2D baseTexture;

layout(location = 0) in vec2 inTexCoord0;
layout(location = 1) in vec4 inColor0;
layout(location = 2) in vec4 inSdfCoord;
layout(location = 3) in vec4 inSdfParams;
layout(location = 4) in vec4 inSdfRadii;
layout(location = 5) in vec4 inColorB;
layout(location = 6) in vec2 inCanvasPos;

layout(location = 0) out vec4 outColor;

float RoundedBoxSdf(vec2 p, vec2 halfSize, vec4 radii)
{
  float r = (p.x < 0.0) ? ((p.y < 0.0) ? radii.x : radii.w) : ((p.y < 0.0) ? radii.y : radii.z);
  vec2 q = abs(p) - (halfSize - vec2(r));
  return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

float Coverage(vec4 distances, float threshold, float w)
{
  return dot(clamp((distances - vec4(threshold)) / w + vec4(0.5), 0.0, 1.0), vec4(0.25));
}

vec4 ShadeText(out bool kill)
{
  kill = false;
  vec2 uv = inTexCoord0;
  float dist = texture(baseTexture, uv).r;
  float w = max(fwidth(dist) * 0.5, 0.006);
  vec2 dx = dFdx(uv) * 0.25;
  vec2 dy = dFdy(uv) * 0.25;
  vec4 distances = vec4(
    texture(baseTexture, uv - dx - dy).r,
    texture(baseTexture, uv + dx - dy).r,
    texture(baseTexture, uv - dx + dy).r,
    texture(baseTexture, uv + dx + dy).r);

  float outlineWidth = inSdfParams.x;
  float edge = 0.5 - outlineWidth;

  if (inSdfCoord.z > 0.5)
  {
    float softness = max(inSdfCoord.w, w);
    float shadow = smoothstep(edge - softness, edge + softness, dist);
    return vec4(inColor0.rgb, inColor0.a * shadow);
  }

  float alpha = Coverage(distances, 0.5, w);

  if (outlineWidth > 0.0)
  {
    float outer = Coverage(distances, edge, w);
    vec3 rgb = mix(inColorB.rgb, inColor0.rgb, alpha);
    return vec4(rgb, outer * mix(inColorB.a, inColor0.a, alpha));
  }

  return vec4(inColor0.rgb, inColor0.a * alpha);
}

vec4 ShadeShape(out bool kill)
{
  kill = false;
  vec4 color = texture(baseTexture, inTexCoord0) * inColor0;
  float mode = inSdfCoord.z;

  vec2 halfSize = inSdfParams.xy;
  vec2 p = (inSdfCoord.xy - 0.5) * 2.0 * halfSize;
  float d = RoundedBoxSdf(p, halfSize, inSdfRadii);
  float aa = max(fwidth(d), 0.0001);
  float dotAa = max(0.25 * (length(dFdx(inCanvasPos)) + length(dFdy(inCanvasPos))), 0.0001);

  if (mode > 0.5)
  {
    if (mode < 1.5)
    {
      color.a *= 1.0 - smoothstep(-aa, aa, d);
    }
    else if (mode < 2.5)
    {
      float borderWidth = max(inSdfParams.z, aa);
      float band = (1.0 - smoothstep(-aa, aa, d)) * smoothstep(-borderWidth - aa, -borderWidth + aa, d);
      color = vec4(inColorB.rgb, inColorB.a * inColor0.a * band);
    }
    else if (mode < 3.5)
    {
      float softness = max(inSdfCoord.w, aa);
      float falloff = clamp(-d / softness, 0.0, 1.0);
      color.a *= falloff * falloff;
    }
    else if (mode < 4.5)
    {
      vec2 origin = inSdfParams.xy;
      float pitch = max(inSdfParams.z, 0.0001);
      float radius = inSdfParams.w;
      vec2 cell = fract((inCanvasPos - origin) / pitch + 0.5) * pitch - pitch * 0.5;
      float dotDist = length(cell) - radius;
      if (dotDist >= dotAa)
      {
        kill = true;
      }
      else
      {
        color.a *= 1.0 - smoothstep(-dotAa, dotAa, dotDist);
      }
    }
    else
    {
      kill = true;
    }
  }

  return color;
}

void main()
{
  bool kill = false;
  vec4 color = SDF_TEXT ? ShadeText(kill) : ShadeShape(kill);

  bool clipped = false;
  if (WORLD_SPACE)
  {
    clipped = any(lessThan(inCanvasPos, u.clipRect.xy)) || any(greaterThan(inCanvasPos, u.clipRect.zw));
  }

  if (clipped || kill)
  {
    discard;
  }

  outColor = color;
}
