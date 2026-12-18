// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiMath.h>
#include <UiBase/UiColor.h>
#include <UiBase/UiMat4.h>
#include <UiBase/UiVec.h>
#include <UiCore/Drawing/UiDrawBuilder.h>
#include <UiCore/Rendering/UiRenderBackend.h>

/// Static data and small CPU helpers used by the showcase views: SVG paths, procedural textures, maths.
namespace ShowcaseAssets
{
  inline constexpr std::uint32_t kFieldWidth = 360;  ///< colour field texture size
  inline constexpr std::uint32_t kFieldHeight = 180;
  inline constexpr std::uint32_t kSphereSize = 224;  ///< CPU-shaded sphere texture size
  inline constexpr float kTimelineDuration = 8.0f; ///< seconds

  inline constexpr const char* kTabNames[] = {"Stage", "Type", "Surface", "Motion", "Controls", "Data", "Text", "Windows", "Tools", "Studio"};

  // The Plasma UI mark, "Dock": a tool window of sidebar, canvas and log, slanted 10 degrees like the display face,
  // with the canvas, the pane in use, lit in the accent. The panes are drawn on a 64 x 64 grid.
  inline constexpr float kLogoGridSize = 64.0f;
  inline constexpr const char* kLogoSidebarPath = "M 12.5 14.96 A 6 6 0 0 1 18.41 10 L 25.29 10 A 1.75 1.75 0 0 1 27.02 12.05 L 19.88 52.55 A 1.75 1.75 0 0 1 18.15 54 L 12.77 54 A 6 6 0 0 1 6.86 46.96 Z";
  inline constexpr const char* kLogoCanvasPath = "M 31.12 11.45 A 1.75 1.75 0 0 1 32.85 10 L 51.23 10 A 6 6 0 0 1 57.14 17.04 L 54.05 34.55 A 1.75 1.75 0 0 1 52.33 36 L 28.88 36 A 1.75 1.75 0 0 1 27.16 33.95 Z";
  inline constexpr const char* kLogoLogPath = "M 25.83 41.45 A 1.75 1.75 0 0 1 27.56 40 L 51 40 A 1.75 1.75 0 0 1 52.73 42.05 L 51.5 49.04 A 6 6 0 0 1 45.59 54 L 25.71 54 A 1.75 1.75 0 0 1 23.98 51.95 Z";

  /// The whole mark as one single-colour path, for icon grids and monochrome use.
  inline constexpr const char* kLogoPath = "M 12.5 14.96 A 6 6 0 0 1 18.41 10 L 25.29 10 A 1.75 1.75 0 0 1 27.02 12.05 L 19.88 52.55 A 1.75 1.75 0 0 1 18.15 54 L 12.77 54 A 6 6 0 0 1 6.86 46.96 Z M 31.12 11.45 A 1.75 1.75 0 0 1 32.85 10 L 51.23 10 A 6 6 0 0 1 57.14 17.04 L 54.05 34.55 A 1.75 1.75 0 0 1 52.33 36 L 28.88 36 A 1.75 1.75 0 0 1 27.16 33.95 Z M 25.83 41.45 A 1.75 1.75 0 0 1 27.56 40 L 51 40 A 1.75 1.75 0 0 1 52.73 42.05 L 51.5 49.04 A 6 6 0 0 1 45.59 54 L 25.71 54 A 1.75 1.75 0 0 1 23.98 51.95 Z";

  /// Draws the mark in three colours, fitted into the square centred in rect: the sidebar, the canvas (usually the accent)
  /// and the log. The panes keep their places on the mark's grid, whatever their own bounds.
  void DrawLogo(plUiDrawBuilder& ref_builder, const plUiRect& rect, const plUiColor8& sidebar, const plUiColor8& canvas,
    const plUiColor8& log);

  /// Plasma mark, bolt, hex nut, pointer, drop and layers.
  inline constexpr const char* kGlyphPaths[6] = {
    kLogoPath,
    "M 58 4 L 18 56 L 44 56 L 36 96 L 82 40 L 54 40 Z",
    "M 50 4 L 90 27 L 90 73 L 50 96 L 10 73 L 10 27 Z M 50 32 L 66 41 L 66 59 L 50 68 L 34 59 L 34 41 Z",
    "M 14 6 L 14 82 L 34 64 L 48 94 L 62 88 L 48 58 L 76 58 Z",
    "M 50 4 C 50 4 16 44 16 64 C 16 83 31 96 50 96 C 69 96 84 83 84 64 C 84 44 50 4 50 4 Z",
    "M 50 6 L 94 30 L 50 54 L 6 30 Z M 6 50 L 50 74 L 94 50 L 94 62 L 50 86 L 6 62 Z",
  };

  /// Timeline keyframe diamond.
  inline constexpr const char* kKeyPath = "M 50 0 L 100 50 L 50 100 L 0 50 Z";

  inline float Sin(float fRadians) { return plUiMath::Sin(fRadians); }
  inline float Cos(float fRadians) { return plUiMath::Cos(fRadians); }
  inline float Saturate(float f) { return plUiMath::Clamp(f, 0.0f, 1.0f); }

  plUiColor8 HsvToRgb(float fHue, float fSat, float fVal);

  /// Hue across u. Down v the colour runs from white through full saturation (v = 0.5) to black.
  plUiColor8 ColorFieldAt(float u, float v);

  plUiTextureId CreateColorFieldTexture(plUiDrawBackend& ref_backend);

  /// Shades a lit sphere (diffuse, specular, rim) with an anti-aliased alpha edge into kSphereSize^2 RGBA8 pixels.
  void ShadeSphere(const plUiColor8& albedo, plUiArray<std::uint8_t>& out_pixels);

  /// Writes a 24-bit bottom-up BMP. Returns false if the image is empty or the file cannot be written.
  bool WriteBmpFile(const char* szPath, const plUiReadbackImage& img);

  /// Perspective projection with the eye at the origin looking down +z, focal length in pixels.
  plUiMat4 MakePanelProjection(float fFocalPx, float fViewportW, float fViewportH);

  /// Evaluates a CSS-style cubic-bezier(p1, p2) easing curve at fX in [0, 1].
  float EvaluateEase(const plUiVec2& p1, const plUiVec2& p2, float fX);

  /// Deterministic pseudo-random amplitude in [0, 1] for waveform column uiIndex of uiCount.
  float WaveAmplitude(std::uint32_t uiIndex, std::uint32_t uiCount);
} // namespace ShowcaseAssets
