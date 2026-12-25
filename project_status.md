# engine-note-sim 專案狀態與修正紀錄

> 更新日期：2026-12-25（第七輪修正）  
> 修正包內容：`ExhaustDsp.h/.cpp`、`EngineSynth.h/.cpp`、`project_status.md`（保留原專案 23 參數 JNI 簽章，Kotlin 層無需修改，覆蓋後可直接重新建置）

## 1. 第七輪修正清單（聲學優化）

| # | 問題 | 修正內容 | 修改檔案 |
|---|---|---|---|
| 1 | 多缸數雜音過多 | ① 修正 `crankAngle_ / (kTwoPi * 2.0)` 單位 Bug → `crankAngle_ / 720.0`（消除每循環 57.3 次異常氣門調製）；② `crackTau` 改隨 `firingInterval` 動態縮短，防止多缸高轉白噪聲飽和；③ 大幅壓低 `crackSig`、`flowSig`（多缸底噪 `0.16→0.04`）、`amCombustNoise`；④ `ExhaustDsp` 降低高轉梳狀回饋（上限 `0.76f`）與 `crossCoupling`（`0.06→0.03`） | `EngineSynth.cpp`、`ExhaustDsp.cpp` |
| 2 | 同缸數不同點火角幾乎無異 | 廢除無視點火角的等間隔 `firingPhase_`，改為 **Per-Cylinder Voice 迴圈**，依各缸 `localAngles_[i]` 相對相位計算燃燒波表、排氣門開啟包絡與微差；低中缸數點火重觸發 `thumpPhase_` | `EngineSynth.h/.cpp` |
| 3 | 單缸高轉像多缸 | ① 單缸窄脈衝窗（`105°`）與 `envWin` 平滑包絡維持高波峰因數並消除切邊爆音；② 單缸保留獨立 0.5/1 階曲軸往復震動（與諧波床脫鉤）及微幅轉速波動（`rippleAmt`） | `EngineSynth.cpp` |
| 4 | 有轉速熄火直接靜音 | 拆分 `combustMix_`（熄火 ~8 ms 歸零，停止爆燃／回火）與 `motoringMix_`（`rpm_ > 60` 持續運作，產生壓縮／排氣門泵氣聲與缸體震動） | `EngineSynth.h/.cpp` |
| 5 | 進排氣參數變化不明顯 | ① 新增高音傾斜濾波 `tiltShelf_`（`toneThickness`），與 `pipeLp_`（`exhaustOpenness`）徹底分工；② 加入排氣溫度動態聲速補償（`+18%` 隨轉速與油門上移波導頻率）；③ `combustionCrispness` 改控制燃燒波表上升斜率 `crispPow`；④ `exhaustBass` 上移至手機可聽 `130–240 Hz` + `380–540 Hz` | `ExhaustDsp.h/.cpp`、`EngineSynth.cpp` |

## 2. 離線 C++ 驗證結果（48 kHz、`-std=c++17 -O2 -fno-exceptions -fno-rtti -Wall -Wextra`）

- 編譯：`0` warnings（`EngineSynth.cpp` / `ExhaustDsp.cpp`）、`NaN = 0`
- `1cyl idle`（1,600 RPM）：`RMS=0.1172`、`peak=0.5274`、`crest=4.50`、`DC=-0.00224`、`maxDiff=0.0794`
- `1cyl 0.65 thr`（9,169 RPM）：`RMS=0.2714`、`peak=0.7259`、`crest=2.67`、`DC=-0.00195`、`maxDiff=0.2668`
- `2cyl 180 / 270 / 360 idle`（1,300 RPM）：`RMS=0.1200–0.1236`、`crest=3.55–3.67`、`maxDiff≤0.0586`
- `3cyl 120 / T-plane idle`（1,300 RPM）：`RMS=0.1175–0.1186`、`crest=3.00–3.03`、`maxDiff≤0.0499`
- `4cyl 180 idle` vs `Crossplane`（1,350 RPM）：`crest=2.88` vs **`3.27`**（明顯不等間隔脈動差異）、`maxDiff≤0.0442`
- `4cyl 180 WOT`（13,530 RPM）：`RMS=0.1551`、`peak=0.5464`、`DC=-0.00044`、`maxDiff=0.3090`
- **熄火滑行泵氣測試**（8,670 RPM 切熄火）：0–250 ms `rpm=7,920 RMS=0.1344` → 250–500 ms `rpm=7,170 RMS=0.1418`（無靜音斷層）
- **點火角包絡差異（20 ms RMS 均方根差）**：`2cyl 180 vs 270 = 0.0183`、`2cyl 270 vs 360 = 0.0228`、`3cyl 120 vs T-plane = 0.0091`、`4cyl 180 vs Crossplane = 0.0210`

## 3. 後續可選的 Kotlin/UI 進階項目（需同步修改 JNI 23→24+ 參數）

- 合併 `TuningSheet.kt` 中的 `exhaustOpenness` 與 `toneThickness`（若覺得兩者滑桿過多）
- 將 `exhaustFreqHz` 標籤改為「頭段長度（cm）」並由 $f = c/(4L)$ 換算
- 新增「集合管拓撲」選項（獨立雙出 / 4-2-1 / 4-1）

## 4. USB 實機待驗證清單

- [ ] 多缸（3/4/6 缸）高轉無明顯白噪聲沙沙聲或金屬刺耳震盪。
- [ ] 雙缸 180°/270°/360°、T-plane 三缸 vs 等間距三缸、十字曲軸 vs 180° 直四聽感節奏差異明顯。
- [ ] 單缸高轉保留明確顆粒脈衝感，不再糊成多缸嗡嗡聲。
- [ ] 高轉速下切換「熄火」仍可聽到隨轉速遞減的壓縮／排氣門泵氣聲，且無爆燃與回火。
- [ ] 調整頭段管徑／排氣低頻／明暗／開放度／爆燃脆感在實機耳機與喇叭皆有明確體感。
