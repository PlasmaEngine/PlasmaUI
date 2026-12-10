// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBackendTest/UiBackendTestPCH.h>

#include <UiBase/UiBaseDLL.h>

#if PLUI_PLATFORM_WINDOWS

#  include <UiBase/UiWindows.h>
#  include <UiBackendDX12/UiBackendDX12.h>
#  include <UiBackendTest/UiBackendConformance.h>

namespace
{
  void NoExtraDX12Checks(plUiBackendDX12&) {}

  LRESULT CALLBACK TestWindowProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
  {
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST_GROUP(UiBackendDX12);

#  define PLUI_DX12_TEST(name) PLUI_BACKEND_CONFORMANCE_TEST(UiBackendDX12, plUiBackendDX12, false, NoExtraDX12Checks, name)

PLUI_DX12_TEST(DarkThemeSrgbRoundTrip)
PLUI_DX12_TEST(SdfRoundedBoxBorderAndShadow)
PLUI_DX12_TEST(ProceduralDotGrid)
PLUI_DX12_TEST(TextureCreateAndUpdateSubRect)
PLUI_DX12_TEST(TextureUpdateBetweenCanvases)
PLUI_DX12_TEST(TextureFormatsAndMips)
PLUI_DX12_TEST(SdfTextRendering)
PLUI_DX12_TEST(VectorPathDonut)
PLUI_DX12_TEST(ViewportAndScissorClipping)
PLUI_DX12_TEST(WorldSpaceProjectionAndClip)
PLUI_DX12_TEST(BufferGrowthAndDrawListReplay)
PLUI_DX12_TEST(ManyFramesAndClearOnly)

// The same cases on WARP, the software rasteriser, which machines without a GPU (virtual machines, servers, remote
// sessions) fall back to. PLUI_DX12_ADAPTER=warp makes the backend skip the hardware adapters.
namespace
{
  struct ForceWarp
  {
    ForceWarp() { ::SetEnvironmentVariableW(L"PLUI_DX12_ADAPTER", L"warp"); }
    ~ForceWarp() { ::SetEnvironmentVariableW(L"PLUI_DX12_ADAPTER", nullptr); }
  };
} // namespace

PLUI_CREATE_SIMPLE_TEST_GROUP(UiBackendDX12Warp);

#  define PLUI_DX12_WARP_TEST(name)                                                 \
    PLUI_CREATE_SIMPLE_TEST(UiBackendDX12Warp, name)                                \
    {                                                                               \
      plUiBackendDX12 backend;                                                      \
      {                                                                             \
        ForceWarp warp;                                                             \
        if (!PLUI_TEST_BOOL(backend.Initialize(false).Succeeded()))                 \
          return;                                                                   \
      }                                                                             \
      PLUI_TEST_BOOL(backend.IsUsingWarpAdapter());                                 \
      plUiBackendConformance::name(backend);                                        \
      backend.Shutdown();                                                           \
    }

PLUI_DX12_WARP_TEST(DarkThemeSrgbRoundTrip)
PLUI_DX12_WARP_TEST(SdfRoundedBoxBorderAndShadow)
PLUI_DX12_WARP_TEST(ProceduralDotGrid)
PLUI_DX12_WARP_TEST(TextureCreateAndUpdateSubRect)
PLUI_DX12_WARP_TEST(TextureUpdateBetweenCanvases)
PLUI_DX12_WARP_TEST(TextureFormatsAndMips)
PLUI_DX12_WARP_TEST(SdfTextRendering)
PLUI_DX12_WARP_TEST(VectorPathDonut)
PLUI_DX12_WARP_TEST(ViewportAndScissorClipping)
PLUI_DX12_WARP_TEST(WorldSpaceProjectionAndClip)
PLUI_DX12_WARP_TEST(BufferGrowthAndDrawListReplay)
PLUI_DX12_WARP_TEST(ManyFramesAndClearOnly)

PLUI_CREATE_SIMPLE_TEST(UiBackendDX12, Win32HwndSwapChainLifecycle)
{
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = &TestWindowProc;
  wc.hInstance = ::GetModuleHandleW(nullptr);
  wc.lpszClassName = L"PlasmaUiBackendDX12TestWnd";
  ::RegisterClassExW(&wc);

  HWND hWnd = ::CreateWindowExW(0, wc.lpszClassName, L"UiBackendTest", WS_OVERLAPPEDWINDOW,
    CW_USEDEFAULT, CW_USEDEFAULT, 160, 120, nullptr, nullptr, wc.hInstance, nullptr);
  PLUI_TEST_BOOL(hWnd != nullptr);

  plUiBackendDX12 backend;
  if (PLUI_TEST_BOOL(backend.Initialize(false).Succeeded()))
  {
    // DXGI swap chains are sized explicitly, so the window itself does not need to follow the resize.
    plUiBackendConformance::WindowSwapChainLifecycle(backend, hWnd, {});
    backend.Shutdown();
  }

  ::DestroyWindow(hWnd);
  ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
}

PLUI_CREATE_SIMPLE_TEST(UiBackendDX12, TextureSlotReuseAndTimestampReadback)
{
  plUiBackendDX12 backend;
  if (!PLUI_TEST_BOOL(backend.Initialize(false).Succeeded()))
    return;

  plUiTextureDesc desc;
  desc.m_uiWidth = 2;
  desc.m_uiHeight = 2;
  desc.m_Format = plUiTextureFormat::RGBA8_UNORM;
  const std::uint8_t red[16] = {255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255};
  const std::uint8_t green[16] = {0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255, 0, 255};
  plUiTextureSubresource subRed = {red, 0, 8};
  plUiTextureSubresource subGreen = {green, 0, 8};

  const plUiTextureId idA = backend.CreateTexture(desc, {&subRed, 1});
  PLUI_TEST_BOOL(idA != plUiInvalidTextureId);
  backend.DestroyTexture(idA);

  // Reusing the freed slot must issue a distinct generational ID, and stale IDs must be ignored safely.
  const plUiTextureId idB = backend.CreateTexture(desc, {&subGreen, 1});
  PLUI_TEST_BOOL(idB != plUiInvalidTextureId);
  PLUI_TEST_BOOL(idB != idA);
  backend.UpdateTexture(idA, plUiRectU32(0, 0, 2, 2), red, 8);
  backend.DestroyTexture(idA);

  const plUiSwapChainId sc = backend.CreateSwapChain(nullptr, plUiSizeU32(64, 64), false);
  if (PLUI_TEST_BOOL(sc != plUiInvalidSwapChainId))
  {
    // Render enough frames to wrap the triple-buffered frame ring and read back a completed timestamp pair.
    for (std::uint32_t i = 0; i < 6; ++i)
    {
      PLUI_TEST_BOOL(backend.BeginSwapChain(sc, true, plUiColor::Black()).Succeeded());
      PLUI_TEST_BOOL(backend.EndSwapChainAndPresent(sc).Succeeded());
    }
    if (!backend.IsUsingWarpAdapter())
      PLUI_TEST_BOOL(backend.GetLastGpuFrameMs() >= 0.0f);

    backend.DestroySwapChain(sc);
  }

  backend.DestroyTexture(idB);
  backend.Shutdown();
}

#endif
