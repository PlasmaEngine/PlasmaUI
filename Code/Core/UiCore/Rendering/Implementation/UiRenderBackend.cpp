// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiCore/UiCorePCH.h>

#include <UiCore/Rendering/UiRenderBackend.h>

plUiDrawBackend::plUiDrawBackend() = default;
plUiDrawBackend::~plUiDrawBackend() = default;

plUiSwapChainBackend::plUiSwapChainBackend() = default;
plUiSwapChainBackend::~plUiSwapChainBackend() = default;

plUiResult plUiSwapChainBackend::ReadbackSwapChain(plUiSwapChainId uiSwapChain, plUiReadbackImage& out_image)
{
  PLUI_IGNORE_UNUSED(uiSwapChain);
  PLUI_IGNORE_UNUSED(out_image);
  return PLUI_FAILURE;
}
