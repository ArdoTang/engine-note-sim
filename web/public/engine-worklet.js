/* eslint-disable no-undef */
/**
 * AudioWorkletProcessor running a single-threaded standalone WebAssembly instance
 * of EngineSynth (no SharedArrayBuffer / COOP / COEP headers required).
 */
class EngineSynthProcessor extends AudioWorkletProcessor {
  constructor() {
    super();
    this.exports = null;
    this.memory = null;
    this.synth = 0;
    this.anglesPtr = 0;
    this.outPtr = 0;
    this.outFramesCap = 0;
    this.telemPtr = 0;
    this.telemSize = 520;
    this.ready = false;
    this.framesSinceTelem = 0;
    this.telemIntervalFrames = Math.max(256, Math.floor(sampleRate / 60));

    this.port.onmessage = (event) => {
      const msg = event.data;
      if (!msg || typeof msg !== 'object') return;
      if (msg.type === 'init') {
        this.initWasm(msg.wasmBytes, msg.config, msg.controls).catch((err) => {
          this.port.postMessage({
            type: 'error',
            message: err instanceof Error ? err.message : String(err),
          });
        });
      } else if (msg.type === 'config' && this.ready) {
        this.applyConfig(msg.config);
      } else if (msg.type === 'controls' && this.ready) {
        this.applyControls(msg.controls);
      }
    };
  }

  async initWasm(wasmBytes, initialConfig, initialControls) {
    if (!wasmBytes) {
      throw new Error('Missing Wasm binary bytes.');
    }

    const noop = () => 0;
    const importObject = {
      env: {
        emscripten_notify_memory_growth: () => {},
        __assert_fail: () => {},
      },
      wasi_snapshot_preview1: {
        proc_exit: noop,
        fd_write: noop,
        fd_close: noop,
        fd_seek: noop,
        fd_read: noop,
        environ_sizes_get: noop,
        environ_get: noop,
      },
    };

    const { instance } = await WebAssembly.instantiate(wasmBytes, importObject);
    const exports = instance.exports;
    this.exports = exports;
    this.memory = exports.memory;

    if (typeof exports._initialize === 'function') {
      exports._initialize();
    }

    this.telemSize = exports.wasm_telemetry_size ? exports.wasm_telemetry_size() : 520;
    const maxAngles = exports.wasm_max_ignition_angles ? exports.wasm_max_ignition_angles() : 6;

    this.synth = exports.wasm_create(sampleRate, 2);
    if (!this.synth) {
      throw new Error('Failed to allocate EngineSynth in Wasm memory.');
    }

    this.anglesPtr = exports.wasm_alloc(maxAngles * 4);
    this.telemPtr = exports.wasm_alloc(this.telemSize * 4);
    this.outFramesCap = 256;
    this.outPtr = exports.wasm_alloc(this.outFramesCap * 2 * 4);

    if (initialConfig) this.applyConfig(initialConfig);
    if (initialControls) this.applyControls(initialControls);

    this.ready = true;
    this.port.postMessage({ type: 'ready', sampleRate });
  }

  ensureOutBuffer(numFrames) {
    if (numFrames <= this.outFramesCap) return;
    if (this.outPtr) this.exports.wasm_free(this.outPtr);
    this.outFramesCap = numFrames;
    this.outPtr = this.exports.wasm_alloc(this.outFramesCap * 2 * 4);
  }

  applyConfig(cfg) {
    if (!this.ready || !cfg) return;
    const angles = Array.isArray(cfg.ignitionAngles) ? cfg.ignitionAngles : [];
    const maxAngles = this.exports.wasm_max_ignition_angles
      ? this.exports.wasm_max_ignition_angles()
      : 6;
    const count = Math.min(angles.length, maxAngles);

    const f32 = new Float32Array(this.memory.buffer);
    const base = this.anglesPtr >>> 2;
    for (let i = 0; i < count; i++) {
      f32[base + i] = angles[i];
    }

    this.exports.wasm_set_config(
      this.synth,
      cfg.cylinders | 0,
      this.anglesPtr,
      count | 0,
      cfg.defaultGear | 0,
      cfg.ignitionEnabled ? 1 : 0,
      cfg.redlineRpm,
      cfg.idleRpm,
      cfg.revResponse,
      cfg.engineBrakeIntensity,
      cfg.revLimitFreqHz,
      cfg.combustionCrispness,
      cfg.exhaustFlow,
      cfg.toneThickness,
      cfg.exhaustFreqHz,
      cfg.exhaustResonance,
      cfg.exhaustOpenness,
      cfg.highRpmHowl,
      cfg.intakeRoar,
      cfg.exhaustBass,
      cfg.backfireEnabled ? 1 : 0,
      cfg.backfireFrequency,
      cfg.backfireIntensity,
      cfg.backfireTone,
      cfg.backfireMaxPops | 0,
    );
  }

  applyControls(ctl) {
    if (!this.ready || !ctl) return;
    this.exports.wasm_set_controls(
      this.synth,
      ctl.throttle,
      ctl.gear | 0,
      ctl.ignitionEnabled ? 1 : 0,
      ctl.masterGain,
    );
  }

  process(_inputs, outputs) {
    const output = outputs[0];
    if (!output || output.length === 0) return true;

    const left = output[0];
    const right = output.length > 1 ? output[1] : null;
    const numFrames = left.length;

    if (!this.ready || !this.synth) {
      left.fill(0);
      if (right) right.fill(0);
      return true;
    }

    this.ensureOutBuffer(numFrames);
    this.exports.wasm_render(this.synth, this.outPtr, numFrames);

    const f32 = new Float32Array(this.memory.buffer);
    const base = this.outPtr >>> 2;
    if (right) {
      for (let i = 0; i < numFrames; i++) {
        left[i] = f32[base + i * 2];
        right[i] = f32[base + i * 2 + 1];
      }
    } else {
      for (let i = 0; i < numFrames; i++) {
        left[i] = f32[base + i * 2];
      }
    }

    this.framesSinceTelem += numFrames;
    if (this.framesSinceTelem >= this.telemIntervalFrames) {
      this.framesSinceTelem = 0;
      this.exports.wasm_read_telemetry(this.synth, this.telemPtr);
      const tBase = this.telemPtr >>> 2;
      const copy = new Float32Array(this.telemSize);
      copy.set(f32.subarray(tBase, tBase + this.telemSize));
      this.port.postMessage({ type: 'telemetry', data: copy }, [copy.buffer]);
    }

    return true;
  }
}

registerProcessor('engine-synth-processor', EngineSynthProcessor);
