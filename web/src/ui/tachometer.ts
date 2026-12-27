import { PALETTE } from './palette';

const START_DEG = 135;
const SWEEP_DEG = 270;

function dynamicMaxRpm(redlineRpm: number): number {
  const raw = redlineRpm * 1.18;
  const step = 2000;
  return Math.min(24000, Math.max(8000, Math.ceil(raw / step) * step));
}

function degToRad(deg: number): number {
  return (deg * Math.PI) / 180;
}

export class TachometerView {
  private readonly canvas: HTMLCanvasElement;
  private readonly ctx: CanvasRenderingContext2D;
  private readonly staticCanvas: HTMLCanvasElement;
  private readonly staticCtx: CanvasRenderingContext2D;
  private width = 0;
  private height = 0;
  private dpr = 1;
  private redlineRpm = 14000;
  private maxRpm = dynamicMaxRpm(14000);
  private staticDirty = true;

  constructor(canvas: HTMLCanvasElement) {
    this.canvas = canvas;
    const ctx = canvas.getContext('2d');
    if (!ctx) throw new Error('2D context unavailable for Tachometer');
    this.ctx = ctx;

    this.staticCanvas = document.createElement('canvas');
    const sCtx = this.staticCanvas.getContext('2d');
    if (!sCtx) throw new Error('2D static context unavailable for Tachometer');
    this.staticCtx = sCtx;
  }

  setRedline(redlineRpm: number) {
    if (this.redlineRpm !== redlineRpm) {
      this.redlineRpm = redlineRpm;
      this.maxRpm = dynamicMaxRpm(redlineRpm);
      this.staticDirty = true;
    }
  }

  resize() {
    const rect = this.canvas.getBoundingClientRect();
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const w = Math.max(1, Math.floor(rect.width));
    const h = Math.max(1, Math.floor(rect.height));
    if (w !== this.width || h !== this.height || dpr !== this.dpr) {
      this.width = w;
      this.height = h;
      this.dpr = dpr;
      this.canvas.width = Math.floor(w * dpr);
      this.canvas.height = Math.floor(h * dpr);
      this.staticCanvas.width = Math.floor(w * dpr);
      this.staticCanvas.height = Math.floor(h * dpr);
      this.staticDirty = true;
    }
  }

  private rebuildStaticLayer() {
    const ctx = this.staticCtx;
    const w = this.width;
    const h = this.height;
    ctx.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
    ctx.clearRect(0, 0, w, h);

    const cx = w / 2;
    const cy = h / 2;
    const radius = Math.min(w, h) * 0.43;
    const ringStroke = 10;
    const tickOuter = radius - ringStroke / 2 - 2;
    const majorLen = 14;
    const minorLen = 7;
    const labelRadius = tickOuter - majorLen - 14;

    const startRad = degToRad(START_DEG);
    const endRad = degToRad(START_DEG + SWEEP_DEG);

    // Base track arc
    ctx.lineCap = 'round';
    ctx.lineWidth = ringStroke;
    ctx.strokeStyle = PALETTE.panelBorder;
    ctx.beginPath();
    ctx.arc(cx, cy, radius, startRad, endRad);
    ctx.stroke();

    // Redline arc
    const redFrac = Math.min(1, Math.max(0, this.redlineRpm / this.maxRpm));
    if (redFrac < 1) {
      const redStart = degToRad(START_DEG + redFrac * SWEEP_DEG);
      ctx.strokeStyle = PALETTE.shiftRed;
      ctx.beginPath();
      ctx.arc(cx, cy, radius, redStart, endRad);
      ctx.stroke();
    }

    // Ticks
    const majorStep = this.maxRpm > 12000 ? 2000 : 1000;
    const minorStep = majorStep / 2;
    ctx.lineCap = 'butt';

    for (let rpm = 0; rpm <= this.maxRpm + 0.5; rpm += minorStep) {
      const isMajor = rpm % majorStep < 0.5 || majorStep - (rpm % majorStep) < 0.5;
      const rad = degToRad(START_DEG + (rpm / this.maxRpm) * SWEEP_DEG);
      const dx = Math.cos(rad);
      const dy = Math.sin(rad);
      const len = isMajor ? majorLen : minorLen;
      ctx.strokeStyle = isMajor ? PALETTE.textSecondary : PALETTE.panelBorder;
      ctx.lineWidth = isMajor ? 2 : 1.5;
      ctx.beginPath();
      ctx.moveTo(cx + dx * tickOuter, cy + dy * tickOuter);
      ctx.lineTo(cx + dx * (tickOuter - len), cy + dy * (tickOuter - len));
      ctx.stroke();
    }

    // Numeric labels
    ctx.fillStyle = PALETTE.textSecondary;
    ctx.font = '600 11px system-ui, -apple-system, sans-serif';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    for (let rpm = 0; rpm <= this.maxRpm + 0.5; rpm += majorStep) {
      const rad = degToRad(START_DEG + (rpm / this.maxRpm) * SWEEP_DEG);
      ctx.fillText(String(Math.round(rpm / 1000)), cx + Math.cos(rad) * labelRadius, cy + Math.sin(rad) * labelRadius);
    }

    ctx.fillStyle = 'rgba(139, 151, 168, 0.72)';
    ctx.font = '600 10px system-ui, -apple-system, sans-serif';
    ctx.fillText('RPM x1000', cx, cy + radius * 0.42);

    this.staticDirty = false;
  }

