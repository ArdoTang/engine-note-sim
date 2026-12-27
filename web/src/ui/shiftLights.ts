const LIGHT_COUNT = 7;
const BASE_THRESHOLD = 0.70;
const STEP = 0.045;

export class ShiftLightsView {
  private readonly leds: HTMLSpanElement[] = [];

  constructor(container: HTMLElement) {
    container.innerHTML = '';
    for (let i = 0; i < LIGHT_COUNT; i++) {
      const dot = document.createElement('span');
      dot.className = 'shift-led';
      dot.dataset.zone = i <= 2 ? 'green' : i <= 4 ? 'amber' : 'red';
      container.appendChild(dot);
      this.leds.push(dot);
    }
  }

  update(rpm: number, redlineRpm: number) {
    const frac = Math.min(1.2, Math.max(0, rpm / Math.max(1, redlineRpm)));
    for (let i = 0; i < this.leds.length; i++) {
      const lit = frac >= BASE_THRESHOLD + i * STEP;
      this.leds[i].classList.toggle('is-lit', lit);
    }
  }
}
