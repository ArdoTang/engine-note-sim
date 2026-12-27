import {
  ENGINE_LIMITS,
  type EngineConfig,
  type TelemetryState,
  getCrankPreset,
} from '../types/engine';

export type AudioStatus = 'idle' | 'loading' | 'running' | 'paused' | 'error';

export interface EngineAudioCallbacks {
  onStatusChange?: (status: AudioStatus, detail?: string) => void;
  onTelemetry?: (telem: TelemetryState) => void;
}

interface WorkletConfigPayload extends EngineConfig {
  ignitionAngles: number[];
}

export class EngineAudioClient {
  private ctx: AudioContext | null = null;
  private worklet: AudioWorkletNode | null = null;
  private status: AudioStatus = 'idle';
  private ready = false;
  private lastConfig: EngineConfig;
  private lastControls = {
    throttle: 0,
    gear: 1,
    ignitionEnabled: true,
    masterGain: 1.0,
  };
  private callbacks: EngineAudioCallbacks;
  private readonly telemetry: TelemetryState = {
    rpm: 0,
    load: 0,
    gear: 1,
    revLimit: false,
    backfire: false,
    waveform: new Float32Array(ENGINE_LIMITS.TELEMETRY_WAVEFORM_SIZE),
  };

  private readonly handleVisibilityChange = () => {
    if (!this.ctx) return;
    if (document.hidden) {
      if (this.ctx.state === 'running') {
        void this.ctx.suspend().then(() => this.setStatus('paused'));
      }
    } else if (this.status === 'paused' && this.ready) {
      void this.ctx.resume().then(() => this.setStatus('running'));
    }
  };

  constructor(initialConfig: EngineConfig, callbacks: EngineAudioCallbacks = {}) {
    this.lastConfig = initialConfig;
    this.lastControls.gear = initialConfig.defaultGear;
    this.lastControls.ignitionEnabled = initialConfig.ignitionEnabled;
    this.callbacks = callbacks;
    document.addEventListener('visibilitychange', this.handleVisibilityChange);
  }

  getStatus(): AudioStatus {
    return this.status;
  }

  private setStatus(next: AudioStatus, detail?: string) {
    this.status = next;
    this.callbacks.onStatusChange?.(next, detail);
  }

  private toPayload(cfg: EngineConfig): WorkletConfigPayload {
    return {
      ...cfg,
      ignitionAngles: getCrankPreset(cfg).anglesDeg,
    };
  }

  async start(): Promise<void> {
    if (this.ready && this.ctx) {
      if (this.ctx.state !== 'running') {
        await this.ctx.resume();
      }
      this.setStatus('running');
      return;
    }

    this.setStatus('loading', '正在載入 Wasm 引擎核心…');
    try {
      const AudioCtx = window.AudioContext || (window as unknown as { webkitAudioContext: typeof AudioContext }).webkitAudioContext;
      if (!AudioCtx) {
        throw new Error('此瀏覽器不支援 Web Audio API。');
      }

      const ctx = new AudioCtx({ latencyHint: 'interactive' });
      this.ctx = ctx;

      if (!ctx.audioWorklet) {
        throw new Error('此瀏覽器不支援 AudioWorklet，請使用新版 Chrome、Safari 或 Firefox。');
      }

      const baseUrl = import.meta.env.BASE_URL || './';
      const workletUrl = `${baseUrl}engine-worklet.js`;
      const wasmUrl = `${baseUrl}wasm/engine_synth.wasm`;

      const [, wasmResp] = await Promise.all([
        ctx.audioWorklet.addModule(workletUrl),
        fetch(wasmUrl),
      ]);

      if (!wasmResp.ok) {
        throw new Error(
          `找不到 engine_synth.wasm（HTTP ${wasmResp.status}）。請先執行 cd web && npm run build:wasm 編譯核心。`,
        );
      }

      const wasmBytes = await wasmResp.arrayBuffer();
      const node = new AudioWorkletNode(ctx, 'engine-synth-processor', {
        numberOfInputs: 0,
        numberOfOutputs: 1,
        outputChannelCount: [2],
      });
      this.worklet = node;

      node.port.onmessage = (event) => {
        const msg = event.data;
        if (!msg || typeof msg !== 'object') return;
        if (msg.type === 'ready') {
          this.ready = true;
          this.setStatus('running');
        } else if (msg.type === 'error') {
          this.setStatus('error', String(msg.message ?? 'Wasm 初始化失敗'));
        } else if (msg.type === 'telemetry' && msg.data instanceof Float32Array) {
          const raw = msg.data;
          this.telemetry.rpm = raw[0] ?? 0;
          this.telemetry.load = Math.min(1, Math.max(0, raw[1] ?? 0));
          this.telemetry.gear = Math.round(raw[2] ?? 0);
          this.telemetry.revLimit = (raw[3] ?? 0) > 0.5;
          this.telemetry.backfire = (raw[4] ?? 0) > 0.5;
          this.telemetry.waveform.set(
            raw.subarray(
              ENGINE_LIMITS.TELEMETRY_WAVEFORM_OFFSET,
              ENGINE_LIMITS.TELEMETRY_WAVEFORM_OFFSET + ENGINE_LIMITS.TELEMETRY_WAVEFORM_SIZE,
            ),
          );
          this.callbacks.onTelemetry?.(this.telemetry);
        }
      };

      node.connect(ctx.destination);
      if (ctx.state === 'suspended') {
        await ctx.resume();
      }

      node.port.postMessage(
        {
          type: 'init',
          wasmBytes,
          config: this.toPayload(this.lastConfig),
          controls: this.lastControls,
        },
        [wasmBytes],
      );
    } catch (err) {
      this.setStatus('error', err instanceof Error ? err.message : String(err));
    }
  }

  sendConfig(config: EngineConfig) {
    this.lastConfig = config;
    if (this.worklet && this.ready) {
      this.worklet.port.postMessage({
        type: 'config',
        config: this.toPayload(config),
      });
    }
  }

  sendControls(throttle: number, gear: number, ignitionEnabled: boolean, masterGain = 1.0) {
    this.lastControls = {
      throttle: Math.min(1, Math.max(0, throttle)),
      gear: Math.round(gear),
      ignitionEnabled,
      masterGain: Math.min(1, Math.max(0, masterGain)),
    };
    if (this.worklet && this.ready) {
      this.worklet.port.postMessage({
        type: 'controls',
        controls: this.lastControls,
      });
    }
  }

  dispose() {
    document.removeEventListener('visibilitychange', this.handleVisibilityChange);
    this.worklet?.disconnect();
    this.worklet = null;
    if (this.ctx) {
      void this.ctx.close();
      this.ctx = null;
    }
    this.ready = false;
  }
}
