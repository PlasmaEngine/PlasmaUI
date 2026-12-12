// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>
#include <UiBase/UiColor.h>
#include <UiBase/UiMat4.h>
#include <UiBase/UiRect.h>
#include <UiCore/Drawing/UiDrawData.h>
#include <UiCore/UiCoreDLL.h>

using plUiSwapChainId = std::uint64_t;

constexpr plUiSwapChainId plUiInvalidSwapChainId = 0;

/// \brief Pixel format of a texture uploaded to a plUiDrawBackend.
enum class plUiTextureFormat : std::uint8_t
{
  RGBA8_UNORM_SRGB, ///< 4 bytes/pixel sRGB color (UI artwork, icons, thumbnails)
  RGBA8_UNORM,      ///< 4 bytes/pixel linear RGBA
  R8_UNORM,         ///< 1 byte/pixel single-channel (SDF font atlas)
};

/// \brief Creation descriptor for a UI texture.
struct plUiTextureDesc
{
  std::uint32_t m_uiWidth = 0;
  std::uint32_t m_uiHeight = 0;
  std::uint32_t m_uiMipLevels = 1;
  plUiTextureFormat m_Format = plUiTextureFormat::RGBA8_UNORM_SRGB;
  bool m_bLinearFilter = true;
};

/// \brief One mip subresource passed to plUiDrawBackend::CreateTexture.
struct plUiTextureSubresource
{
  const void* m_pData = nullptr;
  std::uint32_t m_uiRowPitch = 0;
  std::uint32_t m_uiMipLevel = 0;
};

/// \brief Per-submission view parameters supporting both 2D screen-space regions and 3D world-space canvases.
struct plUiViewParams
{
  plUiRect m_Viewport = plUiRect(0.0f, 0.0f, 1.0f, 1.0f); ///< Output viewport in render-target pixels
  plUiSizeU32 m_TargetSize = plUiSizeU32(1, 1);                     ///< Full render-target dimensions in pixels

  /// World-space canvas rendering (diegetic 3D UI): vertices stay in canvas px,
  /// placed via m_CanvasToWorld and projected by m_ViewProjection; batch scissor rects clip per pixel.
  bool m_bWorldSpace = false;
  bool m_bDepthTest = false;
  plUiMat4 m_CanvasToWorld = plUiMat4::MakeIdentity();
  plUiMat4 m_ViewProjection = plUiMat4::MakeIdentity();
};

/// \brief Names a window to a swap chain backend where one pointer cannot, as on Linux.
///
/// Linux window hosts return a pointer to one of these from GetNativeHandle(), and plUiSwapChainBackend::CreateSwapChain()
/// takes that pointer as its native handle. On Windows the native handle is the HWND itself, in the browser a canvas
/// selector. The descriptor must stay valid while the swap chain exists.
struct plUiNativeWindow
{
  enum class Kind : std::uint8_t
  {
    Xcb,     ///< m_pDisplay is the xcb_connection_t*, m_uiWindow the xcb_window_t
    Wayland, ///< m_pDisplay is the wl_display*, m_pSurface the wl_surface*
  };

  Kind m_Kind = Kind::Xcb;
  void* m_pDisplay = nullptr;
  std::uint64_t m_uiWindow = 0;
  void* m_pSurface = nullptr;
};

/// \brief CPU RGBA8 sRGB image returned by plUiSwapChainBackend::ReadbackSwapChain (zero Texture-module dependency).
struct plUiReadbackImage
{
  std::uint32_t m_uiWidth = 0;
  std::uint32_t m_uiHeight = 0;
  plUiArray<std::uint8_t> m_Pixels; ///< RGBA8, tightly packed (4 bytes/pixel, top-to-bottom)

  bool IsValid() const { return m_uiWidth > 0 && m_uiHeight > 0 && m_Pixels.size() >= m_uiWidth * m_uiHeight * 4; }

  plUiColor8 GetPixel(std::uint32_t uiX, std::uint32_t uiY) const
  {
    const std::uint32_t uiOffset = (uiY * m_uiWidth + uiX) * 4;
    return plUiColor8(m_Pixels[uiOffset + 0], m_Pixels[uiOffset + 1], m_Pixels[uiOffset + 2], m_Pixels[uiOffset + 3]);
  }
};

/// \brief Minimal engine-agnostic UI draw interface implemented by game engines and standalone backends.
///
/// Covers texture lifecycle and submitting batched plUiVertex draws for both 2D screen-space and 3D world-space
/// canvases. Game engines embed this directly inside their existing render pass without creating a second GPU device.
class PLUI_CORE_API plUiDrawBackend
{
public:
  plUiDrawBackend();
  virtual ~plUiDrawBackend();

  virtual plUiTextureId CreateTexture(const plUiTextureDesc& desc, plUiSpan<const plUiTextureSubresource> initialData = {}) = 0;
  virtual void UpdateTexture(plUiTextureId uiTextureId, const plUiRectU32& rect, plUiSpan<const std::uint8_t> data, std::uint32_t uiRowPitch) = 0;
  virtual void DestroyTexture(plUiTextureId uiTextureId) = 0;

  virtual void SubmitCanvas(const plUiDrawOutput& drawData, const plUiViewParams& viewParams) = 0;
};

/// \brief Desktop swapchain & device-lifecycle extension of plUiDrawBackend for standalone apps and editor hosts.
///
/// Passing pNativeWindowHandle == nullptr to CreateSwapChain creates an offscreen GPU render target of the requested
/// size that supports BeginSwapChain, SubmitCanvas, EndSwapChainAndPresent, and ReadbackSwapChain identically to a
/// windowed swapchain (for headless tests and RTT canvases).
class PLUI_CORE_API plUiSwapChainBackend : public plUiDrawBackend
{
public:
  plUiSwapChainBackend();
  ~plUiSwapChainBackend() override;

  virtual plUiResult Initialize(bool bEnableDebugLayer = false) = 0;
  virtual void Shutdown() = 0;
  virtual bool IsInitialized() const = 0;

  /// Creates a swap chain for the window pNativeWindowHandle names (see plUiNativeWindow), or an offscreen target of
  /// size when it is nullptr. bVSync waits for the display's refresh to present, as plUiAppDesc does by default.
  virtual plUiSwapChainId CreateSwapChain(void* pNativeWindowHandle, plUiSizeU32 size, bool bVSync = true) = 0;
  virtual plUiResult ResizeSwapChain(plUiSwapChainId uiSwapChain, plUiSizeU32 size) = 0;
  virtual plUiSizeU32 GetSwapChainSize(plUiSwapChainId uiSwapChain) const = 0;
  virtual void DestroySwapChain(plUiSwapChainId uiSwapChain) = 0;

  virtual plUiResult BeginSwapChain(plUiSwapChainId uiSwapChain, bool bClear, const plUiColor& clearColor = plUiColor::Black()) = 0;
  virtual plUiResult EndSwapChainAndPresent(plUiSwapChainId uiSwapChain) = 0;

  /// Copies the last rendered frame of uiSwapChain to CPU memory (RGBA8 sRGB). Call after SubmitCanvas and before
  /// EndSwapChainAndPresent (or after EndSwapChainAndPresent for offscreen targets). Fails when the backend cannot read
  /// back (the default implementation) or the swap chain is unknown or not rendered yet.
  virtual plUiResult ReadbackSwapChain(plUiSwapChainId uiSwapChain, plUiReadbackImage& out_image);

  virtual void WaitIdle() = 0;
};
