# engine-note-sim 專案狀態與 Release 就緒紀錄

> 更新日期：2026-12-25（Release 候選版 — 整合至第十五輪修正）  
> 適用程式庫：`com.example.engine_note_sim`（`minSdk = 35`、`compileSdk = 37`、`targetSdk = 37`、AGP `9.5.3`、Gradle `9.6.0`、Kotlin `2.2.10`、Oboe `1.11.2`、C++17）  
> JNI 契約：`NativeAudioBridge.nativeSetConfig` 維持 **23 個參數**。

---

## 1. 目前功能與架構完成度

| 模組 | 狀態 | 關鍵實作摘要 |
|---|---|---|
| **四行程曲軸與點火時序** | 已完成 | 修正 `EngineSynth.cpp` 角速度為 `(rpm/60) * (kCycleDeg * 0.5) * dt`（`360°/圈`），與 `firingFreq`、`crankFreq` 及 `EngineConfig.kt` 點火角度表（`c1`–`c6`，含 `c4_cross` `270-180-90-180`）完全對齊。 |
| **直通改裝管（吉村管風）聲學** | 已完成 | 以確定性點火脈衝鎖相 `canisterBoom`（零風噪底）＋ `195–485 Hz` 爆發瞬態 `canisterPunch`＋ `ExhaustDsp` 四管分數延遲互耦波導與 `bodyShelf_` / `chestPeak_` 模擬直通大桶身低吼。 |
| **人耳心理聲學動態校準** | 已完成 | `masterEarTilt_` 於 `1,200 Hz` 依轉速動態傾斜（`≤4,500 RPM`: `-3.8 dB` → `11,000 RPM`: `-7.6 dB`），抑制高轉 `1.5–3.8 kHz` 同時遮蔽與尖銳度（Zwicker Sharpness）。 |
| **怠速連貫性與餘韻** | 已完成 | 放寬僅影響低轉怠速的衰減上限：`thumpTau`（`18 ms`）、`canisterTau`（`24 ms`）、`flowTau`（`26 ms`）、`slowTau`（`14 ms`），保留單缸／雙缸怠速飽滿尾韻而不影響高轉顆粒。 |
| **變速箱 `N-1-2-3-4-5-6` 與離合器間隙** | 已完成 | `MIN_GEAR = 0`（`TuningSheet` 與 `GearIndicator` 對 `0` 顯示 `"N"`）；升檔離合器切離 `clutchCutDuration_` 依檔位遞減（`1→2: 48 ms`、`2→3: 40 ms`、`3→4: 34 ms`、`4→5/5→6: 25 ms`），搭配 `~10 ms` 平滑 `shiftDipGain_` 斜坡。 |
| **融入引擎的換檔頓挫聲** | 已完成 | `clunkSig` 混入 `masterEarTilt_` 之前的 `preMaster`，帶通 `420–1,400 Hz`，低頻體 `36 ms`／噪聲 `12 ms`，增益 `0.22f`；`N→1` 最明顯、`→N` 為輕撥叉點擊。 |
| **空檔拉轉與油門曲線** | 已完成 | 空檔慣量下調至四缸 `0.022f`／單雙缸 `0.032f`；油門經冪次曲線 `std::pow(rawT, 1.6f)`（退檔自動補油 `autoBlipEnv` 不壓縮），低開度柔和可控。 |
| **熄火滑行與重啟保護** | 已完成 | `combustMixCoef_` `22 ms`、`motoringLpCoef_` `780 Hz`、`offBoost` `1.05f`；入檔行進中熄火維持 `clutchLocked_ = true` 隨輪速減速，重新點火以斜率上限（`5,500–6,500 RPM/s`）銜接，無轉速瞬移彈回。 |
| **DFCO 滑行連續性與回火** | 已完成 | `dfcoDelayTimer_ = 0.18 s`、`fuelScale = 1 - 0.42*dfcoMix_`、`overrunIntakeLift` 保留負壓吸氣與餘轟；超轉與滑行回火含 `145 ms` 獨立 UI 鎖存標籤。 |
| **UI 儀表板與 APP 圖示** | 已完成 | Compose `Canvas` 繪圖快取、固定高度狀態列、多點觸控平滑回彈 `ThrottleZone`；已納入 `mdpi`–`xxxhdpi` 方形／圓形 Launcher Icon 與 `mipmap-anydpi-v26` Adaptive Icon（`@drawable/ic_launcher_bg_solid` + `@mipmap/ic_launcher_art`）。 |

---

## 2. 離線 C++ 驗證紀錄（48 kHz，`g++ -std=c++17 -O2 -fno-exceptions -fno-rtti -Wall -Wextra`）

- 編譯結果：`EngineSynth.cpp` / `ExhaustDsp.cpp` **0 warnings**，全情境 **`NaN = 0`**。

