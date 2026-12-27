import './style.css';

import { type AudioStatus, EngineAudioClient } from './audio/EngineAudioClient';
import {
  ENGINE_LIMITS,
  type EngineConfig,
  type TelemetryState,
  createDefaultConfig,
  getCrankPreset,
  sanitizeConfig,
} from './types/engine';
import { OscilloscopeView } from './ui/oscilloscope';
import { ShiftLightsView } from './ui/shiftLights';
import { TachometerView } from './ui/tachometer';
import { ThrottleZoneControl } from './ui/throttleZone';
import { TuningDrawer } from './ui/tuningDrawer';

let config: EngineConfig = createDefaultConfig();
let gear = config.defaultGear;
let throttle = 0;

let latestTelemetry: TelemetryState = {
  rpm: 0,
  load: 0,
  gear,
  revLimit: false,
  backfire: false,
  waveform: new Float32Array(ENGINE_LIMITS.TELEMETRY_WAVEFORM_SIZE),
};

const app = document.getElementById('app') as HTMLElement;
app.innerHTML = `
  <main class="dashboard">
    <header class="top-bar">
      <div class="brand">
        <h1>ENGINE NOTE SIM</h1>
        <div class="subtitle" id="subtitle"></div>
      </div>
      <div class="top-actions">
        <button type="button" class="btn btn-ignition is-on" id="btn-ignition">點火 ON</button>
        <button type="button" class="btn btn-accent" id="btn-tuning">調校</button>
      </div>
    </header>

    <div class="audio-banner" id="audio-banner">
      <span id="audio-status-text">點擊啟動引擎音訊（iOS 請確認靜音鍵已關閉）</span>
      <button type="button" id="btn-start-audio">啟動引擎</button>
    </div>

    <section class="shift-lights" id="shift-lights" aria-label="換檔燈"></section>

    <section class="tach-wrap">
      <canvas id="tach-canvas"></canvas>
    </section>

    <section class="readout-row">
      <div class="rpm-box">
        <div class="rpm-value-line">
          <span class="rpm-num" id="rpm-num">0</span>
          <span class="rpm-unit">RPM</span>
        </div>
        <div class="pill-row">
          <span class="status-pill is-rev" id="pill-rev">斷油</span>
          <span class="status-pill is-bf" id="pill-bf">回火</span>
        </div>
      </div>
      <div class="scope-wrap">
        <canvas id="scope-canvas"></canvas>
      </div>
    </section>

    <section class="controls-row">
      <div class="gear-col">
        <button type="button" class="shift-btn" id="btn-shift-up" aria-label="升檔">▲</button>
        <div class="gear-readout">
          <div class="gear-badge" id="gear-badge">1</div>
          <div class="gear-caption" id="gear-caption">GEAR 1</div>
        </div>
        <button type="button" class="shift-btn" id="btn-shift-down" aria-label="退檔">▼</button>
      </div>
      <div id="throttle-mount"></div>
    </section>
  </main>
`;

const subtitleEl = document.getElementById('subtitle') as HTMLElement;
const btnIgnition = document.getElementById('btn-ignition') as HTMLButtonElement;
const btnTuning = document.getElementById('btn-tuning') as HTMLButtonElement;
const audioBanner = document.getElementById('audio-banner') as HTMLElement;
const audioStatusText = document.getElementById('audio-status-text') as HTMLElement;
const btnStartAudio = document.getElementById('btn-start-audio') as HTMLButtonElement;
const rpmNumEl = document.getElementById('rpm-num') as HTMLElement;
const pillRevEl = document.getElementById('pill-rev') as HTMLElement;
const pillBfEl = document.getElementById('pill-bf') as HTMLElement;
const gearBadgeEl = document.getElementById('gear-badge') as HTMLElement;
const gearCaptionEl = document.getElementById('gear-caption') as HTMLElement;
const btnShiftUp = document.getElementById('btn-shift-up') as HTMLButtonElement;
const btnShiftDown = document.getElementById('btn-shift-down') as HTMLButtonElement;

const shiftLights = new ShiftLightsView(document.getElementById('shift-lights') as HTMLElement);
const tach = new TachometerView(document.getElementById('tach-canvas') as HTMLCanvasElement);
const scope = new OscilloscopeView(document.getElementById('scope-canvas') as HTMLCanvasElement);

function updateHeaderAndGearUi() {
  const preset = getCrankPreset(config);
  subtitleEl.textContent = `${config.cylinders}缸 · ${preset.label} · 紅線 ${Math.round(config.redlineRpm)} RPM`;
  btnIgnition.textContent = config.ignitionEnabled ? '點火 ON' : '熄火';
  btnIgnition.classList.toggle('is-on', config.ignitionEnabled);
  btnIgnition.classList.toggle('is-off', !config.ignitionEnabled);

  const gLabel = gear === 0 ? 'N' : String(gear);
  gearBadgeEl.textContent = gLabel;
  gearCaptionEl.textContent = `GEAR ${gLabel}`;
  btnShiftUp.disabled = gear >= ENGINE_LIMITS.MAX_GEAR;
  btnShiftDown.disabled = gear <= ENGINE_LIMITS.MIN_GEAR;
  tach.setRedline(config.redlineRpm);
}

