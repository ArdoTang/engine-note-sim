# AGENTS.md — engine-note-sim

本文件為 `engine-note-sim` 專案的開發規範與架構指示檔，供 AI 開發代理在修改程式碼、新增功能或調整建置設定時遵守。檔案樹將另行提供，此處不重複列出。

## 1. 專案目標

開發一套 Android 即時引擎音浪模擬器，支援動態調整汽缸數、衝程（二衝／四衝）、點火間隔角、排氣管共鳴特性、轉速（RPM）、油門負載、紅線斷油與收油回火等參數，並搭配低延遲音訊輸出與 60–120 FPS 動態轉速錶介面。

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
- **原生音訊層**：C++17 + CMake `3.22.1+` + Google Oboe（目標函式庫名稱：`engine_synth`）
- **Gradle 快取設定**：已啟用 `parallel`、`tooling.parallel`、`configuration-cache` 與 `caching`；新增 Gradle 腳本或 task 時需維持相容 Configuration Cache。

## 3. 架構分層與資料流規範

專案採用 **單向資料流 + 高低頻分離** 架構：

- **UI 層（Jetpack Compose）**：
  - 採 Single-Activity（`MainActivity.kt`），保留 `enableEdgeToEdge()` 與 `EnginenotesimTheme`。
  - 主畫面為駕艙儀表板（轉速錶、檔位、換檔提示燈、多點觸控油門區與升／降檔按鈕）；進階引擎結構與排氣微調建議放在 `ModalBottomSheet` 或側邊面板，避免切換設定時中斷操控與試聽。
  - 油門等需要連續拖曳與多點觸控（如補油退檔 Blip）的控制項，優先使用 `pointerInput` 低階手勢，而非一般 `Slider`。
- **狀態與生命週期層（ViewModel / Controller）**：
  - **低頻狀態**（缸數、衝程、點火角、排氣管類型、預設檔、點火開關）存於 `StateFlow<EngineConfig>`，變更時由 ViewModel 透過 JNI 同步至 C++。
  - **高頻動態遙測**（RPM、檔位、負載、斷油旗標、波形陣列）**禁止**每秒 60–120 次 `copy()` 整個 `UiState`，以免引發整頁 Recomposition。應由繪圖層透過 `withFrameNanos` 主動呼叫 JNI 寫入預先配置的 `FloatArray`。
  - 進入背景（`ON_STOP`）時應自動降音量並暫停 Oboe stream；處理 `AudioFocus` 搶占與 `ACTION_AUDIO_BECOMING_NOISY`（耳機斷線靜音）。
- **JNI 橋接層（`NativeAudioBridge` / `jni_bridge.cpp`）**：
  - 僅允許 Kotlin 主動寫入參數與主動拉取遙測快照，**禁止**由 C++ 音訊執行緒反向呼叫 Kotlin Callback。
  - 跨邊界只傳遞基本型別（`Int`、`Float`、`Boolean`）與預先配置的 `FloatArray`，避免每幀配置物件。
  - 若在 `app/build.gradle.kts` 擴充 R8 壓縮範圍，請在 `app/src/main/keepRules/rules.keep` 保留 `NativeAudioBridge` 的 `external` 方法名稱與簽章。
- **C++ 即時音訊與 DSP 層（`engine_synth`）**：
  - 使用 Oboe 查詢裝置原生 `sampleRate` 與 `framesPerBurst`，**不得寫死** 44.1 kHz 或 48 kHz。
  - 音浪核心採用「連續曲軸相位（四衝程 0°–720°、二衝程 0°–360°）+ 點火角度陣列觸發缸壓脈衝 + 濾波／共振延遲線 + Soft Clipping 限幅」。

## 4. 關鍵效能與避坑規則（硬性要求）

1. **`onAudioReady` 零阻塞原則**：在 C++ 音訊回呼執行緒內，**嚴禁**使用 `new`/`malloc`、容器擴容（如 `std::vector::push_back`）、`std::mutex`、檔案 I/O 或 `__android_log_print`。所有緩衝區、延遲線與濾波器狀態必須在啟動音訊流前預先配置完畢。
2. **參數平滑內插（Smoothing）**：UI 寫入的 RPM、油門與增益必須存放在 `std::atomic`（或無鎖佇列），並在 DSP sample loop 中執行一階低通平滑插值，避免產生喀噠雜音（Zipper Noise）。
3. **Compose `Canvas` 繪圖最佳化**：
   - 轉速錶靜態層（刻度線、紅線弧、文字測量 `rememberTextMeasurer()`）必須放在 `drawWithCache` 中快取。
   - 動態層（指針、掃描光弧、Shift Lights、迷你示波器）透過 lambda（例如 `rpmProvider: () -> Float`）讀取，確保轉速變化僅觸發 **Draw Phase** 重繪而不觸發 Composition。
   - 觸發紅線斷油或換檔時，搭配輕量 `HapticFeedback` 提升手感。
4. **音訊驗證原則**：模擬器的音訊管線延遲與緩衝行為不具代表性，音質、爆音與延遲相關修改必須在註解或測試清單中標記「需以 USB 實機（優先有線耳機或喇叭）驗證」。

## 5. 程式碼風格與命名慣例

- **Kotlin**：遵循 `kotlin.code.style=official`，Compose 元件維持單一職責並提供 `@Preview`。
- **C++**：使用 C++17，標頭檔使用 `#pragma once`，避免例外處理（exceptions）進入音訊路徑；核心類別建議拆分為 `OboePlayer`、`EngineSynth`、`ExhaustDsp` 與 `jni_bridge.cpp`。
- **依賴管理**：新函式庫一律先宣告於 `gradle/libs.versions.toml`，再於 `app/build.gradle.kts` 以 `libs.*` 引用。
- **Git 規範**：不提交 `.cxx/`、`*.so`、`*.o`、`local.properties` 與 keystore 檔案（已列於 `.gitignore`）。
