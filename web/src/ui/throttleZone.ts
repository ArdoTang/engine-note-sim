// Return-spring time constant matching Android ThrottleZone.kt (~48 ms)
const THROTTLE_RELEASE_TAU_SEC = 0.048;

export class ThrottleZoneControl {
  private readonly el: HTMLElement;
  private readonly fillEl: HTMLElement;
  private readonly valueEl: HTMLElement;
  private readonly onChange: (value: number) => void;
  private readonly pointers = new Map<number, number>(); // pointerId -> throttle value
  private activePointerId: number | null = null;
  private value = 0;
  private releaseRaf: number | null = null;
  private lastReleaseTs = 0;

  constructor(container: HTMLElement, onChange: (value: number) => void) {
    this.el = container;
    this.onChange = onChange;

    this.el.classList.add('throttle-zone');
    this.el.innerHTML = `
      <div class="throttle-fill"></div>
      <div class="throttle-grid"></div>
      <span class="throttle-label">THROTTLE</span>
      <span class="throttle-pct">0%</span>
    `;

    this.fillEl = this.el.querySelector('.throttle-fill') as HTMLElement;
    this.valueEl = this.el.querySelector('.throttle-pct') as HTMLElement;

    const grid = this.el.querySelector('.throttle-grid') as HTMLElement;
    for (let i = 1; i <= 9; i++) {
      const line = document.createElement('span');
      line.className = 'throttle-grid-line';
      line.style.top = `${i * 10}%`;
      grid.appendChild(line);
    }

    this.el.addEventListener('touchstart', this.preventTouchDefault, { passive: false });
    this.el.addEventListener('touchmove', this.preventTouchDefault, { passive: false });

    // 僅在元素上監聽 pointerdown，移動與放開改綁定在 window，避免 setPointerCapture 鎖死其他按鈕
    this.el.addEventListener('pointerdown', this.handlePointerDown);
    window.addEventListener('pointermove', this.handlePointerMove);
    window.addEventListener('pointerup', this.handlePointerUp);
    window.addEventListener('pointercancel', this.handlePointerUp);
  }

  private readonly preventTouchDefault = (e: TouchEvent) => {
    if (e.cancelable) e.preventDefault();
  };

  private cancelRelease() {
    if (this.releaseRaf !== null) {
      cancelAnimationFrame(this.releaseRaf);
      this.releaseRaf = null;
    }
  }

  private setThrottle(next: number) {
    const clamped = Math.min(1, Math.max(0, next));
    this.value = clamped;
    this.fillEl.style.height = `${clamped * 100}%`;
    this.valueEl.textContent = `${Math.round(clamped * 100)}%`;
    this.onChange(clamped);
  }

  private valueFromEvent(e: PointerEvent): number {
    const rect = this.el.getBoundingClientRect();
    const h = Math.max(1, rect.height);
    return Math.min(1, Math.max(0, 1 - (e.clientY - rect.top) / h));
  }

  private readonly handlePointerDown = (e: PointerEvent) => {
    e.preventDefault();
    this.cancelRelease();
    const val = this.valueFromEvent(e);
    this.pointers.set(e.pointerId, val);
    this.activePointerId = e.pointerId;
    this.setThrottle(val);
  };

  private readonly handlePointerMove = (e: PointerEvent) => {
    if (!this.pointers.has(e.pointerId)) return;
    const val = this.valueFromEvent(e);
    this.pointers.set(e.pointerId, val);
    if (this.activePointerId === e.pointerId) {
      this.setThrottle(val);
    }
  };

  private readonly handlePointerUp = (e: PointerEvent) => {
    if (!this.pointers.has(e.pointerId)) return;
    this.pointers.delete(e.pointerId);

    if (this.pointers.size > 0) {
      const entries = Array.from(this.pointers.entries());
      const [nextId, nextVal] = entries[entries.length - 1];
      this.activePointerId = nextId;
      this.setThrottle(nextVal);
    } else {
      this.activePointerId = null;
      this.startReleaseSpring();
    }
  };

  private startReleaseSpring() {
    this.cancelRelease();
    if (this.value <= 0.005) {
      this.setThrottle(0);
      return;
    }
    this.lastReleaseTs = performance.now();
    const tick = (now: number) => {
      const dt = Math.min(0.05, Math.max(0, (now - this.lastReleaseTs) / 1000));
      this.lastReleaseTs = now;
      const next = this.value * Math.exp(-dt / THROTTLE_RELEASE_TAU_SEC);
      if (next <= 0.005) {
        this.setThrottle(0);
        this.releaseRaf = null;
        return;
      }
      this.setThrottle(next);
      this.releaseRaf = requestAnimationFrame(tick);
    };
    this.releaseRaf = requestAnimationFrame(tick);
  }

  dispose() {
    this.cancelRelease();
    this.el.removeEventListener('touchstart', this.preventTouchDefault);
    this.el.removeEventListener('touchmove', this.preventTouchDefault);
    this.el.removeEventListener('pointerdown', this.handlePointerDown);
    window.removeEventListener('pointermove', this.handlePointerMove);
    window.removeEventListener('pointerup', this.handlePointerUp);
    window.removeEventListener('pointercancel', this.handlePointerUp);
  }
}
