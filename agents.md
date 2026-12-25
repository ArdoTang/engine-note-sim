# AGENTS.md — engine-note-sim

本文件為 `engine-note-sim` 專案的開發規範與架構指示檔，供 AI 開發代理在修改程式碼、新增功能或調整建置設定時遵守。檔案樹與進度紀錄統一維護於 `project_status.md`。

## 1. 專案目標

開發一套 Android 即時機車四行程引擎音浪模擬器，支援動態調整汽缸數（1–6 缸）、點火間隔角、頭段與排氣管共振特性、直通桶身低頻轟鳴、高轉嘶吼、進氣吼聲、轉速（RPM）、冪次油門負載、變速箱（`N-1-2-3-4-5-6`）、機械超轉、紅線斷油與收油／超轉回火，並搭配低延遲 Oboe 音訊輸出與 60–120 FPS 動態轉速錶介面。

## 2. 技術棧與建置環境

修改 Gradle 或依賴前請先檢查 `gradle/libs.versions.toml` 與 `app/build.gradle.kts`：

- **Application ID / Namespace**：`com.example.engine_note_sim`
- **Compose Theme**：`EnginenotesimTheme`（`ui/theme/`）
- **Android SDK**：`minSdk = 35`、`compileSdk = 37`、`targetSdk = 37`（若無使用者明確指示，請勿擅自降版或更改 SDK 版本）
- **工具鏈版本**：
  - AGP：`9.5.3`（採用新版 `optimization { enable = true; packageScope = ... }` 與 `app/src/main/keepRules/rules.keep`）
  - Gradle：`9.6.0`（Gradle Daemon JVM Toolchain：`25`；`compileOptions` 為 `JavaVersion.VERSION_11`）
  - Kotlin：`2.2.10`（搭配 `org.jetbrains.kotlin.plugin.compose`）
  - Compose BOM：`2026.02.01`（Material 3 + UI + Tooling Preview）
- **原生音訊層**：C++17 + CMake `3.22.1+`（專案設定 `4.4.5`）+ Google Oboe `1.11.2`（目標函式庫名稱：`engine_synth`，關閉 exceptions 與 RTTI：`-fno-exceptions -fno-rtti`）
- **Gradle 快取設定**：已啟用 `parallel`、`tooling.parallel`、`configuration-cache` 與 `caching`；新增腳本或 task 須維持相容 Configuration Cache。

## 3. 架構分層與資料流規範

專案採用 **單向資料流 + 高低頻分離** 架構：

- **UI 層（Jetpack Compose）**：
  - 採 Single-Activity（`MainActivity.kt`），保留 `enableEdgeToEdge()`、`FLAG_KEEP_SCREEN_ON` 與 `EnginenotesimTheme`。
  - 主畫面為駕艙儀表板（`Tachometer`、`RpmReadout`、檔位 `GearIndicator`（`0` 顯示 `"N"`）、換檔提示燈、多點觸控 `ThrottleZone` 與升／降檔按鈕）；進階參數統一放在 `TuningSheet.kt`（`ModalBottomSheet`）。
  - **UI 穩定性規範**：
    - `RpmReadout.kt` 的狀態標籤 `Row` 必須保留固定高度（`22.dp`），避免 `斷油`／`回火` 標籤出現或消失時導致轉速錶上下彈跳。
    - `Tachometer.kt` 顯示上限須高於紅線（`redline * 1.18f`，上限 `24000f`），以呈現退檔機械超轉區間。
    - `ThrottleZone.kt` 使用 `pointerInput` 低階手勢，放開油門後透過 `withFrameNanos` 執行平滑指數衰減（`THROTTLE_RELEASE_TAU_SEC = 0.048f`），不可直接歸零。
    - `TuningSheet.kt` 參數命名應對應實車物理零件位置；`default_gear` 須支援 `0..6`（`0` 顯示 `"N"`）。
  - **Launcher Icon 資源規範**：Adaptive Icon（`mipmap-anydpi-v26/ic_launcher.xml`、`ic_launcher_round.xml`）須使用獨立資源名 `@drawable/ic_launcher_bg_solid` 與 `@mipmap/ic_launcher_art`（前景縮放至安全區內避免圓形／圓角遮罩裁切發光弧線），避免覆寫預設範本資源造成合併衝突；同步維護 `mipmap-{mdpi,hdpi,xhdpi,xxhdpi,xxxhdpi}` 的 `ic_launcher.png` 與 `ic_launcher_round.png`。

- **狀態與生命週期層（`EngineViewModel.kt`）**：
  - **低頻狀態**存於 `StateFlow<EngineConfig>`，變更時透過 JNI 同步至 C++（目前 `ACTIVE_GAIN = 1.0f`，代表上限音量，只能調小）。
  - **高頻動態遙測**（RPM、負載、檔位、斷油旗標、回火旗標、波形陣列）**禁止**每秒 60–120 次 `copy()` 整個 `UiState`，須由繪圖層透過 `withFrameNanos` 主動呼叫 JNI 寫入預先配置的 `FloatArray`。
  - 進入背景（`ON_STOP`）自動降音量並暫停 Oboe stream；處理 `AudioFocus` 搶占與 `ACTION_AUDIO_BECOMING_NOISY`。

