# engine-note-sim 專案進度說明

> 更新日期：2026-12-25  
> 狀態：Phase 1–4 完成（可建置），Phase 5 實機驗證待進行

## 1. 專案目標

Android 即時引擎音浪模擬器：以低延遲音訊（Oboe）模擬多缸、二／四衝程引擎聲浪與排氣共鳴，
搭配 Compose 動態轉速錶儀表（目標 60–120 FPS）。

## 2. 技術棧

- AGP 9.5.3 / Gradle 9.6.0（Daemon JVM Toolchain 25）/ Kotlin 2.2.10
- Compose BOM 2026.02.01、Material 3、lifecycle 2.11.1、activity-compose 1.13.1
- compileSdk / targetSdk 37、minSdk 35
- NDK 30.0.16248370、CMake 4.4.5、Oboe 1.11.2（Maven prefab）
- C++17（`-fno-exceptions -fno-rtti`、`c++_shared`）

## 3. 進度總覽

| 階段 | 內容 | 狀態 |
|---|---|---|
| Phase 1 | Gradle／CMake／Oboe prefab／JNI 骨架 | ✅ 完成 |
| Phase 2 | C++17 即時 DSP、OboePlayer、JNI 橋接 | ✅ 完成（編譯通過） |
| Phase 3 | EngineConfig、TelemetryBuffer、EngineViewModel、生命週期與音訊焦點 | ✅ 完成 |
| Phase 4 | Compose 儀表板 UI | ✅ 完成 |
| Phase 5 | USB 實機驗證（音質／延遲／行為） | ⏳ 待進行 |

## 4. 已完成內容

### 4.1 建置與原生層
- `gradle/libs.versions.toml`：新增 Oboe，更新 lifecycle、activity-compose。
- `app/build.gradle.kts`：`ndkVersion`、`externalNativeBuild`（CMake）、`abiFilters`（arm64-v8a / x86_64）、`prefab = true`、Oboe 依賴。
- `app/src/main/keepRules/rules.keep`：保留 `NativeAudioBridge` 的 JNI 方法。
- `app/src/main/cpp/`：
  - `CMakeLists.txt`：建置 `engine_synth` 並連結 `oboe::oboe`、`log`。
  - `EngineSynth.h/.cpp`：連續曲軸相位（四衝 720°、二衝 360°）、點火角事件、RPM／檔位物理模擬、斷油遲滯、收油回火、參數原子化與一階平滑、遙測波形環形緩衝。
  - `ExhaustDsp.h/.cpp`：預配置雙回饋 comb 延遲線與四種排氣管 preset（原廠／運動／直通／渦輪）。
  - `OboePlayer.h/.cpp`：查詢裝置原生 sampleRate 與 framesPerBurst、LowLatency、Float 立體聲輸出；`onAudioReady` 零配置、零鎖、零日誌。
  - `jni_bridge.cpp`：8 個 JNI 函式（create/destroy/start/stop/setConfig/setControls/readTelemetry/isRunning）。

### 4.2 Kotlin 狀態與橋接層
- `audio/NativeAudioBridge.kt`：JNI 宣告、排氣管常數、遙測索引常數。
- `audio/TelemetryBuffer.kt`：預配置 `FloatArray(520)` 遙測緩衝與 Compose 狀態（rpm/load/gear/revLimit/backfire/waveform）。
- `model/EngineConfig.kt`：引擎設定（汽缸數 1–12、二／四衝程、點火角 −60..60°、排氣管類型、預設檔位 1–6、點火開關、紅線 4000–12000 rpm）。
- `EngineViewModel.kt`：
  - 低頻設定以 `StateFlow<EngineConfig>` 同步至 JNI。
  - `ON_START` 請求 AudioFocus 並啟動 stream；`ON_STOP` 先降增益再停 stream。
  - 處理 AudioFocus 搶占（LOSS／TRANSIENT／CAN_DUCK／GAIN）。
  - 註冊 `ACTION_AUDIO_BECOMING_NOISY` 接收器（耳機斷線靜音）。
  - `onCleared` 還原 focus、解除接收器、銷毀原生引擎。

### 4.3 UI 層（`ui/dashboard/`）
- `MainActivity.kt`：`viewModels()`、lifecycle observer、`enableEdgeToEdge()`、`EnginenotesimTheme`、保持螢幕開啟。
- `DashboardScreen.kt`：`DashboardRoute` 以 `withFrameNanos` 每幀拉取遙測；換檔與斷油觸發 HapticFeedback（斷油節流 500 ms）。
- `Tachometer.kt`：`drawWithCache` 快取刻度、文字與紅線弧；指針／掃描光弧於 `onDrawBehind` 讀取 `rpmProvider()`。
- `ShiftLights.kt`：7 顆 LED 換檔提示，僅於繪製階段讀取 RPM。
- `RpmReadout.kt`：量化 RPM 數字與「斷油／回火」狀態。
- `Oscilloscope.kt`：迷你波形示波器，重用 Path。
- `ThrottleZone.kt`：`pointerInput` 多點觸控油門區（放開自動歸零）與按壓式 Blip 補油鈕。
- `GearPanel.kt`：檔位顯示與升／降檔按鈕。
- `TuningSheet.kt`：`ModalBottomSheet` 提供汽缸數、衝程、點火角、排氣管、紅線、預設檔位、點火開關調整。

## 5. 建置與驗證狀態

- 指令：`.\gradlew.bat :app:assembleDebug --console=plain` → **BUILD SUCCESSFUL**
- 產物：`app/build/outputs/apk/debug/app-debug.apk`
- APK 內含（arm64-v8a、x86_64 各一份）：
  - `libengine_synth.so`、`liboboe.so`、`libc++_shared.so`
- 靜態檢查：`onAudioReady` 路徑無配置、無鎖、無日誌；高頻遙測僅以 lambda 於 Draw Phase 讀取。

## 6. 待辦（Phase 5：實機驗證）

> 音質、爆音與延遲相關項目**需驗證**。

- [ ] Oboe stream 可正常開啟／啟動（logcat 無 openStream／requestStart 錯誤）
- [ ] 怠速、空檔催油、各檔位加速、升檔掉轉、收油降轉行為合理
- [ ] 紅線斷油與斷油震動回饋（Haptic）、換檔提示燈
- [ ] 收油回火聲，四種排氣管 preset 差異明顯
- [ ] 調整汽缸數／衝程／點火角／紅線／點火開關即時生效且無明顯爆音
- [ ] 油門多點觸控、Blip 補油、升／降檔按鈕
- [ ] 背景／前景切換：ON_STOP 自動靜音並停 stream，回前景恢復播放
- [ ] AudioFocus 搶占（來電／其他 App）與耳機斷線（BECOMING_NOISY）靜音
- [ ] 音訊延遲與 UI 60–120 FPS 表現
- [ ] release 建置（R8 最佳化）下 JNI 與音訊仍正常

## 7. 備註

- 尚未建立 git commit。
- 工作樹另有未追蹤項目：`.idea/`、`agents.md`、`engine-note-sim-context.md`、`build/`；根目錄 `.gitignore` 尚未涵蓋 `build/`，建議補上。
- `TuningSheet` 紅線 Slider 拖曳時每個 tick 都會呼叫 `nativeSetConfig`；若需在調校同時催油，建議後續加上節流（debounce／降頻）。