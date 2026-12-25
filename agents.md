# AGENTS.md — engine-note-sim

本文件為 `engine-note-sim` 專案的開發規範與架構指示檔，供 AI 開發代理在修改程式碼、新增功能或調整建置設定時遵守。檔案樹與進度紀錄由外部管理，此處不重複列出。

## 1. 專案目標

開發一套 Android 即時機車引擎音浪模擬器，支援動態調整汽缸數、衝程（二衝／四衝）、點火間隔角、頭段與排氣管共振特性、高轉嚎叫、進氣吼聲、排氣低頻厚度、轉速（RPM）、油門負載、機械超轉、紅線斷油與收油／超轉回火等參數，並搭配低延遲音訊輸出與 60–120 FPS 動態轉速錶介面。

## 2. 技術棧與現有建置環境

以目前專案設定為準，修改 Gradle 或依賴前請先檢查 `gradle/libs.versions.toml` 與 `app/build.gradle.kts`：

- **Application ID / Namespace**：`com.example.engine_note_sim`
- **Compose Theme**：`EnginenotesimTheme`（`ui/theme/`）
- **Android SDK**：`minSdk = 35`、`compileSdk = 37`、`targetSdk = 37`（若無使用者明確指示，請勿擅自降版或更改 SDK 版本）
- **工具鏈版本**：
  - AGP：`9.5.3`（採用新版 `optimization { enable = true; packageScope = ... }` 與 `app/src/main/keepRules/rules.keep`）
  - Gradle：`9.6.0`（Gradle Daemon JVM Toolchain：`25`；`compileOptions` 為 `JavaVersion.VERSION_11`）
  - Kotlin：`2.2.10`（搭配 `org.jetbrains.kotlin.plugin.compose`）
  - Compose BOM：`2026.02.01`（Material 3 + UI + Tooling Preview）
- **原生音訊層**：C++17 + CMake `3.22.1+` + Google Oboe `1.11.2`（目標函式庫名稱：`engine_synth`，關閉 exceptions 與 RTTI：`-fno-exceptions -fno-rtti`）
- **Gradle 快取設定**：已啟用 `parallel`、`tooling.parallel`、`configuration-cache` 與 `caching`；新增 Gradle 腳本或 task 時需維持相容 Configuration Cache。

## 3. 架構分層與資料流規範

專案採用 **單向資料流 + 高低頻分離** 架構：

- **UI 層（Jetpack Compose）**：
  - 採 Single-Activity（`MainActivity.kt`），保留 `enableEdgeToEdge()` 與 `EnginenotesimTheme`。
  - 主畫面為駕艙儀表板（`Tachometer`、`RpmReadout`、檔位、換檔提示燈、多點觸控 `ThrottleZone` 與升／降檔按鈕）；進階物理與聲學參數統一放在 `TuningSheet.kt`（`ModalBottomSheet`），避免切換設定時中斷操控與試聽。
  - **UI 穩定性規範**：
    - `RpmReadout.kt` 的狀態標籤 `Row` 必須保留固定高度（`22.dp`），避免 `斷油`／`回火` 標籤出現或消失時導致轉速錶上下彈跳。
    - `Tachometer.kt` 顯示上限須高於紅線（`redline * 1.18f`，上限 `24000f`），以正確呈現退檔機械超轉區間。
    - `ThrottleZone.kt` 優先使用 `pointerInput` 低階手勢，放開油門後透過 `withFrameNanos` 執行平滑指數衰減（`THROTTLE_RELEASE_TAU_SEC = 0.048f`），不可直接歸零。
    - `TuningSheet.kt` 的參數命名應直接對應實車物理零件位置（如頭段管徑、消音室、空濾盒／集氣箱等）。
- **狀態與生命週期層（ViewModel / Controller）**：
  - **低頻狀態**（缸數、衝程、點火角、排氣管與進氣參數、預設檔、點火開關、回火設定）存於 `StateFlow<EngineConfig>`，變更時由 `EngineViewModel` 透過 JNI 同步至 C++（目前 `ACTIVE_GAIN = 1.0f`）。
  - **高頻動態遙測**（RPM、檔位、負載、斷油旗標、回火旗標、波形陣列）**禁止**每秒 60–120 次 `copy()` 整個 `UiState`，應由繪圖層透過 `withFrameNanos` 主動呼叫 JNI 寫入預先配置的 `FloatArray`。
  - 進入背景（`ON_STOP`）時應自動降音量並暫停 Oboe stream；處理 `AudioFocus` 搶占與 `ACTION_AUDIO_BECOMING_NOISY`（耳機斷線靜音）。
