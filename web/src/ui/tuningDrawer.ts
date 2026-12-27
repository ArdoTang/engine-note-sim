import {
  ENGINE_LIMITS,
  type EngineConfig,
  crankPresetsFor,
  getCrankPreset,
} from '../types/engine';

export class TuningDrawer {
  private readonly overlay: HTMLElement;
  private readonly body: HTMLElement;
  private config: EngineConfig;
  private readonly onChange: (updater: (prev: EngineConfig) => EngineConfig) => void;

  constructor(
    mount: HTMLElement,
    initialConfig: EngineConfig,
    onChange: (updater: (prev: EngineConfig) => EngineConfig) => void,
  ) {
    this.config = initialConfig;
    this.onChange = onChange;

    this.overlay = document.createElement('div');
    this.overlay.className = 'drawer-overlay hidden';
    this.overlay.innerHTML = `
      <div class="drawer-sheet" role="dialog" aria-modal="true" aria-label="引擎調校">
        <div class="drawer-header">
          <h2>引擎調校</h2>
          <button type="button" class="btn-chip" data-close>完成</button>
        </div>
        <div class="drawer-body"></div>
      </div>
    `;
    this.body = this.overlay.querySelector('.drawer-body') as HTMLElement;

    this.overlay.addEventListener('click', (e) => {
      if (e.target === this.overlay) this.close();
    });
    this.overlay.querySelector('[data-close]')?.addEventListener('click', () => this.close());

    mount.appendChild(this.overlay);
    this.render();
  }

  open(config: EngineConfig) {
    this.config = config;
    this.render();
    this.overlay.classList.remove('hidden');
  }

  close() {
    this.overlay.classList.add('hidden');
  }

  sync(config: EngineConfig) {
    this.config = config;
    if (!this.overlay.classList.contains('hidden')) {
      this.render();
    }
  }

  private emit(updater: (prev: EngineConfig) => EngineConfig, rerender = false) {
    this.onChange(updater);
    if (rerender) {
      this.render();
    }
  }

  private addGroup(title: string) {
    const el = document.createElement('div');
    el.className = 'tuning-group-title';
    el.textContent = title;
    this.body.appendChild(el);
  }

  private addDivider() {
    const hr = document.createElement('div');
    hr.className = 'tuning-divider';
    this.body.appendChild(hr);
  }

  private addChipRow(title: string, items: Array<{ label: string; selected: boolean; onClick: () => void }>) {
    const wrap = document.createElement('div');
    wrap.className = 'tuning-block';
    const label = document.createElement('div');
    label.className = 'tuning-label';
    label.textContent = title;
    wrap.appendChild(label);

    const row = document.createElement('div');
    row.className = 'chip-row';
    for (const item of items) {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = `btn-chip${item.selected ? ' is-selected' : ''}`;
      btn.textContent = item.label;
      btn.addEventListener('click', item.onClick);
      row.appendChild(btn);
    }
    wrap.appendChild(row);
    this.body.appendChild(wrap);
  }

  private addSlider(opts: {
    title: string;
    hint?: string;
    value: number;
    min: number;
    max: number;
    step: number;
    format: (v: number) => string;
    onInput: (v: number) => void;
  }) {
    const wrap = document.createElement('div');
    wrap.className = 'tuning-block';

    const top = document.createElement('div');
    top.className = 'slider-header';
    const titleEl = document.createElement('span');
    titleEl.className = 'tuning-label';
    titleEl.textContent = opts.title;
    const badge = document.createElement('span');
    badge.className = 'slider-badge';
    badge.textContent = opts.format(opts.value);
    top.append(titleEl, badge);
    wrap.appendChild(top);

    const input = document.createElement('input');
    input.type = 'range';
    input.className = 'tuning-slider';
    input.min = String(opts.min);
    input.max = String(opts.max);
    input.step = String(opts.step);
    input.value = String(opts.value);
    input.addEventListener('input', () => {
      const val = Number(input.value);
      badge.textContent = opts.format(val);
      opts.onInput(val);
    });
    wrap.appendChild(input);

    if (opts.hint) {
      const hintEl = document.createElement('div');
      hintEl.className = 'tuning-hint';
      hintEl.textContent = opts.hint;
      wrap.appendChild(hintEl);
    }

    this.body.appendChild(wrap);
  }

  private addSwitch(title: string, checked: boolean, onToggle: (next: boolean) => void) {
    const row = document.createElement('label');
    row.className = 'switch-row';
    const label = document.createElement('span');
    label.className = 'tuning-label';
    label.textContent = title;
    const input = document.createElement('input');
    input.type = 'checkbox';
    input.className = 'tuning-switch';
    input.checked = checked;
    input.addEventListener('change', () => onToggle(input.checked));
    row.append(label, input);
    this.body.appendChild(row);
  }

