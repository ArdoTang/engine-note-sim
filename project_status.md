# engine-note-sim 專案狀態與修正紀錄

> 更新日期：2026-12-25（第十四輪：融入式換檔頓挫聲、加快空檔慣量、`pow(t, 1.6)` 低開度柔和油門、修復熄火靜音與重啟轉速瞬移、縮短五六檔離合器間隔、動態高轉遮蔽抑制與 `180–485 Hz` 爆發瞬態）

## 0. 第十四輪修正：六項實測問題修正

### 0.1 修正內容（`EngineSynth.h/.cpp`）
1. **融入引擎的換檔頓挫聲＋平滑離合器切斷包絡**：
   - `clunkSig` 改混入 `masterEarTilt_` **之前**的 `preMaster`，帶通下移至 `420–1,400 Hz`，拉長衰減（體 `36 ms`、噪聲 `12 ms`）、整體增益由 `0.48f` 下調至 `0.22f`。
   - 原先硬切 `shiftDip = 0.42f` 改為 `~10 ms` 平滑斜坡 `shiftDipGain_`（目標 `0.48f`）。
2. **加快空檔拉轉速度**：空檔 `inertia` 由 `0.065f` 下調至四缸 `0.022f`、單/雙缸 `0.032f`。
3. **指數／冪次油門曲線**：`effThrottle` 改經 `std::pow(rawT, 1.6f)`（`autoBlipEnv` 退檔補油維持不壓縮）。
4. **修復熄火靜音與重啟轉速瞬移**：
   - `combustMixCoef_` 拉長至 `22 ms`、`motoringLpCoef_` 拉高至 `780 Hz`、`offBoost` 提升至 `1.05f`。
   - 入檔熄火且行進中（`speedMps_ > 0.35f` 且 `coupledRpm > idleRpm * 0.65f`）維持 `clutchLocked_ = true` 隨輪速自然減速；重新點火時以斜率上限（`5,500–6,500 RPM/s`）平順銜接，移除直接硬跳。
5. **依檔位縮短離合器間隔**：升檔 `clutchCutDuration_` 由固定 `56 ms` 改為 `1→2`: `48 ms`、`2→3`: `40 ms`、`3→4`: `34 ms`、**`4→5 / 5→6`: `25 ms`**（`shiftBlendTimer_` / `shiftTargetTimer_` 同步縮短至 `55 / 50 ms`）。
6. **高轉（>4,500–5,000 RPM）動態抑制遮蔽＋中低頻爆發瞬態**：
   - `masterEarTilt_` 改為隨轉速動態傾斜：`≤4,500 RPM` 為 `-3.8 dB`，`4,500→11,000 RPM` 線性加深至 **`-7.6 dB`**（`1,200 Hz`）。
   - 新增 `canisterPunch`（`195–485 Hz` 點火短瞬態，`punchTau = clamp(firingInterval * 0.24, 1.2–4.5 ms)`，含 `ampJitter` 循環間微起伏），穿透高轉諧波遮蔽。
7. **順手修正**：`prepare()` 與 `applyConfigIfChanged()` 中的 `localDefaultGear_` 由 `clampi(..., 1, kNumGears)` 改為 `clampi(..., 0, kNumGears)`。

### 0.2 第十四輪離線驗證（48 kHz，`g++ -std=c++17 -O2 -fno-exceptions -fno-rtti -Wall -Wextra`）
- `EngineSynth.cpp` / `ExhaustDsp.cpp`：**0 warnings、`NaN = 0`、全區間 `peak ≤ 0.652`**。
- `Neutral idle`: `rpm=1,253`, `RMS=0.149`, `pk=0.473`
- `Neutral 20% throttle (200 ms)`: `rpm=1,490`（`+237 RPM`，低開度細膩柔和）
- `Neutral WOT (250 ms)`: `rpm=11,548`, `RMS=0.229`, `pk=0.652`（空檔拉轉輕快）
- `Ign OFF in gear (500 ms)`: `14,120 → 12,772 RPM`, `RMS=0.096`, `pk=0.307`（維持輪速耦合與可聽帶轉聲）
- `Ign ON recovery (50 ms)`: `12,772 → 12,655 RPM`（`delta=-116`，無瞬移彈回）
- `5 → 6 shift gap (40 ms)`: `RMS=0.134`, `pk=0.515`（較 `WOT 5th RMS=0.201` 俐落銜接）
- **待辦實機驗證**：實際聽感（高轉 5,000–6,000+ RPM 爆發感、換檔融入度、熄火滑行、手機喇叭/有線耳機動態）及 Gradle 建置與圖示顯示，仍需接上 USB 實機驗證。

---

> 歷史紀錄（第十三輪）  
> 修正包內容：`app/src/main/cpp/{EngineSynth.h,EngineSynth.cpp,ExhaustDsp.h,ExhaustDsp.cpp}`、`app/src/main/java/com/example/engine_note_sim/model/EngineConfig.kt`、`app/src/main/java/com/example/engine_note_sim/ui/dashboard/TuningSheet.kt`、`app/src/main/res/drawable/ic_launcher_bg_solid.xml`、`app/src/main/res/mipmap-anydpi-v26/{ic_launcher.xml,ic_launcher_round.xml}`、`app/src/main/res/mipmap-xxxhdpi/ic_launcher_art.png`、`app/src/main/res/mipmap-{mdpi,hdpi,xhdpi,xxhdpi,xxxhdpi}/{ic_launcher.png,ic_launcher_round.png}`、`project_status.md`（保留原專案 23 參數 JNI 簽章，解壓覆蓋至專案根目錄後可直接重新建置）

## 0. 第十三輪修正：風噪收斂、空檔（N-1-2-3-4-5-6）、離合器間隙、入檔「啪」頓挫聲與 APP 圖示

### 0.1 修正重點
1. **風噪過大修正（`EngineSynth.h/.cpp`）**
   - 將第十二輪放大後產生明顯呼呼風噪的白噪聲 `canisterBoom` 替換為 **確定性點火脈衝鎖相桶身共振器**（`canisterPhase_` / `canisterEnv_` / `canisterFreqHz_`），僅保留微量低通顆粒（`canisterGritLp_ * 0.08f`）與 `warmExhaustShape(..., 0.30f)` 溫和飽和，根除隨機寬頻底噪。
   - `vacTurbulence`（負壓亂流）由 `0.38f` 下調至 `0.18f`（直混 `0.10f`）。
   - `masterEarTilt_` 由 `950 Hz / -8.5 dB` 放寬至 `1,200 Hz / -4.8 dB`（Q=`0.70`），避免低頻被相對拉太高而讓氣流殘噪浮出。