| 輪次 | 測試項目 | 實測結果 |
|---|---|---|
| **第十五輪** | `c1 idle (N)` | `rpm=1,302`, `RMS=0.096`, `pk=0.576` |
| **第十五輪** | `c2_180 idle (N)` | `rpm=1,302`, `RMS=0.112`, `pk=0.500` |
| **第十五輪** | `c4_180 idle (N)` | `rpm=1,302`, `RMS=0.116`, `pk=0.395` |
| **第十五輪** | `c4_180 WOT (1st)` | `rpm=14,122`, `RMS=0.267`, `pk=0.676` |
| **第十四輪** | `Neutral 20% (200 ms)` | `rpm=1,253 → 1,490`（`+237 RPM`，低開度柔和） |
| **第十四輪** | `Neutral WOT (250 ms)` | `rpm=11,548`, `RMS=0.229`, `pk=0.652` |
| **第十四輪** | `Ign OFF in gear (500 ms)` | `14,120 → 12,772 RPM`, `RMS=0.096`, `pk=0.307` |
| **第十四輪** | `Ign ON recovery (50 ms)` | `12,772 → 12,655 RPM`（`delta=-116`，無瞬移） |
| **第十四輪** | `5 → 6 shift gap (40 ms)` | `RMS=0.134`, `pk=0.515`（較 `WOT 5th RMS=0.201` 俐落） |

---

## 3. Release 前手動微調速查表（`EngineSynth.cpp` / `EngineViewModel.kt`）

| 需求 | 調整位置與參數 | 目前預設 | 建議範圍 |
|---|---|---|---|
| **加大總音量** | `EngineSynth.cpp` → `masterMakeupGain_` | `1.55f` | `1.7f–2.2f`（避免 `> 2.5f` 壓縮扁平） |
| **降低總音量** | `EngineViewModel.kt` → `ACTIVE_GAIN` | `1.0f` | `0.0f–1.0f` |
| **單／雙缸怠速更連貫** | `canisterTau` / `flowTau` / `thumpTau` 上限 | `24 / 26 / 18 ms` | `32–40 / 35–45 / 22–28 ms` |
| **直四怠速更飽滿** | `canisterTau` / `flowTau` 比例 | `0.52f / 0.42f` | `0.62–0.70f / 0.52–0.60f` |
| **油門低開度靈敏度** | `std::pow(rawT, p)` | `1.6f` | `1.3f`（較靈敏）～ `1.9f`（較柔順） |
| **高轉 `5,000+` 明暗平衡** | `targetTiltDb`（`4,500→11,000 RPM`） | `-3.8 → -7.6 dB` | 高轉端 `-6.0 ～ -9.0 dB` |

---

## 4. Release 前 USB 實機驗收清單

> 離線 FFT 與編譯僅驗證數學、頻譜與記憶體安全；以下項目**必須以 USB 實機（內建喇叭與有線耳機各一輪）確認**後再正式發布：

- [ ] **Android Gradle Release Build & R8**：確認 `assembleRelease` 通過，且 `rules.keep` 完整保留 `NativeAudioBridge` 全部 `external` 方法簽章。
- [ ] **桌面圖示顯示**：確認 `ic_launcher` / `ic_launcher_round` 與 Adaptive Icon（圓形／圓角矩形遮罩）未裁切發光轉速弧。
- [ ] **四行程節奏與怠速餘韻**：確認 `c1` / `c2_180` / `c2_270` / `c4_180` / `c4_cross` 怠速自然、單發脈衝不顯斷續空洞。
- [ ] **高轉（`5,000–14,000 RPM`）層次**：確認爆發感未被高頻完全遮蔽，且無尖銳哨音或破音／系統壓縮器抽動。
- [ ] **變速箱與點火狀態**：確認 `N-1-2-3-4-5-6` 切換、入檔頓挫聲融入度、五六檔離合器間隙俐落、行進中熄火仍有帶轉聲且重啟無轉速瞬移。
- [ ] **背景與音訊焦點**：確認切換背景（`ON_STOP`）、來電搶占 `AudioFocus` 及耳機拔除（`ACTION_AUDIO_BECOMING_NOISY`）能正確靜音與恢復。
- [ ] **總音量與長時間穩定度**：確認 `masterMakeupGain_` 在最大媒體音量下不削波、低延遲無明顯 xrun 爆音。

---

## 5. 演進紀錄摘要

- **第十五輪**：修正曲軸角速度 `kCycleDeg → kCycleDeg * 0.5`（解決四行程誤變二行程 2 倍速 BUG）；放寬怠速 `thumpTau` / `canisterTau` / `flowTau` / `slowTau` 上限。
- **第十四輪**：`clunkSig` 融入 `preMaster`、`shiftDipGain_` 平滑化；空檔慣量下調；油門改 `pow(t, 1.6)`；修復熄火靜音與重啟轉速瞬移；五六檔離合器間隔縮短至 `25 ms`；動態 `masterEarTilt_` 與 `canisterPunch`；`localDefaultGear_` 下限修正為 `0`。
- **第十三輪**：`canisterBoom` 改為確定性鎖相共振器以消除風噪、收斂 `vacTurbulence`；開放空檔 `MIN_GEAR = 0` 與離合器間隙；新增齒輪犬齒入檔「啪」聲；整合多解析度與 Adaptive APP 圖示。
- **第十二輪**：導入人耳心理聲學（ISO 226 / A-weighting）`masterEarTilt_` 校準，將轟鳴集中於手機喇叭可聽的 `180–420 Hz`。
- **第十一輪**：修正高轉速低頻衰減與高頻暴增比例失衡（改善 `+14.4 dB` 傾斜）。
- **第十輪**：移除高頻誤映射 `bodyHarm`，放寬噪聲高通下限，加入 DFCO `180 ms` 延遲與吉村管直通吸音調音；`ExhaustDsp` 升級分數延遲與對稱管間耦合。
- **第七～九輪**：Per-Cylinder Voice 迴圈、雙源進氣共振器（Helmholtz + Formant）、平滑 DFCO 過渡與高轉哨音防護。