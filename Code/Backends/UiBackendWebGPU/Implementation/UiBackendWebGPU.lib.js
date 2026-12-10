// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

// Part of UiBackendWebGPU (--js-library): what webgpu.h cannot do from C++ in the browser.
//
// Waiting for the GPU (buffer mapping, idle) needs the program to suspend, which only Asyncify or JSPI allow. Programs
// linked without either get stubs that report failure, so ReadbackSwapChain() fails instead of aborting.
addToLibrary({
  plUiWebGPU_GetPreferredCanvasFormat: () => {
    // 0: bgra8unorm, 1: rgba8unorm
    return navigator.gpu && navigator.gpu.getPreferredCanvasFormat() === 'rgba8unorm' ? 1 : 0;
  },

  plUiWebGPU_GetUnavailableReason__deps: ['$stringToNewUTF8'],
  plUiWebGPU_GetUnavailableReason: () => {
    var reason = Module['plUiWebGPUError'];
    if (!reason && !Module['preinitializedWebGPUDevice']) reason = 'No WebGPU device was created before the program started.';
    return reason ? stringToNewUTF8(reason) : 0;
  },

  plUiWebGPU_HasDevice: () => (Module['preinitializedWebGPUDevice'] ? 1 : 0),

#if ASYNCIFY
  plUiWebGPU_CanWait: () => 1,

  plUiWebGPU_ReadBuffer__deps: ['$WebGPU'],
  plUiWebGPU_ReadBuffer__async: true,
  plUiWebGPU_ReadBuffer: (bufferPtr, size, dst) => Asyncify.handleAsync(async () => {
    try {
      var buffer = WebGPU.getJsObject(bufferPtr);
      await buffer.mapAsync(GPUMapMode.READ, 0, size);
      HEAPU8.set(new Uint8Array(buffer.getMappedRange(0, size)), dst);
      buffer.unmap();
      return 1;
    } catch (e) {
      console.error('plUiBackendWebGPU: readback failed: ' + e);
      return 0;
    }
  }),

  plUiWebGPU_WaitIdle__deps: ['$WebGPU'],
  plUiWebGPU_WaitIdle__async: true,
  plUiWebGPU_WaitIdle: (devicePtr) => Asyncify.handleAsync(async () => {
    await WebGPU.getJsObject(devicePtr).queue.onSubmittedWorkDone();
  }),
#else
  plUiWebGPU_CanWait: () => 0,
  plUiWebGPU_ReadBuffer: (bufferPtr, size, dst) => 0,
  plUiWebGPU_WaitIdle: (devicePtr) => {},
#endif
});