2. **空檔 `N-1-2-3-4-5-6` 與離合器接合間隙（`EngineConfig.kt`、`TuningSheet.kt`、`EngineSynth.h/.cpp`）**
   - `EngineConfig.MIN_GEAR` 由 `1` 調整為 `0`；`TuningSheet.kt` 的 `default_gear` 選單對 `0` 顯示 `"N"`，形成完整 `N-1-2-3-4-5-6` 序列。
   - 換檔時觸發 `clutchCutTimer_` / `clutchCutDuration_`（`40–56 ms` 扭矩中斷＋轉速回落間隙）與 `shiftDip = 0.42f`，模擬離合器切離與重新接合的動力空窗。
3. **齒輪犬齒入檔「啪」頓挫聲（`EngineSynth.h/.cpp`）**
   - 新增獨立 `clunk*` 脈衝與帶通噪聲合成層（`clunkEnvDecay_` 22 ms、`clunkNoiseDecay_` 4.5 ms、`clunkHpCoef_` 1,200 Hz、`clunkLpCoef_` 3,200 Hz）：
     - `N → 1` 最紮實明顯；
     - `1 ↔ 2 ↔ 3 ↔ 4 ↔ 5 ↔ 6` 隨檔位升高略為收斂；
     - `→ N` 為較輕的撥叉回位點擊聲。
   - 訊號於 `masterEarTilt_` **之後**、`masterDc_` **之前** 混入，完整保留金屬齒輪瞬態的脆度與敲擊感。
4. **整合 APP 圖示至 `res/`**
   - 以生成之儀表盤聲波主視覺轉出 `mdpi`～`xxxhdpi`（48/72/96/144/192 px）方形與圓形 `ic_launcher.png` / `ic_launcher_round.png`。
   - 新增 Adaptive Icon（`mipmap-anydpi-v26/ic_launcher.xml`、`ic_launcher_round.xml`），採獨立資源名 `@drawable/ic_launcher_bg_solid`（取樣邊角背景色 `#080A0F`）與 `@mipmap/ic_launcher_art`（`432×432`，內容縮放至 72% 安全區內避免圓形/圓角裁切發光轉速弧），避免覆寫預設範本資源造成合併衝突。

### 0.2 第十三輪離線驗證（48 kHz，`g++ -std=c++17 -O2 -fno-exceptions -fno-rtti -Wall -Wextra`）
- `EngineSynth.cpp` / `ExhaustDsp.cpp`：**0 warnings、`NaN = 0`**。
- 行為驗證（`test_r13.cpp`）：
  - `Neutral idle`: `gear=0 rpm=1302 pk=0.487`
  - `N -> 1 clunk`: `gear=1 rpm=1335 pk=0.657`（入檔瞬態明顯高於怠速）
  - `WOT 1st`: `rpm=14046 RMS=0.160 pk=0.579 NaN=0`
  - `1 -> 2 gap(60ms)`: `gear=2 rpm=13634 RMS=0.128 pk=0.421`（離合器切斷期間 RMS 由 `0.160` 明確降至 `0.128`）
  - `Coast 2nd`: `rpm=9714 RMS=0.084 pk=0.229`
- **待辦實機驗證**：聽感（風噪抑制程度、入檔「啪」脆度與手機喇叭/有線耳機動態）及 Android Gradle 建置／桌面圖示顯示，仍需於 USB 實機驗證。

---

## 0. 第十二輪修正：人耳心理聲學（A 加權）與手機喇叭厚度校準

### 0.1 修正重點
- **新增 `masterEarTilt_`（`EngineSynth.h/.cpp`）**：於 `preMaster` 統一通過 `950 Hz` / `−8.5 dB` 高頻擱架濾波器（Q=`0.70`），同時涵蓋原本繞過 `ExhaustDsp` 的 `cleanExcitation * dryMix` 與 `intakeSig`，消除中轉與高轉在人耳 `dB(A)` 上高頻反超低頻 `+4～+5.5 dB` 的現象。
- **將轟鳴與肉感集中於手機喇叭可聽的 `180–420 Hz` 帶**：`canisterBoom` 帶通調整為 `95–360 Hz`（混音 `0.56f`）、`bodyShelf_` 中心移至 `180–340 Hz`（`+1.5 dB`）；`crackLpCoef_` 收斂至 `1,550 Hz`。
- **抑制高轉 `1–4 kHz` 過亮與保護峰值裕度**：`ExhaustDsp` 收斂 `howlDb`（`0.3 + 1.0*rn`）、`tiltDb`（`-10.5 + 9.5*th - 3.5*rn`）與 `maxPipeHz`（`3,200 / 2,800 / 2,600 Hz`）；`masterMakeupGain_` 微調為 `1.55f`。

### 0.2 修改前後 A 加權（人耳）對照（48 kHz，`Wall -Wextra` 0 warnings，`NaN = 0`）

| 情境 | 第十一輪 `dB(A) Hi/Low` | **第十二輪 `dB(A) Hi/Low`** | **第十二輪 `dB(A) Hi/Body(180–420)`** | `Lin Hi/Low` | `peak` |
|---|---:|---:|---:|---:|---:|
| `c4` WOT `3,548 RPM` | `−4.8 dB` | **`−9.9 dB`** | **`−10.5 dB`** | `−21.8 dB` | `0.653` |
| `c4` WOT `7,524 RPM` | **`+5.5 dB`** | **`−0.3 dB`** | **`−4.4 dB`** | `−15.6 dB` | `0.582` |
| `c4` WOT `14,119 RPM` | **`+4.1 dB`** | **`−2.7 dB`** | **`−6.1 dB`** | `−14.7 dB` | `0.687` |
| `c4` 放油 `300–600 ms` | **`+4.0 dB`** | **`−2.4 dB`** | **`−5.5 dB`** | `−15.6 dB` | `0.336` |
| `c1` WOT `14,119 RPM` | — | **`−7.2 dB`** | **`−8.1 dB`** | `−18.4 dB` | `0.819` |
| `c1` 放油 `300–600 ms` | — | **`−10.4 dB`** | **`−11.0 dB`** | `−21.6 dB` | `0.563` |

---

## 0. 第十一輪修正：高轉速「低頻變小、高頻壓過去」係數比例稽核與修正

