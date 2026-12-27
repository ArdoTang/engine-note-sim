export interface CrankPreset {
  id: string;
  label: string;
  anglesDeg: number[];
}

export interface EngineConfig {
  cylinders: number;
  crankPresetId: string;
  defaultGear: number;
  ignitionEnabled: boolean;
  redlineRpm: number;
  idleRpm: number;
  revResponse: number;
  engineBrakeIntensity: number;
  revLimitFreqHz: number;
  combustionCrispness: number;
  exhaustFlow: number;
  toneThickness: number;
  exhaustFreqHz: number;
  exhaustResonance: number;
  exhaustOpenness: number;
  highRpmHowl: number;
  intakeRoar: number;
  exhaustBass: number;
  backfireEnabled: boolean;
  backfireFrequency: number;
  backfireIntensity: number;
  backfireTone: number;
  backfireMaxPops: number;
}

export interface TelemetryState {
  rpm: number;
  load: number;
  gear: number;
  revLimit: boolean;
  backfire: boolean;
  waveform: Float32Array;
}

export const ENGINE_LIMITS = {
  MIN_CYLINDERS: 1,
  MAX_CYLINDERS: 6,
  MIN_GEAR: 0,
  MAX_GEAR: 6,
  MIN_REDLINE_RPM: 4000,
  MAX_REDLINE_RPM: 20000,
  MIN_IDLE_RPM: 900,
  MAX_IDLE_RPM: 2500,
  MIN_REV_LIMIT_FREQ_HZ: 10,
  MAX_REV_LIMIT_FREQ_HZ: 25,
  MIN_EXHAUST_FREQ_HZ: 55,
  MAX_EXHAUST_FREQ_HZ: 200,
  MIN_BACKFIRE_MAX_POPS: 1,
  MAX_BACKFIRE_MAX_POPS: 5,
  TELEMETRY_WAVEFORM_OFFSET: 8,
  TELEMETRY_WAVEFORM_SIZE: 512,
  TELEMETRY_SIZE: 520,
} as const;

export const PRESETS_BY_CYLINDERS: Record<number, CrankPreset[]> = {
  1: [{ id: 'c1_720', label: '720° 單缸', anglesDeg: [0] }],
  2: [
    { id: 'c2_180', label: '180°', anglesDeg: [0, 180] },
    { id: 'c2_270', label: '270°', anglesDeg: [0, 270] },
    { id: 'c2_360', label: '360°', anglesDeg: [0, 360] },
  ],
  3: [
    { id: 'c3_120', label: '120° 等間隔', anglesDeg: [0, 240, 480] },
    { id: 'c3_tplane', label: 'T-plane', anglesDeg: [0, 180, 450] },
  ],
  4: [
    { id: 'c4_180', label: '180° 直四', anglesDeg: [0, 180, 360, 540] },
    { id: 'c4_cross', label: '十字曲軸', anglesDeg: [0, 270, 450, 540] },
  ],
  5: [{ id: 'c5_144', label: '144° 等間隔', anglesDeg: [0, 144, 288, 432, 576] }],
  6: [{ id: 'c6_120', label: '120° 等間隔', anglesDeg: [0, 120, 240, 360, 480, 600] }],
};

export function clamp(v: number, lo: number, hi: number): number {
  return v < lo ? lo : v > hi ? hi : v;
}

export function crankPresetsFor(cylinders: number): CrankPreset[] {
  const safe = clamp(Math.round(cylinders), ENGINE_LIMITS.MIN_CYLINDERS, ENGINE_LIMITS.MAX_CYLINDERS);
  return PRESETS_BY_CYLINDERS[safe] ?? PRESETS_BY_CYLINDERS[4];
}

export function getCrankPreset(config: EngineConfig): CrankPreset {
  const list = crankPresetsFor(config.cylinders);
  return list.find((p) => p.id === config.crankPresetId) ?? list[0];
}

export function createDefaultConfig(): EngineConfig {
  return {
    cylinders: 4,
    crankPresetId: 'c4_180',
    defaultGear: 1,
    ignitionEnabled: true,
    redlineRpm: 14000,
    idleRpm: 1350,
    revResponse: 0.55,
    engineBrakeIntensity: 0.50,
    revLimitFreqHz: 17,
    combustionCrispness: 0.65,
    exhaustFlow: 0.42,
    toneThickness: 0.60,
    exhaustFreqHz: 118,
    exhaustResonance: 0.58,
    exhaustOpenness: 0.72,
    highRpmHowl: 0.72,
    intakeRoar: 0.55,
    exhaustBass: 0.60,
    backfireEnabled: true,
    backfireFrequency: 0.48,
    backfireIntensity: 0.45,
    backfireTone: 0.55,
    backfireMaxPops: 3,
  };
}

export function sanitizeConfig(raw: EngineConfig): EngineConfig {
  const cylinders = clamp(Math.round(raw.cylinders), ENGINE_LIMITS.MIN_CYLINDERS, ENGINE_LIMITS.MAX_CYLINDERS);
  const presets = crankPresetsFor(cylinders);
  const crankPresetId = presets.some((p) => p.id === raw.crankPresetId) ? raw.crankPresetId : presets[0].id;
  return {
    ...raw,
    cylinders,
    crankPresetId,
    defaultGear: clamp(Math.round(raw.defaultGear), ENGINE_LIMITS.MIN_GEAR, ENGINE_LIMITS.MAX_GEAR),
    redlineRpm: clamp(raw.redlineRpm, ENGINE_LIMITS.MIN_REDLINE_RPM, ENGINE_LIMITS.MAX_REDLINE_RPM),
    idleRpm: clamp(raw.idleRpm, ENGINE_LIMITS.MIN_IDLE_RPM, ENGINE_LIMITS.MAX_IDLE_RPM),
    revResponse: clamp(raw.revResponse, 0, 1),
    engineBrakeIntensity: clamp(raw.engineBrakeIntensity, 0, 1),
    revLimitFreqHz: clamp(raw.revLimitFreqHz, ENGINE_LIMITS.MIN_REV_LIMIT_FREQ_HZ, ENGINE_LIMITS.MAX_REV_LIMIT_FREQ_HZ),
    combustionCrispness: clamp(raw.combustionCrispness, 0, 1),
    exhaustFlow: clamp(raw.exhaustFlow, 0, 1),
    toneThickness: clamp(raw.toneThickness, 0, 1),
    exhaustFreqHz: clamp(raw.exhaustFreqHz, ENGINE_LIMITS.MIN_EXHAUST_FREQ_HZ, ENGINE_LIMITS.MAX_EXHAUST_FREQ_HZ),
    exhaustResonance: clamp(raw.exhaustResonance, 0, 1),
    exhaustOpenness: clamp(raw.exhaustOpenness, 0, 1),
    highRpmHowl: clamp(raw.highRpmHowl, 0, 1),
    intakeRoar: clamp(raw.intakeRoar, 0, 1),
    exhaustBass: clamp(raw.exhaustBass, 0, 1),
    backfireFrequency: clamp(raw.backfireFrequency, 0, 1),
    backfireIntensity: clamp(raw.backfireIntensity, 0, 1),
    backfireTone: clamp(raw.backfireTone, 0, 1),
    backfireMaxPops: clamp(Math.round(raw.backfireMaxPops), ENGINE_LIMITS.MIN_BACKFIRE_MAX_POPS, ENGINE_LIMITS.MAX_BACKFIRE_MAX_POPS),
  };
}
