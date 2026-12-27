// Return-spring time constant matching Android ThrottleZone.kt (~48 ms)
const THROTTLE_RELEASE_TAU_SEC = 0.048;

export class ThrottleZoneControl {
  private readonly el: HTMLElement;
  private readonly fillEl: HTMLElement;
  private readonly valueEl: HTMLElement;
  private readonly onChange: (value: number) => void;
  // private activePointerId: number | null = null;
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

    this.el.addEventListener('pointerdown', this.handlePointerDown);
    this.el.addEventListener('pointermove', this.handlePointerMove);
    this.el.addEventListener('pointerup', this.handlePointerUp);
    this.el.addEventListener('pointercancel', this.handlePointerUp);
  }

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

  // private readonly handlePointerDown = (e: PointerEvent) => {
  //   e.preventDefault();
  //   this.cancelRelease();
  //   this.activePointerId = e.pointerId;
  //   try {
  //     this.el.setPointerCapture(e.pointerId);
  //   } catch {
  //     // Ignore if pointer capture isn't supported
  //   }
  //   this.setThrottle(this.valueFromEvent(e));
  // };

  private readonly pointers = new Map<number, number>(); // pointerId -> throttle value

  private readonly handlePointerDown = (e: PointerEvent) => {
    e.preventDefault();
    this.cancelRelease();
    try {
      this.el.setPointerCapture(e.pointerId);
    } catch {
      // ignore
    }
    const val = this.valueFromEvent(e);
    this.pointers.set(e.pointerId, val);
    this.setThrottle(val);
  };

  // private readonly handlePointerMove = (e: PointerEvent) => {
  //   if (this.activePointerId !== e.pointerId) return;
  //   e.preventDefault();
  //   this.setThrottle(this.valueFromEvent(e));
  // };

  private readonly handlePointerMove = (e: PointerEvent) => {
    if (!this.pointers.has(e.pointerId)) return;
    e.preventDefault();
    const val = this.valueFromEvent(e);
    this.pointers.set(e.pointerId, val);
    this.setThrottle(val);
  };

  // private readonly handlePointerUp = (e: PointerEvent) => {
  //   if (this.activePointerId !== e.pointerId) return;
  //   this.activePointerId = null;
  //   this.startReleaseSpring();
  // };

  private readonly handlePointerUp = (e: PointerEvent) => {
    if (!this.pointers.has(e.pointerId)) return;
    this.pointers.delete(e.pointerId);
    if (this.pointers.size > 0) {
      const remaining = Array.from(this.pointers.values());
      this.setThrottle(remaining[remaining.length - 1]);
    } else {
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
    this.el.removeEventListener('pointerdown', this.handlePointerDown);
    this.el.removeEventListener('pointermove', this.handlePointerMove);
    this.el.removeEventListener('pointerup', this.handlePointerUp);
    this.el.removeEventListener('pointercancel', this.handlePointerUp);
  }
}