### 0.1 根因確認（第十輪係數比例失衡）
從 3,548 RPM 拉至 14,119 RPM 時，第十輪程式碼出現 **低頻腰斬 −6.2 dB ＋ 高頻暴增 +8.2 dB ＝ 比例惡化 +14.4 dB**：
- **低頻未隨轉速成長**：`boomGain` 鎖死在 `0.628`、`blockRumble` 鎖死在 `0.288`（且 `blockLpCoef_` 固定 215 Hz 在 467 Hz 會自行衰減 −7.6 dB）。
- **中高頻隨 `rn = rpm / 18000` 一路狂加**：`loopLpHz`（`2,070→2,818 Hz`）、`pipeLpHz`（`2,563→3,257 Hz`）、`howlDb`（平方成長 `+0.61→+2.74 dB`）、`intakeAmp`（`0.222→0.510`, +7.2 dB）、`rpmGain`（`0.78+0.38*rn`）。

### 0.2 第十一輪修正內容
- `EngineSynth.cpp`：`canisterBoom` 加入 `boomRpmScale = 0.85f + 1.15f * rpmNormClamped`（高轉補償 +5.3 dB）並提高混音權重（`0.36→0.52`）；`blockRumble` 加入 `1.0f + 0.55f * rpmNormClamped` 補償 LP 滾降；收斂 `intakeAmp`（`0.45+0.35*rn`, 混音 `0.58→0.52`）與 `rpmGain`（`0.85+0.15*rn`）。
- `ExhaustDsp.cpp`：`loopSrc` / `pipeSrc` 移除過度高轉開啟偏壓並將 `maxPipeHz` 收斂為 `4,800/4,200/3,800 Hz`；`howlDb` 由平方成長改為平緩線性 `0.6f + 1.8f * rn`；`bodyShelf_` 高轉低頻補償由 `+1.2*rn` 提升至 **`+4.5*rn`**。

### 0.3 修改前後實測對照（48 kHz，`c4` 預設參數，關閉回火）

| 情境 | 指標 | 第十輪（修改前） | 第十一輪（修改後） | 變化 |
|---|---|---:|---:|---|
| `c4` WOT `14,119 RPM` | `Low (20–250 Hz)` | `0.184` | **`0.356`** | **+5.7 dB**，高轉低頻不再消失 |
| `c4` WOT `14,119 RPM` | `High (1–8 kHz) vs Low` | `−2.4 dB` | **`−8.6 dB`** | **改善 6.2 dB**，高頻不再壓過低頻 |
| `c4` WOT `14,119 RPM` | `Mid (250–1k Hz) vs Low` | `−0.2 dB` | **`−2.4 dB`** | 頻譜維持飽滿自然傾斜 |
| `c4` 放油 `300–600 ms` | `RMS` / `High vs Low` | `0.078` / — | **`0.122`** / **`−9.8 dB`** | 與 WOT 相差 −7.2 dB，餘轟飽滿 |
| 編譯／安全 | `Wall -Wextra` / `NaN` / `peak` | 0 warn / 0 / `0.876` | **0 warn / 0 / `c4:0.840`, `c1:0.930`** | 無破音、無 NaN |

---

## 0. 第十輪實作結果：修改前後 FFT 實測對照（48 kHz，關閉回火）

- 編譯檢查：`g++ -std=c++17 -O2 -fno-exceptions -fno-rtti -Wall -Wextra -c EngineSynth.cpp ExhaustDsp.cpp` → **0 warnings、NaN = 0、全區間 peak ≤ 0.876**。

| 測試情境 | 指標 | 第九輪（修改前） | 第十輪（修改後） | 變化 |
|---|---|---:|---:|---|
| `c4` WOT `14,119 RPM` | `250–500 Hz`（點火基頻 `467 Hz`） | `1.3%` | **`10.6%`** | **8.1×**，消除高轉頻譜斷層 |
| `c4` WOT `14,119 RPM` | `peak` / `DC` | `0.599` / — | `0.654` / `0.0013` | 安全不破音、無直流偏移 |
| `c4` 放油 `300–600 ms` | `120–250 Hz`（單一正弦壟斷帶） | `79.1%` | **`42.7%`** | **−36.4%**，不再只剩純轉速聲 |
| `c4` 放油 `300–600 ms` | `20–120 Hz`（低頻餘轟） | `7.5%` | **`13.1%`** | **1.75×**，保留「轟⋯轟⋯」餘韻 |
| `c4` 放油 `300–600 ms` | `250–500 Hz` / `500–1k` / `1k–2.5k` | `0.6%` / `7.6%` / `2.1%` | **`6.8%` / `18.9%` / `11.2%`** | 爆炸脈動與負壓吸氣大幅回補 |
| `c4` 放油 `300–600 ms` | `RMS` / `peak` | `0.068` / `0.162` | **`0.078` / `0.293`** | 滑行動態更飽滿立體 |
| `c1` 放油 `300–600 ms` | `120–250 Hz` / `250–500 Hz` / `1k–2.5k` | `88.3%` / `5.7%` / `0.3%` | **`73.9%` / `15.8%` / `2.7%`** | 擺脫單純 `220 Hz` 正弦嗡鳴 |

> 實際套用參數：`canisterBoom`（`68–260 Hz` 帶通白噪聲 × `flowPulseEnv_` 調製，經 `8.0×` 補償增益與 `warmExhaustShape(..., 0.34f)` 偶次諧波飽和，DFCO 保留 `52%` 下限，直混 `preMaster * 0.36f`）、`dfcoDelayTimer_ = 0.18 s`、`fuelScale = 1 - 0.42*dfcoMix_`、`crackDfcoScale = 1 - 0.45*dfcoMix_`、`overrunIntakeLift = dfcoMix_ * 0.28 * rpmNorm`、`ExhaustDsp` 線性分數延遲＋對稱 `crossCoupling`＋寬厚 `howlPeak_`（`850–1,400 Hz`, Q=`1.05`）。

---

## 1. 診斷總結

透過 **48 kHz 離線 C++ 渲染 + Python Hann 窗 FFT 頻譜分析**（關閉回火以隔離引擎本體、排氣、進氣與 DFCO 行為），已確認三個問題同源，皆源自程式碼中的**頻率映射錯誤、過度衰減邏輯，以及排氣管模型缺乏「直通吸音棉＋大桶身低頻脈衝」特性**：