function updateAudioBanner(status: AudioStatus, detail?: string) {
  audioBanner.classList.remove('is-error', 'is-hidden');
  if (status === 'running') {
    audioBanner.classList.add('is-hidden');
  } else if (status === 'loading') {
    audioStatusText.textContent = detail ?? '正在載入 Wasm 引擎核心…';
    btnStartAudio.style.display = 'none';
  } else if (status === 'paused') {
    audioStatusText.textContent = '音訊已於背景暫停，點擊繼續發動';
    btnStartAudio.textContent = '恢復音訊';
    btnStartAudio.style.display = '';
  } else if (status === 'error') {
    audioBanner.classList.add('is-error');
    audioStatusText.textContent = detail ?? '音訊啟動失敗';
    btnStartAudio.textContent = '重試';
    btnStartAudio.style.display = '';
  } else {
    audioStatusText.textContent = '點擊啟動引擎音訊（iOS 請確認靜音鍵已關閉）';
    btnStartAudio.textContent = '啟動引擎';
    btnStartAudio.style.display = '';
  }
}

const audioClient = new EngineAudioClient(config, {
  onStatusChange: updateAudioBanner,
  onTelemetry: (t) => {
    latestTelemetry = t;
  },
});

const drawer = new TuningDrawer(document.body, config, (updater) => {
  const prev = config;
  const next = sanitizeConfig(updater(prev));
  config = next;
  if (next.defaultGear !== prev.defaultGear) {
    gear = next.defaultGear;
  }
  updateHeaderAndGearUi();
  audioClient.sendConfig(config);
  audioClient.sendControls(throttle, gear, config.ignitionEnabled, 1.0);
  drawer.sync(config);
});

new ThrottleZoneControl(document.getElementById('throttle-mount') as HTMLElement, (val) => {
  throttle = val;
  audioClient.sendControls(throttle, gear, config.ignitionEnabled, 1.0);
});

btnStartAudio.addEventListener('click', () => {
  void audioClient.start();
});

// btnIgnition.addEventListener('click', () => {
//   config = { ...config, ignitionEnabled: !config.ignitionEnabled };
//   updateHeaderAndGearUi();
//   audioClient.sendConfig(config);
//   audioClient.sendControls(throttle, gear, config.ignitionEnabled, 1.0);
// });

function handleIgnition(e: PointerEvent) {
  e.preventDefault();
  config = { ...config, ignitionEnabled: !config.ignitionEnabled };
  updateHeaderAndGearUi();
  audioClient.sendConfig(config);
  audioClient.sendControls(throttle, gear, config.ignitionEnabled, 1.0);
}

btnIgnition.addEventListener('pointerdown', handleIgnition);

btnTuning.addEventListener('click', () => {
  drawer.open(config);
});

// btnShiftUp.addEventListener('pointerdown', () => {
//   if (gear < ENGINE_LIMITS.MAX_GEAR) {
//     gear += 1;
//     updateHeaderAndGearUi();
//     audioClient.sendControls(throttle, gear, config.ignitionEnabled, 1.0);
//   }
// });

// btnShiftDown.addEventListener('pointerdown', () => {
//   if (gear > ENGINE_LIMITS.MIN_GEAR) {
//     gear -= 1;
//     updateHeaderAndGearUi();
//     audioClient.sendControls(throttle, gear, config.ignitionEnabled, 1.0);
//   }
// });

function handleShiftUp(e: PointerEvent) {
  e.preventDefault();
  if (gear < ENGINE_LIMITS.MAX_GEAR) {
    gear += 1;
    updateHeaderAndGearUi();
    audioClient.sendControls(throttle, gear, config.ignitionEnabled, 1.0);
  }
}

function handleShiftDown(e: PointerEvent) {
  e.preventDefault();
  if (gear > ENGINE_LIMITS.MIN_GEAR) {
    gear -= 1;
    updateHeaderAndGearUi();
    audioClient.sendControls(throttle, gear, config.ignitionEnabled, 1.0);
  }
}

btnShiftUp.addEventListener('pointerdown', handleShiftUp);
btnShiftDown.addEventListener('pointerdown', handleShiftDown);

window.addEventListener('resize', () => {
  tach.resize();
  scope.resize();
});

updateHeaderAndGearUi();

function renderLoop() {
  const rpm = latestTelemetry.rpm;
  tach.draw(rpm);
  scope.draw(latestTelemetry.waveform);
  shiftLights.update(rpm, config.redlineRpm);
  rpmNumEl.textContent = String(Math.floor(rpm / 10) * 10);
  pillRevEl.classList.toggle('is-active', latestTelemetry.revLimit);
  pillBfEl.classList.toggle('is-active', latestTelemetry.backfire);
  requestAnimationFrame(renderLoop);
}
requestAnimationFrame(renderLoop);
