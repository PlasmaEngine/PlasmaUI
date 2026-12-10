#version 450

// Vertex stage of the UI shape and SDF text pipelines. GLSL port of UiBackendDX12Shaders.h (VSMain); keep them in
// step. Compiled to SPIR-V by Tools/compile-vulkan-shaders.sh into UiBackendVulkanShaders.h.
//
// WORLD_SPACE (specialisation constant 0) false: canvas pixels map straight to the viewport. true: canvasToScreen
// projects them. The viewport is flipped (negative height), so NDC y points up as in Direct3D and the same matrices work.

layout(constant_id = 0) const bool WORLD_SPACE = false;

layout(push_constant) uniform UiDrawConstants
{
  mat4 canvasToScreen; // column-major
  vec4 clipRect;       // world space: canvas-space clip rect (left, top, right, bottom)
  vec4 viewportParams; // 1 / width, 1 / height, x, y
} u;

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec2 inTexCoord0;
layout(location = 2) in vec4 inColor0;
layout(location = 3) in vec4 inSdfCoord;
layout(location = 4) in vec4 inSdfParams;
layout(location = 5) in vec4 inSdfRadii;
layout(location = 6) in vec4 inColorB;

layout(location = 0) out vec2 outTexCoord0;
layout(location = 1) out vec4 outColor0;
layout(location = 2) out vec4 outSdfCoord;
layout(location = 3) out vec4 outSdfParams;
layout(location = 4) out vec4 outSdfRadii;
layout(location = 5) out vec4 outColorB;
layout(location = 6) out vec2 outCanvasPos;

float SrgbChannelToLinear(float c)
{
  return (c < 0.04045) ? (c / 12.92) : pow(max(c / 1.055 + 0.0521327, 0.0), 2.4);
}

vec3 SrgbToLinear(vec3 c)
{
  return vec3(SrgbChannelToLinear(c.r), SrgbChannelToLinear(c.g), SrgbChannelToLinear(c.b));
}

void main()
{
  if (WORLD_SPACE)
  {
    gl_Position = u.canvasToScreen * vec4(inPosition.xy, 0.0, 1.0);
  }
  else
  {
    vec2 screenPosition = (inPosition.xy * u.viewportParams.xy) * vec2(2.0, -2.0) + vec2(-1.0, 1.0);
    gl_Position = vec4(screenPosition, inPosition.z, 1.0);
  }

  outCanvasPos = inPosition.xy;
  outTexCoord0 = inTexCoord0;
  outColor0 = vec4(SrgbToLinear(inColor0.rgb), inColor0.a);
  outSdfCoord = inSdfCoord;
  outSdfParams = inSdfParams;
  outSdfRadii = inSdfRadii;
  outColorB = vec4(SrgbToLinear(inColorB.rgb), inColorB.a);
}