1. **問題 1（高轉越來越像合成音效、只剩純高頻音，缺乏爆炸低頻音）**：

   * `bodyHarm`（註解寫「低階暖諧波」）誤在 `pulseWindowDeg`（105°–138°）區間 `u` 上計算 `sin(2πu·1.5)` / `sin(2πu·2.0)`，實際頻率在 14,000 RPM 高達 **913–1,600 Hz**，反而變成中頻合成嗡鳴，而非低頻厚度。

   * **所有隨機爆發／氣流噪聲層皆被高通濾波器切掉低頻**（`crackHpCoef_ = 680 Hz`、`flowHpCoef_ = 620 Hz`、`intakeHpCoef_ = 750 Hz`），導致高轉速時唯一的低頻來源只剩 `crankSine` / `subSine` 純正弦波。

   * FFT 實測 `c4`（14,119 RPM, WOT）：`20–120 Hz` 由中轉 **56.6%** 暴跌至 **6.8%**，`250–500 Hz`（點火基頻 `467 Hz` 所在頻帶）甚至出現 **1.3%** 的嚴重頻譜斷層；能量集中在離散合成尖峰 `234 Hz`（純正弦）、`940 Hz`、`1,882 Hz`。

2. **問題 2（高轉全放油後只剩轉速聲，爆炸聲與吸氣聲完全消失）**：

   * `dfcoMix_`、`fuelScale`、`crackDfcoScale`、`loadScale`、`intakeThrottleCurve` **多重疊加連乘**，全放油進入 DFCO 後：

     * `crackSig`（爆燃脆感）：`0.15 × 0.50 × 0.38 = 0.0285`（**−30.9 dB**）

     * `flowSig`（排氣氣流聲）：`0.29 × 0.80 × 0.15 × 0.38 = 0.013`（**−37.5 dB**）

     * `intakeSig`（吸氣吼聲）：`0.08 + 0.92 × 0 = 0.08`（**−22.0 dB**）

     * `amCombustNoise`（燃燒湍流）：`0.35 × 0.15 = 0.0525`（**−25.6 dB**）

   * 同時 `ExhaustDsp::setParams()` 在 `overrun = 1.0` 時同步砍掉 `howlPeak_`（−92%）、`targetFeedback_`（−42%）、`loopLpHz` 與 `pipeLpHz`（強制壓低至 \~1.5 kHz），但 `motoringExcitation` 與 `blockRumble` 中的 **純轉速正弦波（`crankSine` / `subSine`）** 卻保留極高比例。

   * FFT 實測 `c4` 全放油（300–600 ms）：RMS 由 `0.199` 驟降至 `0.068`（**−9.3 dB**），**`120–250 Hz` 佔總能量 79.1%**，其中單一根 `220 Hz` 純轉速正弦波即主導整個聽感（單缸 `c1` 更達 **88.3%**）。

3. **問題 3（缺乏改裝吉村管那種「轟轟轟轟」的飽滿低吼）**：

   * 吉村管屬於 **直通多孔內管＋高溫玻纖消音棉＋大容量桶身**（Absorptive Straight-Through Muffler），聲學特性是 **「吸掉高頻刺耳毛刺、完整放行 80–250 Hz 每一發排氣衝擊波，並帶寬厚 120–320 Hz 共鳴肉感」**。

   * 目前程式剛好**完全相反**：沒有模擬消音棉對高頻尖刺的吸收（`howlPeak_` 推到 `1.7–1.95 kHz`），也沒有獨立的 **直通大桶身低頻脈衝轟鳴層** 與 **低頻支路虛擬低音飽和**，反而用 4 管高回饋梳狀濾波器產生細長金屬管染色並抵銷掉 `467 Hz` 關鍵厚度。

## 2. 相關文獻與聲學理論依據

| 文獻 / 來源 | 核心聲學結論與對本專案的啟示 | 
| ----- | ----- | 
| **Artificial Engine Sound Synthesis Method** (*Shock and Vibration*, 2018) | 實測引擎聲需明確分離 **< 1 kHz 機械音（與 1 階曲軸轉速諧波相關）** 與 **燃燒音（寬頻噪聲經 1/3 八度頻帶塑形後，由機械週期進行振幅調製 AM）**。實車燃燒噪聲在各轉速下具備連續寬頻包絡，不會隨轉速提高而只剩離散高頻諧波。 | 
| **Analysis-Driven Procedural Generation of an Engine Sound Dataset** (*arXiv:2603.07584v2*, 2026) | 高真實度程序化引擎合成使用 **粉紅噪聲（Pink Noise）AM 調製** 模擬真實引擎的 **循環間變異（Cycle-to-Cycle Variability）**，並指出 **減速引擎煞車（Engine-Braking / Overrun）時仍有顯著的 1.5 階等非點火階次與負壓特徵**，不可將噪聲與諧波簡單歸零。 | 
| **Physically Informed Car Engine Sound Synthesis** (Baldan et al., *SIVE*, 2015；延伸自 **Andy Farnell**, *Designing Sound*) | 物理建模應將 **進氣集氣箱（Intake Collector）與排氣管（Exhaust Collector）視為各自耦合的波導**，以非對稱的進／排氣門與點火脈衝共同激發，且保留 **汽缸相位微不對稱**；否則在高轉速會出現過於規則的合成波表音色。 | 
| **Vehicle Refinement: Controlling Noise and Vibration in Road Vehicles** | 實車滿載加速時，**點火基頻（Firing Order）能量必須在高轉速維持強勁（與整體音壓差 ≤ 3 dB）**，且過油／零負載（Overrun）與滿載（WOT）總音壓目標差距通常約 **10 dB**，但應是整體頻譜包絡與負載質感改變，而非將寬頻爆發與吸氣完全抹除。 | 
| **Straight-Through Absorptive Muffler Acoustics** (Burns Stainless / LEDAUT / Motorcycle Silencer Acoustics) | 直通式改裝管（如吉村管 R-11 / R-77 / Cyclone 結構）以 **多孔內管＋玻纖消音棉（Glasmat Packing）** 吸收高頻雜訊轉化為微熱，幾乎不做反射式反相抵銷，因此 **低頻脈衝（Deep Bass）與中低頻喉音（Refined Roar）保留度極高**，形成飽滿不刮耳的「轟轟轟轟」聲浪。 | 

## 3. 離線 C++ + Python FFT 實測數據