  draw(rpm: number) {
    if (this.width === 0 || this.height === 0) this.resize();
    if (this.staticDirty) this.rebuildStaticLayer();

    const ctx = this.ctx;
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.clearRect(0, 0, this.canvas.width, this.canvas.height);
    ctx.drawImage(this.staticCanvas, 0, 0);

    ctx.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
    const cx = this.width / 2;
    const cy = this.height / 2;
    const radius = Math.min(this.width, this.height) * 0.43;
    const ringStroke = 10;
    const needleLength = radius - ringStroke / 2 - 4;
    const tailLength = radius * 0.14;

    const frac = Math.min(1, Math.max(0, rpm / this.maxRpm));
    const startRad = degToRad(START_DEG);
    const curRad = degToRad(START_DEG + frac * SWEEP_DEG);

    if (frac > 0.002) {
      // Soft outer glow
      ctx.lineCap = 'round';
      ctx.lineWidth = ringStroke * 2.2;
      ctx.strokeStyle = 'rgba(255, 179, 0, 0.16)';
      ctx.beginPath();
      ctx.arc(cx, cy, radius, startRad, curRad);
      ctx.stroke();

      // Active arc color matches RPM zone
      ctx.lineWidth = ringStroke;
      ctx.strokeStyle =
        rpm >= this.redlineRpm * 0.96
          ? PALETTE.shiftRed
          : rpm >= this.redlineRpm * 0.72
            ? PALETTE.accent
            : PALETTE.cyan;
      ctx.beginPath();
      ctx.arc(cx, cy, radius, startRad, curRad);
      ctx.stroke();
    }

    // Needle
    const dx = Math.cos(curRad);
    const dy = Math.sin(curRad);
    ctx.lineCap = 'round';
    ctx.lineWidth = 4;
    ctx.strokeStyle = PALETTE.needle;
    ctx.beginPath();
    ctx.moveTo(cx - dx * tailLength, cy - dy * tailLength);
    ctx.lineTo(cx + dx * needleLength, cy + dy * needleLength);
    ctx.stroke();

    // Hub
    ctx.fillStyle = PALETTE.needle;
    ctx.beginPath();
    ctx.arc(cx, cy, 9, 0, Math.PI * 2);
    ctx.fill();

    ctx.fillStyle = PALETTE.panel;
    ctx.beginPath();
    ctx.arc(cx, cy, 4, 0, Math.PI * 2);
    ctx.fill();
  }
}