  private render() {
    const cfg = this.config;
    const presets = crankPresetsFor(cfg.cylinders);
    const activePreset = getCrankPreset(cfg);
    this.body.innerHTML = '';

    this.addGroup('引擎本體');
    this.addChipRow(
      '汽缸數（引擎本體）',
      [1, 2, 3, 4, 5, 6].map((count) => ({
        label: String(count),
        selected: cfg.cylinders === count,
        onClick: () => this.emit((p) => ({ ...p, cylinders: count }), true),
      })),
    );
    this.addChipRow(
      '曲軸（點火間隔角）',
      presets.map((preset) => ({
        label: preset.label,
        selected: activePreset.id === preset.id,
        onClick: () => this.emit((p) => ({ ...p, crankPresetId: preset.id }), true),
      })),
    );
    this.addSlider({
      title: '怠速馬達／節氣門止擋',
      value: cfg.idleRpm,
      min: ENGINE_LIMITS.MIN_IDLE_RPM,
      max: ENGINE_LIMITS.MAX_IDLE_RPM,
      step: 50,
      format: (v) => `${Math.round(v)} RPM`,
      onInput: (v) => this.emit((p) => ({ ...p, idleRpm: v })),
    });
    this.addSlider({
      title: 'ECU 斷油轉速',
      value: cfg.redlineRpm,
      min: ENGINE_LIMITS.MIN_REDLINE_RPM,
      max: ENGINE_LIMITS.MAX_REDLINE_RPM,
      step: 100,
      format: (v) => `${Math.round(v)} RPM`,
      onInput: (v) => this.emit((p) => ({ ...p, redlineRpm: v })),
    });
    this.addChipRow(
      '變速箱（起始檔位）',
      [0, 1, 2, 3, 4, 5, 6].map((g) => ({
        label: g === 0 ? 'N' : String(g),
        selected: cfg.defaultGear === g,
        onClick: () => this.emit((p) => ({ ...p, defaultGear: g }), true),
      })),
    );

    this.addDivider();
    this.addGroup('傳動與操駕');
    this.addSlider({
      title: '飛輪／曲軸慣性',
      hint: '← 沉穩重飛輪 ｜ 輕快高轉速 →',
      value: cfg.revResponse * 100,
      min: 0,
      max: 100,
      step: 1,
      format: (v) => `${Math.round(v)}%`,
      onInput: (v) => this.emit((p) => ({ ...p, revResponse: v / 100 })),
    });
    this.addSlider({
      title: '離合器／後輪檔煞',
      hint: '← 滑順滑行 ｜ 強烈檔煞 →',
      value: cfg.engineBrakeIntensity * 100,
      min: 0,
      max: 100,
      step: 1,
      format: (v) => `${Math.round(v)}%`,
      onInput: (v) => this.emit((p) => ({ ...p, engineBrakeIntensity: v / 100 })),
    });
    this.addSlider({
      title: 'ECU 點火線圈（斷油頻率）',
      hint: '← 緩慢噠噠 ｜ 急促連擊 →',
      value: cfg.revLimitFreqHz,
      min: ENGINE_LIMITS.MIN_REV_LIMIT_FREQ_HZ,
      max: ENGINE_LIMITS.MAX_REV_LIMIT_FREQ_HZ,
      step: 0.5,
      format: (v) => `${v.toFixed(1)} Hz`,
      onInput: (v) => this.emit((p) => ({ ...p, revLimitFreqHz: v })),
    });

    this.addDivider();
    this.addGroup('進氣與排氣管路');
    this.addSlider({
      title: '頭中段集合管（高轉嘶吼）',
      hint: '← 溫潤收斂 ｜ 金屬咆哮 →',
      value: cfg.highRpmHowl * 100,
      min: 0,
      max: 100,
      step: 1,
      format: (v) => `${Math.round(v)}%`,
      onInput: (v) => this.emit((p) => ({ ...p, highRpmHowl: v / 100 })),
    });
    this.addSlider({
      title: '空濾盒／集氣箱（進氣吼聲）',
      hint: '← 內斂安靜 ｜ 大開油門集氣箱吼聲 →',
      value: cfg.intakeRoar * 100,
      min: 0,
      max: 100,
      step: 1,
      format: (v) => `${Math.round(v)}%`,
      onInput: (v) => this.emit((p) => ({ ...p, intakeRoar: v / 100 })),
    });
    this.addSlider({
      title: '尾段消音桶（低頻渾厚）',
      hint: '← 清亮 600cc ｜ 渾厚 1000cc →',
      value: cfg.exhaustBass * 100,
      min: 0,
      max: 100,
      step: 1,
      format: (v) => `${Math.round(v)}%`,
      onInput: (v) => this.emit((p) => ({ ...p, exhaustBass: v / 100 })),
    });
    this.addSlider({
      title: '燃燒室／火星塞（爆燃脆感）',
      hint: '← 圓潤低鳴 ｜ 尖銳爆裂 →',
      value: cfg.combustionCrispness * 100,
      min: 0,
      max: 100,
      step: 1,
      format: (v) => `${Math.round(v)}%`,
      onInput: (v) => this.emit((p) => ({ ...p, combustionCrispness: v / 100 })),
    });
    this.addSlider({
      title: '排氣中段（排氣氣流聲）',
      hint: '← 乾淨脈衝 ｜ 強勁氣流噪聲 →',
      value: cfg.exhaustFlow * 100,
      min: 0,
      max: 100,
      step: 1,
      format: (v) => `${Math.round(v)}%`,
      onInput: (v) => this.emit((p) => ({ ...p, exhaustFlow: v / 100 })),
    });
    this.addSlider({
      title: '尾段出口（明暗厚薄）',
      hint: '← 低沉厚實 ｜ 清亮尖銳 →',
      value: cfg.toneThickness * 100,
      min: 0,
      max: 100,
      step: 1,
      format: (v) => `${Math.round(v)}%`,
      onInput: (v) => this.emit((p) => ({ ...p, toneThickness: v / 100 })),
    });
    this.addSlider({
      title: '頭段管徑（粗管低↔細管高）',
      hint: '← 粗管低沉 (55 Hz) ｜ 細管高亢 (200 Hz) →',
      value: cfg.exhaustFreqHz,
      min: ENGINE_LIMITS.MIN_EXHAUST_FREQ_HZ,
      max: ENGINE_LIMITS.MAX_EXHAUST_FREQ_HZ,
      step: 1,
      format: (v) => `${Math.round(v)} Hz`,
      onInput: (v) => this.emit((p) => ({ ...p, exhaustFreqHz: v })),
    });
    this.addSlider({
      title: '排氣管桶身（金屬共鳴）',
      hint: '← 悶實安靜 ｜ 空管金屬感 →',
      value: cfg.exhaustResonance * 100,
      min: 0,
      max: 100,
      step: 1,
      format: (v) => `${Math.round(v)}%`,
      onInput: (v) => this.emit((p) => ({ ...p, exhaustResonance: v / 100 })),
    });
    this.addSlider({
      title: '消音塞／排氣閥門（開放度）',
      hint: '← 原廠抑制 ｜ 直通全開 →',
      value: cfg.exhaustOpenness * 100,
      min: 0,
      max: 100,
      step: 1,
      format: (v) => `${Math.round(v)}%`,
      onInput: (v) => this.emit((p) => ({ ...p, exhaustOpenness: v / 100 })),
    });

    this.addDivider();
    this.addGroup('尾段回火系統');
    this.addSwitch(
      cfg.backfireEnabled ? '二次進氣／尾段回火（開啟）' : '二次進氣／尾段回火（關閉）',
      cfg.backfireEnabled,
      (enabled) => this.emit((p) => ({ ...p, backfireEnabled: enabled }), true),
    );
    if (cfg.backfireEnabled) {
      this.addSlider({
        title: '尾段回火（觸發頻率）',
        hint: '← 偶爾回火 ｜ 頻繁連爆 →',
        value: cfg.backfireFrequency * 100,
        min: 0,
        max: 100,
        step: 1,
        format: (v) => `${Math.round(v)}%`,
        onInput: (v) => this.emit((p) => ({ ...p, backfireFrequency: v / 100 })),
      });
      this.addSlider({
        title: '尾段回火（爆音強度）',
        hint: '← 溫和收油 ｜ 炸街爆音 →',
        value: cfg.backfireIntensity * 100,
        min: 0,
        max: 100,
        step: 1,
        format: (v) => `${Math.round(v)}%`,
        onInput: (v) => this.emit((p) => ({ ...p, backfireIntensity: v / 100 })),
      });
      this.addSlider({
        title: '尾段出口（回火音色）',
        hint: '← 悶響低爆 (420 Hz) ｜ 脆爆尖響 (1800 Hz) →',
        value: cfg.backfireTone * 100,
        min: 0,
        max: 100,
        step: 1,
        format: (v) => `${Math.round(v)}%`,
        onInput: (v) => this.emit((p) => ({ ...p, backfireTone: v / 100 })),
      });
      this.addSlider({
        title: '排氣尾段（連發上限）',
        value: cfg.backfireMaxPops,
        min: ENGINE_LIMITS.MIN_BACKFIRE_MAX_POPS,
        max: ENGINE_LIMITS.MAX_BACKFIRE_MAX_POPS,
        step: 1,
        format: (v) => `${Math.round(v)} 發`,
        onInput: (v) => this.emit((p) => ({ ...p, backfireMaxPops: Math.round(v) })),
      });
    }
  }
}