測試條件：取樣率 `48 kHz`、預設參數（`exhaustFreqHz=118`、`exhaustResonance=0.58`、`exhaustOpenness=0.72`、`highRpmHowl=0.72`、`intakeRoar=0.55`、`exhaustBass=0.60`、`combustCrispness=0.65`）、關閉回火、1 檔拉至紅線（`14,119 RPM`）後將油門歸 `0.0` 滑行 1 秒。

### 3.1 四缸 180°（`c4`）各頻段能量佔比

| 狀態 / RPM | RMS | Peak | 20–120 Hz | 120–250 Hz | 250–500 Hz | 500–1k Hz | 1k–2.5k Hz | 2.5k–8k Hz | 前 4 大頻率尖峰 | 
| ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | 
| WOT `3,548 RPM` | 0.232 | 0.590 | 40.3% | 45.7% | 7.7% | 5.2% | 0.7% | 0.3% | `220Hz(0.200)`, `60Hz(0.190)`, `420Hz(0.068)`, `640Hz(0.053)` | 
| WOT `7,524 RPM` | 0.246 | 0.571 | 56.6% | 13.9% | 15.3% | 10.0% | 3.7% | 0.3% | `117Hz(0.278)`, `467Hz(0.118)`, `950Hz(0.078)`, `67Hz(0.052)` | 
| **WOT `14,119 RPM`** | **0.199** | **0.599** | **6.8%** | **53.6%** | **1.3%** | **21.1%** | **10.6%** | **5.9%** | **`234Hz(0.154)`, `940Hz(0.096)`, `1882Hz(0.059)`, `118Hz(0.058)`** | 
| **放油 `300–600ms`** | **0.068** | **0.162** | **7.5%** | **79.1%** | **0.6%** | **7.6%** | **2.1%** | **3.1%** | **`220Hz(0.079)`, `110Hz(0.026)`, `880Hz(0.014)`, `1760Hz(0.005)`** | 
| 放油 `700–1000ms` | 0.067 | 0.154 | 7.3% | 76.4% | 0.7% | 10.8% | 4.0% | 0.8% | `207Hz(0.072)`, `103Hz(0.024)`, `820Hz(0.017)`, `1647Hz(0.005)` | 

### 3.2 單缸 720°（`c1`）各頻段能量佔比

| 狀態 / RPM | RMS | Peak | 20–120 Hz | 120–250 Hz | 250–500 Hz | 500–1k Hz | 1k–2.5k Hz | 2.5k–8k Hz | 前 4 大頻率尖峰 | 
| ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | ----- | 
| WOT `3,548 RPM` | 0.276 | 0.883 | 80.7% | 13.3% | 3.9% | 1.3% | 0.4% | 0.2% | `60Hz(0.304)`, `120Hz(0.131)`, `260Hz(0.063)`, `180Hz(0.046)` | 
| WOT `7,524 RPM` | 0.431 | 0.826 | 68.7% | 25.3% | 3.0% | 1.3% | 1.2% | 0.2% | `117Hz(0.551)`, `233Hz(0.183)`, `67Hz(0.084)`, `583Hz(0.037)` | 
| **WOT `14,119 RPM`** | **0.375** | **0.878** | **4.7%** | **81.3%** | **5.0%** | **4.8%** | **2.1%** | **1.8%** | **`234Hz(0.351)`, `118Hz(0.095)`, `470Hz(0.082)`, `706Hz(0.074)`** | 
| **放油 `300–600ms`** | **0.169** | **0.383** | **3.7%** | **88.3%** | **5.7%** | **1.3%** | **0.3%** | **0.7%** | **`220Hz(0.207)`, `110Hz(0.045)`, `440Hz(0.043)`, `660Hz(0.014)`** | 

> **關鍵異常**：`c4` 在 `14,119 RPM` 時的理論點火基頻為 `467 Hz`，但在實測頻譜中 `250–500 Hz` 僅佔 **1.3%**（甚至進不了前 4 大峰值！），而 `234 Hz`（純 `crankSine`）與 `940 Hz` / `1,882 Hz` 卻非常突出；放油後 `c4` 與 `c1` 的 `120–250 Hz` 分別暴增至 **79.1%** 與 **88.3%**，證實聲音幾乎完全被單一轉速正弦波佔據。

## 4. 問題 1 詳細 BUG 定位（高轉像合成音、缺低頻爆炸感）

### BUG 1A：`bodyHarm` 的頻率基準算錯（嚴重）

* **位置**：`EngineSynth.cpp` — `render()` 的 Per-Cylinder 迴圈

* **原程式碼**：

  ```
  const float bodyHarmAmt = (0.14f + 0.18f * smoothedExhaustBass_) * rpmNormClamped;
  const float bodyHarm = (std::sin(kTwoPi * u * 2.0f) * 0.65f +
                          std::sin(kTwoPi * u * 1.5f) * 0.35f) * envWin * bodyHarmAmt;
  
  ```

* **問題**：變數 `u` 只在 `pulseWindowDeg`（1 缸 `105°`、4 缸 `138°`）內由 `0 → 1`。在 `14,000 RPM` 時，`1 / pulseDuration` 為：

  * 4 缸（`138°`）：`(14000 / 60) × (360 / 138) ≈ 608.7 Hz`

  * 1 缸（`105°`）：`(14000 / 60) × (360 / 105) ≈ 800.0 Hz`

  * 因此 `u × 1.5` 與 `u × 2.0` 的實際頻率高達 **913–1,600 Hz**，根本不是「低階暖諧波」，反而在高轉速往人耳最敏感的中高頻注入純合成正弦波！

* **同源問題**：`shimmer` 在 `14,000 RPM`（4 缸）的頻率為 `1,826 Hz`，剛好低於 `shimmerFade` 的淡出門檻（`2,000 Hz`），因此持續輸出尖銳的合成泛音。

### BUG 1B：所有隨機爆發／氣流噪聲皆被高通濾波器（620–750 Hz）切掉低頻（嚴重）

* **位置**：`EngineSynth.cpp` — `prepare()`

* **原程式碼**：

  ```
  crackHpCoef_ = onePoleHpAlpha(680.0f, sr);   // 爆燃脆感：680 Hz 以下全砍
  flowHpCoef_ = onePoleHpAlpha(620.0f, sr);    // 排氣氣流：620 Hz 以下全砍
  intakeHpCoef_ = onePoleHpAlpha(750.0f, sr);  // 進氣噪聲：750 Hz 以下全砍
  
  ```