- **JNI 橋接層（`NativeAudioBridge` / `jni_bridge.cpp`）**：
  - 僅允許 Kotlin 主動寫入參數與主動拉取遙測快照，**禁止**由 C++ 音訊執行緒反向呼叫 Kotlin Callback。
  - 跨邊界只傳遞基本型別（`Int`、`Float`、`Boolean`）與預先配置的 `FloatArray`，避免每幀配置物件。
  - **簽章同步契約**：`nativeSetConfig` 目前為 **23 個參數**（含 `highRpmHowl`、`intakeRoar`、`exhaustBass`）；任何增減都必須同步更新 `EngineConfig.kt`、`NativeAudioBridge.kt`、`EngineViewModel.kt`、`jni_bridge.cpp` 與 `EngineSynth.h/.cpp`。
  - 若在 `app/build.gradle.kts` 擴充 R8 壓縮範圍，請在 `app/src/main/keepRules/rules.keep` 保留 `NativeAudioBridge` 的 `external` 方法名稱與簽章。
- **C++ 即時音訊與 DSP 層（`engine_synth`）**：
  - 使用 Oboe 查詢裝置原生 `sampleRate` 與 `framesPerBurst`，**不得寫死** 44.1 kHz 或 48 kHz。
  - **合成引擎（`EngineSynth`）**：
    - 連續曲軸相位（四衝程 0°–720°、二衝程 0°–360°）+ 點火角度陣列觸發缸壓脈衝。
    - 結合 **256 點預計算非對稱燃燒壓力波表**（`combustionTable_`，於 `prepare()` 去直流並正規化）、**多缸壓力微差**（`cylAsym_[8]`）、**12 階 Nyquist 保護點火波形**（`0.42 * sampleRate` 前漸弱）與 **4 階低頻爆發脈衝**。
    - 疊加 **低階暖諧波（1.5x/2x）**、頻率保護的 `shimmer`（>1.3 kHz 淡出、2.0 kHz 歸零，防止 5/6 缸高轉尖銳哨音）、**AM 振幅調製燃燒湍流噪聲** 與獨立 **引擎本體結構震動旁路**（繞開尖銳排氣共振）。
    - **物理式進氣聲學模型（雙源激發）**：與各缸燃燒相差 360° 的確定性進氣門負壓脈衝（`perCylIntake`）搭配極少量節氣門紊流邊緣，激發 **Helmholtz 集氣箱共振（`intakeHelmholtz_`, ~95–260 Hz）** 與 **歧管共振峰（`intakeFormant_`, ~360–880 Hz）**，獨立混入 `preMaster` 避免純白噪音嘶聲。
    - **減速斷油（DFCO）／滑行連續性**：切入／釋放採平滑指數過渡（90 ms / 140 ms），保留 **38%** 基礎脈動下限（`fuelScale = 1 - 0.62 * dfcoMix_`）與節制後的低中頻真空泵氣（`vacTurbulence`），並壓低尖銳爆燃邊緣，避免全放油瞬間像熄火靜音直到 ~1,500 RPM 才恢復或產生大風噪。
  - **排氣共振器（`ExhaustDsp`）**：
    - **4 管非整數比互耦波導**（`{1.0f, 1.37f, 1.79f, 2.23f}`），由 720° 四行程排氣門開啟包絡（`valveOpen`）動態調製回饋反射係數與釋放增益，並含排氣溫度動態聲速補償。
    - 搭配帶限非對稱軟失真 `warmExhaustShape`（產生偶次諧波與心理聲學虛擬低音厚度）與 **6 段 2 階 RBJ Biquad 濾波器組**（`headerEq_`、`bodyShelf_`、動態追蹤點火基頻的 `chestPeak_`、`howlPeak_`、`tiltShelf_`、`pipeLp_`，Direct Form II Transposed 並附 NaN 保護）。
    - 前後端皆須通過 DC blocker 與 `fastTanh` 軟限幅，避免直流偏移與硬削波破音。