- **JNI 橋接層（`NativeAudioBridge` / `jni_bridge.cpp`）**：
  - 僅允許 Kotlin 主動寫入參數與拉取遙測快照，**禁止**由 C++ 音訊執行緒反向呼叫 Kotlin Callback。
  - 跨邊界只傳遞基本型別與預先配置的 `FloatArray`，避免每幀配置物件。
  - **簽章同步契約**：`nativeSetConfig` 目前固定為 **23 個參數**；任何增減都必須同步更新 `EngineConfig.kt`、`NativeAudioBridge.kt`、`EngineViewModel.kt`、`jni_bridge.cpp` 與 `EngineSynth.h/.cpp`。
  - 若擴充 R8 壓縮範圍，必須在 `app/src/main/keepRules/rules.keep` 保留 `NativeAudioBridge` 的 `native <methods>` 名稱與簽章。

- **C++ 即時音訊與 DSP 層（`engine_synth`）**：
  - 使用 Oboe 查詢裝置原生 `sampleRate` 與 `framesPerBurst`（目前為 3× burst buffer），**不得寫死** 44.1 kHz 或 48 kHz。
  - **四行程曲軸角速度硬性規則（禁止回退成 2 倍速 BUG）**：
    - `kCycleDeg = 720.0f` 為四行程完整循環（2 圈）；曲軸角速度**必須**為 `(rpm_ / 60.0) * (kCycleDeg * 0.5) * dt`（即每轉 1 圈 `360°`），**嚴禁**直接乘以 `kCycleDeg`（`720°`），否則會變成二行程點火頻率並與 `firingFreq` / `crankFreq` 脫節。
  - **合成引擎（`EngineSynth`）**：
    - 採 **Per-Cylinder Voice 迴圈**（0°–720°）＋ 256 點非對稱燃燒壓力波表（`combustionTable_`）＋ 多缸微差（`cylAsym_`）＋ 循環間微隨機（`cylJitter_`）。
    - **禁止**在 `pulseWindowDeg` 歸一化區間 `u` 上計算所謂「低階諧波」，避免高轉速時頻率誤映射到 `900–1,600 Hz` 產生合成嗡鳴；`shimmer` 須保留頻率保護漸弱（`1,500 Hz` 以上淡出）。
    - **直通桶身低頻轟鳴層**：使用 **確定性點火脈衝鎖相共振器**（`canisterBoom`），禁止改回寬頻白噪聲帶通（會造成明顯呼呼風噪），僅允許微量 AM 閘控顆粒（`canisterGritLp_ * 0.08f`）；搭配 `195–485 Hz` 短瞬態 **`canisterPunch`** 穿透高轉遮蔽。
    - **怠速脈衝餘韻規則**：`thumpTau` / `canisterTau` / `flowTau` / `slowTau` 採 `clampf(firingInterval * ratio, min, max)`——調整單／雙缸怠速連貫性請改上限（`18 / 24 / 26 / 14 ms`），直四怠速改比例，高轉顆粒改下限；**禁止**將上限壓回過短（如 `< 10 ms`）導致單缸怠速斷續空洞。
    - **物理式進氣聲學模型**：與燃燒相差 `360°` 的進氣門負壓脈衝激發 `intakeHelmholtz_`（`95–260 Hz`）與 `intakeFormant_`（`360–880 Hz`），並節制 `vacTurbulence`（避免放油風噪過大）。
    - **人耳心理聲學動態傾斜（`masterEarTilt_`）**：於 `preMaster` 統一通過 `1,200 Hz` 高頻擱架濾波器，隨轉速在 `4,500 → 11,000 RPM` 由 `-3.8 dB` 動態加深至 `-7.6 dB`（僅在參數變化 `> 0.15 dB` 時重算係數），抑制 `1.5–3.8 kHz` 同時遮蔽與尖銳度。
    - **DFCO 滑行連續性**：切入延遲 `0.18 s`、平滑 `90 ms / 140 ms`，保留 `fuelScale`、`crackDfcoScale`、`canisterBoom` 與 `overrunIntakeLift` 下限，避免放油瞬間只剩純轉速正弦哼聲。
    - **總音量控制**：`masterMakeupGain_`（目前 `1.55f`）位於 `fastTanh` 軟限幅前，調整時須留意動態壓縮與實機削波（避免 `> 2.5f`）。
  - **排氣共振器（`ExhaustDsp`）**：
    - 4 管非整數比互耦波導（`{1.0f, 1.37f, 1.79f, 2.23f}`），必須使用**線性分數延遲插值**與**對稱 `crossCoupling`（上一拍總和）**，搭配 `valveOpen` 邊界調製與溫度聲速補償。
    - 6 段 2 階 RBJ Biquad（`headerEq_`、`bodyShelf_`、`chestPeak_`、`howlPeak_`、`tiltShelf_`、`pipeLp_`，Direct Form II Transposed + NaN 保護），維持直通吸音棉特性（寬厚 `howlPeak_` `850–1,400 Hz`、`maxPipeHz` 依缸數限制於 `2,600–3,200 Hz`）。