* **問題**：這三個噪聲層原本應提供燃燒爆炸的「寬頻衝擊與低頻空氣團感」，但它們全都被切在 **620–750 Hz 以上**。一旦 RPM 拉高、諧波基頻上移，**60–250 Hz 區間就完全沒有隨機寬頻爆發能量**，只剩死板的 `crankSine` / `subSine` 純音。

### BUG 1C：`thumpWave` 追蹤轉速並重複重置相位，高轉退化為高頻嗡鳴（中等）

* **位置**：`EngineSynth.cpp` — `render()`

* **原程式碼**：

  ```
  thumpFreqHz_ = (localCylinders_ == 1)
                         ? (72.0f + 58.0f * rpmNormClamped)
                         : (92.0f + 130.0f * rpmNormClamped);
  const float thumpTau = clampf(firingInterval * (localCylinders_ == 1 ? 0.20f : 0.26f),
                                0.0007f, 0.0082f);
  
  ```

* **問題**：4 缸在 `14,000 RPM` 時，`thumpFreqHz_` 升至 **193 Hz**（2 次/3 次諧波達 **386 Hz / 579 Hz**），`thumpTau` 被夾在 `0.70 ms`。每次點火都強迫重觸發但極短衰減，使 `thumpWave` 從「胸口低頻震撼」變成「高頻週期性合成脈衝」。

### BUG 1D：`ignitionAttackCoef_` 固定 0.55 ms（\~289 Hz 低通）削弱點火瞬態（中等）

* **位置**：`EngineSynth.cpp` — `prepare()`

* **問題**：`ignitionAttackCoef_ = 1 - exp(-1 / (0.00055 * sr))` 對雙極性點火脈衝 `ignitionFast_ - ignitionSlow_` 做了約 **289 Hz 的一階低通**。在 4 缸 `14,000 RPM`（`firingFreq = 467 Hz`）時，點火基頻已被該濾波器衰減約 **−5.6 dB**，卻在後續又被 `howlPeak_`（`1,739 Hz`）與 `bodyHarm`（`913–1,217 Hz`）拉起，直接造成 **467 Hz 凹陷（1.3%）而高頻凸起** 的合成感頻譜！

### BUG 1E：`ExhaustDsp` 四管梳狀濾波器無分數延遲且造成固定頻譜陷波（中等）

* **位置**：`ExhaustDsp.cpp` — `applyDelayLengths()` 與 `process()`

* **問題**：

  1. `delaySamples` 以整數截斷（無線性/全通插值），且 `crossCoupling` 在迴圈內逐步累加 `sum`（管 0 無耦合、管 3 耦合最多），形成非對稱梳狀染色。

  2. 4 管比率 `{1.0, 1.37, 1.79, 2.23}` 搭配高回饋在 `467 Hz` 附近產生強烈的相位抵銷陷波，進一步強化了高轉 `250–500 Hz` 斷層。

## 5. 問題 2 詳細 BUG 定位（高轉全放油只剩轉速聲、爆炸與吸氣消失）

### BUG 2A：`crackSig` 與 `flowSig` 遭到四重連乘過度衰減（致命）

* **位置**：`EngineSynth.cpp` — `render()`

* **原程式碼**：

  ```
  const float loadScale = 0.50f + 0.50f * effThrottle;      // 放油 → 0.50
  const float fuelScale = 1.0f - 0.62f * dfcoMix_;          // DFCO → 0.38
  const float crackDfcoScale = 1.0f - 0.85f * dfcoMix_;     // DFCO → 0.15
  const float flowAmp = (smoothedExhaustFlow_ * (0.14f + 0.34f * effThrottle) + ...)
                        * (flowFloor + (1.0f - flowFloor) * flowPulseEnv_)
                        * (0.28f + 0.72f * sparkGateSmooth_);
  
  ```

* **DFCO 穩態倍率試算（對比 WOT）**：

  * `crackSig`：`0.15 (crackDfcoScale) × 0.50 (loadScale) × 0.38 (fuelScale)` = **`0.0285`（−30.9 dB）**

  * `flowSig`：`(0.14/0.48) × 0.80 × 0.15 × 0.38` = **`0.013`（−37.5 dB）**

  * `amCombustNoise`：`0.35 × 0.15` = **`0.0525`（−25.6 dB）**

### BUG 2B：`intakeSig` 在油門歸零時直接砍掉 92%（致命）

* **位置**：`EngineSynth.cpp` — `render()`

* **原程式碼**：

  ```
  const float intakeThrottleCurve = effThrottle * 0.62f + effThrottle * effThrottle * 0.38f;
  const float intakeAmp =
          smoothedIntakeRoar_ * (0.08f + 0.92f * intakeThrottleCurve) *
          (0.30f + 0.70f * rpmNormClamped) * (0.28f + 0.72f * combustMix_);
  
  ```

* **問題**：當 `effThrottle = 0` 時，吸氣音量係數直接跌到 **`0.08f`（−22.0 dB）**。現實機車在高轉全關油門滑行時，活塞仍在高速上下運動抽氣，集氣箱與節氣門旁通／蝶閥邊緣仍有強烈的**高負壓抽氣與共鳴吼聲（Pumping / Vacuum Chug）**。

### BUG 2C：`motoringExcitation` + `blockRumble` + `mechOrderWave` 純音比例過高（嚴重）

* **位置**：`EngineSynth.cpp` — `render()`

* **問題**：當 `combustExcitation` 的爆發層被砍到只剩 1–3% 時，`motoringExcitation`（低通 `360 Hz` 後的週期脈衝 + `mechOrderWave` 正弦波）的 `offBoost` 反而拉高到 **`0.38 * dfcoMix_`**，`blockRumble` 也同時吃進 `motoringLpState_` 與 `crankSine`。這就是放油後 FFT 上 **`120–250 Hz` 單一 `220 Hz` 正弦波佔 79.1%（單缸 88.3%）** 的直接原因。

### BUG 2D：`ExhaustDsp::setParams()` 在 `overrun = 1.0` 時同步悶死排氣共鳴與高頻（中等）

* **位置**：`ExhaustDsp.cpp` — `setParams()`

* **問題**：

  * `targetFeedback_ *= (1 - 0.42 * ov)`（排氣管共鳴幾乎消失）

  * `howlPeak_ *= (1 - 0.92 * ov)`（中高頻金屬存在感全砍）

  * `pipeLpHz` 強制壓在 `1,100 + 550 * o`（約 `1,496 Hz`）

  * `inputBias *= (1 - 0.40 * ov)`（偶次諧波厚度大幅縮水）