- **物理與變速箱模型（`EngineSynth`）**：
  - 齒輪比：`kGearRatios[6] = {3.40f, 2.38f, 1.74f, 1.32f, 1.02f, 0.80f}`、`kFinalDrive = 7.8f`、`kWheelRadius = 0.315f`、`kVehicleMass = 280.0f`、`kDrivetrainEff = 0.9f`。
  - **升降檔對稱與平滑曲線**：統一使用 `stepFactor = newRatio / oldRatio` 計算目標轉速，透過 `shiftTargetRpm_` 與 `shiftTargetTimer_` 執行平滑離合接合爬升／降轉，**禁止單幀瞬移 RPM**。
  - **檔位拉轉慣量差距**：離合打滑區與鎖定區均須體現明顯檔位負荷差異（1 檔輕快、6 檔沉重緩慢）。
  - **怠速無補油升檔**：保留離合咬合掉轉與依檔位負荷區分的 ECU 怠速回補速度。
  - **機械超轉與回火遙測**：
    - 退檔超過紅線時允許機械超轉，音訊層**禁止靜音**（維持高轉活塞泵氣吼聲）。
    - 超轉初期透過冷卻計時（`overRevPopCooldown_`）依序打出 1–3 發殘油回火，並在滑行高轉區允許零星回火；低頻下潛停於手機喇叭可聽頻段（約 `88 Hz`），並以 `~26%` Ducking 讓回火清晰跳出。
    - UI 回火旗標須透過獨立鎖存（`backfireUiHoldSamples_`，約 `145 ms`）與短促音效包絡脫鉤，確保畫面穩定顯示 `回火` 標籤。

## 4. 關鍵效能與避坑規則（硬性要求）

1. **`onAudioReady` / `render()` / `process()` 零阻塞原則**：在 C++ 音訊回呼執行緒內，**嚴禁**使用 `new`/`malloc`、容器擴容（如 `std::vector::push_back`）、`std::mutex`、檔案 I/O 或 `__android_log_print`。所有波表、緩衝區、延遲線與濾波器狀態必須在啟動音訊流（`prepare()`）前預先配置完畢。
2. **參數平滑內插（Smoothing）**：UI 寫入的 RPM、油門、增益與 DSP 參數必須存放在 `std::atomic`（或無鎖佇列），並在 DSP sample loop 中執行一階低通平滑插值，避免產生喀噠雜音（Zipper Noise）。
3. **Compose `Canvas` 繪圖最佳化**：
   - 轉速錶靜態層（刻度線、紅線弧、文字測量 `rememberTextMeasurer()`）必須放在 `drawWithCache` 中快取。
   - 動態層（指針、掃描光弧、Shift Lights、迷你示波器）透過 lambda（例如 `rpmProvider: () -> Float`）讀取，確保轉速變化僅觸發 **Draw Phase** 重繪而不觸發 Composition。
   - 觸發紅線斷油或換檔時，搭配輕量 `HapticFeedback` 提升手感。
4. **雙層驗證原則**：
   - 修改 C++ DSP 或物理邏輯後，應先以 `g++ -std=c++17 -O2 -fno-exceptions -fno-rtti -Wall -Wextra` 執行離線 48 kHz 驗證（檢查升降檔平滑度與對稱性、檔位拉轉速度、超轉發聲與回火 UI 鎖存、`DC`、`RMS`、`peak`、`maxSampleDiff` 與無 NaN）。
   - 模擬器的音訊管線延遲與緩衝行為不具代表性，音質、厚度、爆音與延遲相關修改必須在註解或測試清單中標記「需以 USB 實機（優先有線耳機或內建喇叭）驗證」。

## 5. 程式碼風格與命名慣例

- **Kotlin**：遵循 `kotlin.code.style=official`，Compose 元件維持單一職責並提供 `@Preview`。目前預設介面維持通用物理與聲學參數，後續可依需求新增特殊車款預設配置。
- **C++**：使用 C++17，標頭檔使用 `#pragma once`，避免例外處理（exceptions）與 RTTI 進入音訊路徑；核心檔案拆分為 `OboePlayer`、`EngineSynth`、`ExhaustDsp` 與 `jni_bridge.cpp`。
- **依賴管理**：新函式庫一律先宣告於 `gradle/libs.versions.toml`，再於 `app/build.gradle.kts` 以 `libs.*` 引用。
- **Git 規範**：不提交 `.cxx/`、`*.so`、`*.o`、`local.properties` 與 keystore 檔案（已列於 `.gitignore`）。