- **油門、物理與變速箱模型（`EngineSynth`）**：
  - 檔位範圍：**`0..6`（`N-1-2-3-4-5-6`）**；`prepare()` 與 `applyConfigIfChanged()` 的 `localDefaultGear_` 須允許 `0`。
  - **油門曲線**：經冪次函數 `std::pow(rawT, 1.6f)` 映射（低開度柔和可控）；退檔自動補油 `autoBlipEnv` **不經**冪次壓縮。
  - **空檔慣量**：須明顯小於入檔滑差慣量（目前四缸 `0.022f`、單／雙缸 `0.032f`），維持輕快補油手感。
  - 齒輪比：`kGearRatios[6] = {3.40f, 2.38f, 1.74f, 1.32f, 1.02f, 0.80f}`、`kFinalDrive = 7.8f`、`kWheelRadius = 0.315f`、`kVehicleMass = 280.0f`、`kDrivetrainEff = 0.9f`。
  - **離合器間隙與檔位遞減**：升檔 `clutchCutDuration_` 須依檔位遞減（`1→2: 48 ms`、`2→3: 40 ms`、`3→4: 34 ms`、`4→5/5→6: 25 ms`），同步縮短高檔位 `shiftBlendTimer_` / `shiftTargetTimer_`；音量凹陷 `shiftDipGain_` 須採平滑斜坡（`~10 ms`），**禁止**硬切 step function。
  - **換檔頓挫聲（`clunkSig`）**：`N→1` 最明顯、`→N` 為輕撥叉點擊；必須混入 `masterEarTilt_` **之前**的 `preMaster`（帶通 `420–1,400 Hz`），禁止繞過母線 EQ 造成分離感。
  - **熄火滑行與重新點火保護**：
    - `motoringExcitation` 須維持手機喇叭可聽頻寬（`motoringLpCoef_` 約 `780 Hz`），`combustMixCoef_` 過渡時間約 `22 ms`，確保行進中熄火仍有帶轉泵氣聲。
    - 入檔行進中（`speedMps_ > 0.35f` 且 `coupledRpm > idleRpm * 0.65f`）熄火時，必須維持 `clutchLocked_ = true` 跟隨輪速減速，**禁止**脫離 `coupledRpm` 自由墜落；任何重接合或重新點火均須套用斜率上限（`5,500–6,500 RPM/s`），**嚴禁單幀瞬移 RPM**。
  - **機械超轉與回火遙測**：超轉禁止靜音，保留 `overRevPopCooldown_` 殘油回火與獨立 UI 鎖存（`backfireUiHoldSamples_` ≈ `145 ms`）。

## 4. 關鍵效能與避坑規則（硬性要求）

1. **`onAudioReady` / `render()` / `process()` 零阻塞原則**：嚴禁 `new`/`malloc`、容器擴容、`std::mutex`、檔案 I/O 或 `__android_log_print`。所有緩衝區、波表與濾波器狀態必須在 `prepare()` 預先配置。
2. **參數平滑內插**：跨執行緒參數一律透過 `std::atomic`（或無鎖讀取），並在 sample loop 內執行一階低通平滑插值，避免 Zipper Noise；母線 biquad 係數重算應置於 control tick 並加變化閾值守衛。
3. **Compose `Canvas` 繪圖最佳化**：靜態層置於 `drawWithCache`，動態層僅透過 lambda 讀取遙測，確保僅觸發 Draw Phase。
4. **雙層驗證原則**：
   - 任何 C++ DSP 或物理改動，須先以 `g++ -std=c++17 -O2 -fno-exceptions -fno-rtti -Wall -Wextra` 編譯並執行離線 48 kHz 驗證（**0 warnings**、`NaN = 0`、安全 `peak`、確認關鍵情境 RMS/RPM 行為）。
   - 音質、低頻厚度、風噪、換檔融入度、總音量與延遲相關修改，必須明確標記「需以 USB 實機（內建喇叭與有線耳機）驗證」。

## 5. 程式碼風格與版本規範

- **Kotlin**：遵循 `kotlin.code.style=official`，Compose 元件維持單一職責並提供 `@Preview`。
- **C++**：C++17、標頭檔 `#pragma once`、無 exceptions / RTTI；模組拆分為 `OboePlayer`、`EngineSynth`、`ExhaustDsp`、`jni_bridge.cpp`。
- **依賴管理**：新函式庫先宣告於 `gradle/libs.versions.toml`，再以 `libs.*` 引用。
- **Git 規範**：不提交 `.cxx/`、`*.so`、`*.o`、`local.properties` 與 keystore 檔案。