### BUG 2E：`dfcoActive_` 零延遲即時切入，缺乏實車收油過渡期（輕至中等）

* **位置**：`EngineSynth.cpp` — `updatePhysics()`

* **問題**：一旦 `effThrottle < 0.04f`（手指放開 `ThrottleZone` 經過約 180–250 ms 指數回彈後），`dfcoActive_` **立刻為 `true`**，沒有實車 ECU 的燃油切斷延遲（通常 150–300 ms 內仍有殘油未燃／悶爆脈動）。

## 6. 改裝直通管（吉村管風）聲學策略：「轟轟轟轟」從哪裡來？

要讓手機喇叭與耳機都能聽到像網路影片改吉村管（R-11 / R-77 / Cyclone）那種 **飽滿、圓潤、有空氣推動感的「轟、轟、轟、轟」**，重點不是把 `crankSine` 純音轉大聲，而是重新設計 **四個互補的聲學層**：

| 吉村管物理特徵 | 聽感表現 | 對應 DSP 修改策略 | 
| ----- | ----- | ----- | 
| **直通低背壓＋大口徑出口** | 每一發點火脈衝「砰／轟」的空氣團推動感非常直接 | 新增 **`canisterBoom` 直通桶身低頻脈衝層**：以 `85–175 Hz` 帶寬低頻衝擊噪聲＋短衰減桶身共振包絡構成，獨立繞過細長梳狀陷波直混入 `preMaster` | 
| **高溫玻纖消音棉吸音（Glasmat Packing）** | 消除電子刮耳嘶聲與 2 kHz 以上尖銳毛刺，音色溫潤紮實 | 下修 `howlPeak_` 中心頻率至更寬厚的 `850–1,400 Hz`（Q 降到 `0.9–1.1`），並強化 `pipeLp_` 對 `2.5 kHz` 以上尖刺的平緩滾降 | 
| **手機喇叭心理聲學虛擬低音（Missing Fundamental）** | 手機小喇叭播不太出 60–80 Hz，但影片中仍聽得出渾厚「轟轟轟」 | 將 **`warmExhaustShape` 拆分出獨立低頻支路（< 320 Hz）**，施加較強的非對稱偶次諧波飽和（`bias = 0.30–0.36`）並以 `480 Hz LP` 收束，專門把厚度轉成手機最清晰可聽的 **120–320 Hz** | 
| **收油滑行仍有餘轟與吸氣負壓** | 放油不是「熄火靜音只剩哼聲」，而是「轟⋯轟⋯呼嚕嚕」的自然檔煞 | `canisterBoom` 與 `crackSig` 在 DFCO 期間保留 **45–55%**，搭配與汽缸相位同步脈動的 `vacTurbulence` 與 `overrunIntakeLift` | 

## 7. 整合版程式碼修改策略（可直接套用）

### 7.1 `EngineSynth.cpp` — 修正問題 1 + 新增吉村管風 `canisterBoom`

1. **移除誤映射高頻的 `bodyHarm`、收斂 `shimmer` 頻率保護**：

   ```
   // 移除原本在 pulseWindowDeg 上乘 1.5 / 2.0 產生 913–1,600 Hz 的 bodyHarm
   const float shimmerFade = clampf((1500.0f - shimmerHz) / 600.0f, 0.0f, 1.0f);
   const float howlAmt = smoothedHighRpmHowl_ * rpmNormClamped * cylHowlGain * shimmerFade * 0.60f;
   
   ```

2. **放寬噪聲高通下限＋縮短 `ignitionAttackCoef_`**：

   ```
   crackHpCoef_ = onePoleHpAlpha(140.0f, sr);   // 原 680 Hz → 140 Hz（保留低頻爆發）
   crackLpCoef_ = onePoleLpCoef(2100.0f, sr);   // 模擬玻纖消音棉柔化高頻毛刺
   flowHpCoef_ = onePoleHpAlpha(180.0f, sr);    // 原 620 Hz → 180 Hz
   flowLpCoef_ = onePoleLpCoef(1800.0f, sr);
   intakeHpCoef_ = onePoleHpAlpha(220.0f, sr);  // 原 750 Hz → 220 Hz
   // 原 0.55 ms (289 Hz) → 0.18 ms (~884 Hz)，救回 4 缸高轉 467 Hz 點火基頻
   ignitionAttackCoef_ = clampf(1.0f - std::exp(-1.0f / (0.00018f * sr)), 0.05f, 1.0f);
   
   ```

3. **鎖定 `thumpFreqHz_` 於真實排氣低頻共鳴區，並降低純正弦 `mechOrderWave`**：

   ```
   thumpFreqHz_ = (localCylinders_ == 1)
                          ? (68.0f + 26.0f * rpmNormClamped)   // 68–94 Hz
                          : (82.0f + 38.0f * rpmNormClamped);  // 82–120 Hz
   const float mechOrderAmt = (localCylinders_ == 1) ? 0.14f :
                              (localCylinders_ == 2) ? 0.11f : 0.08f; // 原 0.28 / 0.20 / 0.15
   
   ```

   搭配將 `cylJitter_` 範圍由 `0.90–1.10` 放寬至 **`0.80–1.20`**（模擬循環間燃燒不規則性，高轉仍有有機低頻抖動）。

4. **新增 `canisterBoom`（吉村管直通桶身低頻轟鳴層）**：

   在 `EngineSynth` 中對一路獨立白噪音執行 **`85–240 Hz` 帶通濾波**（兩階低通 + 一階高通即可，零額外配置），再用 `flowPulseEnv_` 與 `cylJitter_` 振幅調製，最後做 **低頻支路專屬非對稱飽和**（產生手機喇叭可聽的 120–320 Hz 虛擬低音）並直接混入 `preMaster`：

   ```
   // 概念片段（可沿用現有成員命名新增 canister* 狀態變數）
   // 每次點火受 flowPulseEnv_ 推動，高轉不退化為高頻正弦，DFCO 仍保留 50% 餘轟！
   const float boomRaw = nextNoise();
   canisterHpState_ = canisterHpCoef_ * (canisterHpState_ + boomRaw - canisterHpPrevIn_);
   canisterHpPrevIn_ = boomRaw;
   canisterLp1_ += canisterLpCoef_ * (canisterHpState_ - canisterLp1_);
   canisterLp2_ += canisterLpCoef_ * (canisterLp1_ - canisterLp2_);
   const float boomPulse = canisterLp2_ * (0.28f + 0.72f * flowPulseEnv_);
   const float boomDfcoFloor = 1.0f - 0.50f * dfcoMix_; // 收油仍保有 50%「轟⋯轟⋯」餘韻
   const float boomGain = (0.38f + 0.52f * smoothedExhaustBass_) *
                          (0.65f + 0.35f * effThrottle) * boomDfcoFloor;
   // 低頻非對稱偶次諧波飽和：把 80–160 Hz 厚度轉換為手機喇叭也聽得到的 120–320 Hz 肉感
   const float canisterBoom = warmExhaustShape(boomPulse * 1.45f, 0.32f) * boomGain;
   // 直接混入 preMaster（繞過細長金屬梳狀濾波器的 467 Hz 陷波）
   preMaster += canisterBoom * 0.62f;
   
   ```

