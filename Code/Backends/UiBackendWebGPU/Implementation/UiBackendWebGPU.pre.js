// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

// Part of UiBackendWebGPU, linked into every program that contains the module (--pre-js).
//
// Browsers create WebGPU adapters and devices asynchronously. This requests both before main() runs and hands the
// device to emdawnwebgpu (Module.preinitializedWebGPUDevice), so plUiBackendWebGPU::Initialize() can take it with
// emscripten_webgpu_get_device(). When the browser has no WebGPU, Module.plUiWebGPUError says why and Initialize()
// fails with that message.
(function () {
  var preRun = Module['preRun'] ? [].concat(Module['preRun']) : [];
  preRun.push(function () {
    if (typeof navigator === 'undefined' || !navigator.gpu) {
      Module['plUiWebGPUError'] = 'This browser does not support WebGPU.';
      return;
    }

    addRunDependency('plUiWebGPUDevice');
    (async function () {
      try {
        var adapter = await navigator.gpu.requestAdapter({ powerPreference: 'high-performance' });
        if (!adapter) {
          throw new Error('The browser has WebGPU but offers no adapter. It may be turned off or blocked for this GPU.');
        }

        var device = await adapter.requestDevice();
        device.addEventListener('uncapturederror', function (e) {
          console.error('WebGPU: ' + e.error.message);
        });
        device.lost.then(function (info) {
          if (info.reason !== 'destroyed') console.error('WebGPU device lost: ' + info.message);
        });
        Module['preinitializedWebGPUDevice'] = device;
      } catch (e) {
        Module['plUiWebGPUError'] = String((e && e.message) || e);
      }
      removeRunDependency('plUiWebGPUDevice');
    })();
  });
  Module['preRun'] = preRun;
})();