### 7.2 `EngineSynth.cpp` — 修正問題 2（高轉全放油保留爆發脈動與負壓吸氣）

1. **解除四重連乘衰減**：

   ```
   const float fuelScale = 1.0f - 0.42f * dfcoMix_;       // 原 0.62 → 保留 58%
   const float crackDfcoScale = 1.0f - 0.45f * dfcoMix_;  // 原 0.85 → 保留 55%
   const float loadScale = 0.62f + 0.38f * effThrottle;   // 原 0.50 → 0.62
   
   ```

2. **保留高轉全關油門的負壓進氣吼聲**：

   ```
   const float intakeThrottleCurve = effThrottle * 0.62f + effThrottle * effThrottle * 0.38f;
   const float overrunIntakeLift = dfcoMix_ * (0.28f * rpmNormClamped);
   const float intakeAmp =
           smoothedIntakeRoar_ * (0.22f + 0.78f * intakeThrottleCurve + overrunIntakeLift) *
           (0.35f + 0.65f * rpmNormClamped) * (0.40f + 0.60f * combustMix_);
   
   ```

3. **降低 `motoringExcitation` 內的純音比例，改以脈動負壓補位**：

   * `motoring` 內的 `mechOrderWave` 係數：`0.46f → 0.18f`。

   * `vacTurbulence` 基礎係數：`0.24f → 0.38f`，並強化脈動：`vacMod = 0.45f + 0.55f * clampf(vacPulseSmooth_, 0.0f, 1.2f)`。

4. **加入 `150–250 ms` DFCO 切入延遲計時器**：避免剛鬆開油門就立刻斷油變乾扁。

### 7.3 `ExhaustDsp.cpp` — 吉村管「消音棉＋直通大桶身」調音

1. **將 `howlPeak_` 改為寬厚暖吼，而非尖銳金屬嘯叫**：

   * 中心頻率：`850.0f + 550.0f * rn`（原 `1000.0f + 950.0f * rn`）

   * Q 值：`1.05f`（原 `1.4f`）

   * `overrun` 衰減：`1.0f - 0.65f * ov`（原 `0.92f`）

2. **放寬 `overrun` 對共鳴與亮度的壓制**：

   * `targetFeedback_`：`1.0f - 0.22f * ov`（原 `0.42f`）

   * `overrunPipeLpHz`：`1650.0f + 850.0f * o`（原 `1100.0f + 550.0f * o`）

   * `inputBias`：`0.28f * (1.0f - 0.20f * ov)`（原 `0.24f * (1.0f - 0.40f * ov)`）

3. **降低多缸高轉的細長金屬管梳狀染色**：

   * `applyDelayLengths()` 加上線性分數延遲插值，並將 `crossCoupling` 改用上一拍平均輸出避免管 0/3 不對稱。

   * 適度提高 `chestPeak_` 增益與 `cylDryBoost`，確保 4 缸高轉 `467 Hz` 點火基頻能量不被抵銷。

## 8. 建議驗證步驟與 USB 實機待驗證清單

### 8.1 離線驗證目標（套用修改後以 48 kHz + Python FFT 檢查）

* \[ \] `c4` WOT `14,000 RPM`：`20–120 Hz` 能量佔比由 `6.8%` 回升至 **15–25%**，`250–500 Hz`（點火基頻 `467 Hz`）不可再低於 **8–10%**。

* \[ \] `c4` / `c1` 全放油 `300–600 ms`：單一 `120–250 Hz` 正弦頻帶佔比由 **79.1% / 88.3%** 下降至 **≤ 55%**，且 `250–2,500 Hz` 仍保留明確寬頻脈動與負壓吸氣能量。

* \[ \] `120–320 Hz`（手機喇叭可聽「吉村管轟轟轟」核心肉感頻帶）在怠速、中轉拉轉與高轉放油三種情境皆具備清楚脈衝包絡，不因高轉變成平直尖音。

* \[ \] 全轉速範圍 `NaN = 0`、`peak ≤ 0.88`、無直流偏移。

### 8.2 USB 實機待驗證清單（需以 USB 實機＋有線耳機與手機內建喇叭各測一輪）

* \[ \] 手機內建喇叭播放時，能明確感受到像改裝吉村管一樣飽滿、一發一發的「轟轟轟轟」低吼，而非乾扁電子哨音。

* \[ \] 4/5/6 缸高轉速拉滿時，不再有明顯電子合成嗡鳴，且保留紮實的爆發低頻厚度。

* \[ \] 高轉速瞬間全放掉油門滑行時，能清楚聽見進氣負壓抽氣與排氣餘轟脈動，不再只剩單調的轉速哼聲。

* \[ \] 確認新增 `canisterBoom` 與低頻飽和後，手機內建喇叭不會因低頻過量而產生破音或觸發硬體壓縮器。

## 9. 歷次修正摘要（保留紀錄）

* **第九輪（2026-12-25）**：`dfcoMix_` 平滑係數改為 90 ms / 140 ms、`fuelScale` 改為保留 38% 下限；新增雙源進氣模型（`intakeHelmholtz_`、`intakeFormant_`）；`ExhaustDsp::setParams` 新增 `rpm` 參數追蹤 `chestPeak_`；加入 `bodyHarm`（註：本輪已確認 `bodyHarm` 在 `u` 上計算造成 913–1,600 Hz 頻率映射 BUG）。

* **第八輪**：壓低放油大風噪（`vacTurbulence` 改小並導回波導）、加入頻率保護消除 5/6 缸高轉 2.5–3+ kHz 尖銳哨音。

* **第七輪**：修正 `crankAngle_` 單位 Bug、改採 Per-Cylinder Voice 迴圈強化點火角差異、保留單缸顆粒感與熄火滑行泵氣聲。