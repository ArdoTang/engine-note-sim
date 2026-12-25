# Project: engine-note-sim

## Project Structure
```text
engine-note-sim/
├── app/
│   ├── src/
│   │   └── main/
│   │       ├── cpp/
│   │       │   ├── CMakeLists.txt
│   │       │   ├── EngineSynth.cpp
│   │       │   ├── EngineSynth.h
│   │       │   ├── ExhaustDsp.cpp
│   │       │   ├── ExhaustDsp.h
│   │       │   ├── jni_bridge.cpp
│   │       │   ├── OboePlayer.cpp
│   │       │   └── OboePlayer.h
│   │       ├── java/
│   │       │   └── com/
│   │       │       └── example/
│   │       │           └── engine_note_sim/
│   │       │               ├── audio/
│   │       │               │   ├── NativeAudioBridge.kt
│   │       │               │   └── TelemetryBuffer.kt
│   │       │               ├── model/
│   │       │               │   └── EngineConfig.kt
│   │       │               ├── ui/
│   │       │               │   ├── dashboard/
│   │       │               │   │   ├── DashboardPalette.kt
│   │       │               │   │   ├── DashboardScreen.kt
│   │       │               │   │   ├── GearPanel.kt
│   │       │               │   │   ├── Oscilloscope.kt
│   │       │               │   │   ├── RpmReadout.kt
│   │       │               │   │   ├── ShiftLights.kt
│   │       │               │   │   ├── Tachometer.kt
│   │       │               │   │   ├── ThrottleZone.kt
│   │       │               │   │   └── TuningSheet.kt
│   │       │               │   └── theme/
│   │       │               │       ├── Color.kt
│   │       │               │       ├── Theme.kt
│   │       │               │       └── Type.kt
│   │       │               ├── EngineViewModel.kt
│   │       │               └── MainActivity.kt
│   │       ├── keepRules/
│   │       │   └── rules.keep
│   │       ├── res/
│   │       │   └── values/
│   │       │       ├── colors.xml
│   │       │       ├── strings.xml
│   │       │       └── themes.xml
│   │       └── AndroidManifest.xml
│   ├── .gitignore
│   └── build.gradle.kts
├── gradle/
│   ├── wrapper/
│   │   └── gradle-wrapper.properties
│   ├── gradle-daemon-jvm.properties
│   └── libs.versions.toml
├── .gitignore
├── agents.md
├── build.gradle.kts
├── gradle.properties
├── project_status.md
└── settings.gradle.kts
```

## File Contents

### `.gitignore`
```text
# NDK / CMake 編譯暫存
.cxx/
app/.cxx/
*.so
*.o

# Android 本機與金鑰設定
local.properties
*.jks
*.keystore

# IDE 暫存
.idea/caches/
.idea/libraries/
.idea/workspace.xml

# Other
treepack.py

```

### `agents.md`
```markdown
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

```

### `app/.gitignore`
```text
/build

```

### `app/build.gradle.kts`
```kotlin
plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.compose)
}

android {
    namespace = "com.example.engine_note_sim"
    compileSdk {
        version = release(37)
    }
    ndkVersion = "30.0.16248370"

    defaultConfig {
        applicationId = "com.example.engine_note_sim"
        minSdk = 35
        targetSdk = 37
        versionCode = 1
        versionName = "1.0"

        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"

        externalNativeBuild {
            cmake {
                cppFlags += listOf("-std=c++17", "-fno-exceptions", "-fno-rtti")
                arguments += listOf("-DANDROID_STL=c++_shared")
            }
        }
        ndk {
            abiFilters += listOf("arm64-v8a", "x86_64")
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "4.4.5"
        }
    }

    buildTypes {
        release {
            optimization {
                enable = true
                packageScope = setOf("androidx.**", "kotlin.**", "kotlinx.**")
            }
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_11
        targetCompatibility = JavaVersion.VERSION_11
    }
    buildFeatures {
        compose = true
        prefab = true
    }
}

dependencies {
    implementation(platform(libs.androidx.compose.bom))
    implementation(libs.androidx.activity.compose)
    implementation(libs.androidx.compose.material3)
    implementation(libs.androidx.compose.ui)
    implementation(libs.androidx.compose.ui.graphics)
    implementation(libs.androidx.compose.ui.tooling.preview)
    implementation(libs.androidx.core.ktx)
    implementation(libs.androidx.lifecycle.runtime.ktx)
    implementation(libs.androidx.lifecycle.viewmodel.compose)
    implementation(libs.oboe)
    testImplementation(libs.junit)
    androidTestImplementation(platform(libs.androidx.compose.bom))
    androidTestImplementation(libs.androidx.compose.ui.test.junit4)
    androidTestImplementation(libs.androidx.espresso.core)
    androidTestImplementation(libs.androidx.junit)
    debugImplementation(libs.androidx.compose.ui.test.manifest)
    debugImplementation(libs.androidx.compose.ui.tooling)
}

```

### `app/src/main/AndroidManifest.xml`
```xml
<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android"
    xmlns:tools="http://schemas.android.com/tools">

    <application
        android:allowBackup="true"
        android:dataExtractionRules="@xml/data_extraction_rules"
        android:fullBackupContent="@xml/backup_rules"
        android:icon="@mipmap/ic_launcher"
        android:label="@string/app_name"
        android:roundIcon="@mipmap/ic_launcher_round"
        android:supportsRtl="true"
        android:theme="@style/Theme.Enginenotesim">
        <activity
            android:name=".MainActivity"
            android:exported="true"
            android:label="@string/app_name"
            android:theme="@style/Theme.Enginenotesim"
            android:windowSoftInputMode="adjustResize">
            <intent-filter>
                <action android:name="android.intent.action.MAIN" />

                <category android:name="android.intent.category.LAUNCHER" />
            </intent-filter>
        </activity>
    </application>

</manifest>

```

### `app/src/main/cpp/CMakeLists.txt`
```txt
cmake_minimum_required(VERSION 3.22.1)
project("engine_synth")

find_package(oboe REQUIRED CONFIG)

add_library(engine_synth SHARED
        jni_bridge.cpp
        EngineSynth.cpp
        ExhaustDsp.cpp
        OboePlayer.cpp
)

target_compile_features(engine_synth PRIVATE cxx_std_17)
target_compile_options(engine_synth PRIVATE -fno-exceptions -fno-rtti)

target_link_libraries(engine_synth
        oboe::oboe
        log
)

```

### `app/src/main/cpp/EngineSynth.cpp`
```cpp
#include "EngineSynth.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kGearRatios[6] = {2.75f, 2.00f, 1.60f, 1.35f, 1.18f, 1.05f};
constexpr float kFinalDrive = 7.4f;     // 等效一次+二次減速比（高轉跑車齒比，20k RPM 可達 ~305 km/h）
constexpr float kWheelRadius = 0.315f;
constexpr float kVehicleMass = 280.0f;  // 摩托車含騎士
constexpr float kDrivetrainEff = 0.9f;

inline float clampf(float v, float lo, float hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline int clampi(int v, int lo, int hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline float onePoleLpCoef(float hz, float sr) noexcept {
    return clampf(1.0f - std::exp(-kTwoPi * hz / sr), 0.005f, 1.0f);
}

inline float onePoleHpAlpha(float hz, float sr) noexcept {
    return clampf(std::exp(-kTwoPi * hz / sr), 0.0f, 0.999f);
}

inline float speedFromRpm(float rpm, float ratio) noexcept {
    return (rpm / 60.0f) * (kTwoPi * kWheelRadius) / std::max(ratio, 0.1f);
}
}  // namespace

void EngineSynth::DcBlocker::prepare(float cutoffHz, float sampleRate) noexcept {
    const float sr = sampleRate > 1.0f ? sampleRate : 48000.0f;
    r = clampf(std::exp(-kTwoPi * cutoffHz / sr), 0.90f, 0.9995f);
    reset();
}

EngineSynth::EngineSynth() noexcept {
    for (int i = 0; i < kMaxIgnitionAngles; ++i) {
        cfgIgnitionAngles_[i].store(0.0f, std::memory_order_relaxed);
    }
    cfgIgnitionAngles_[0].store(0.0f, std::memory_order_relaxed);
    cfgIgnitionAngles_[1].store(180.0f, std::memory_order_relaxed);
    cfgIgnitionAngles_[2].store(360.0f, std::memory_order_relaxed);
    cfgIgnitionAngles_[3].store(540.0f, std::memory_order_relaxed);
    for (int i = 0; i < kTelemetryWaveformSize; ++i) {
        waveRing_[i].store(0.0f, std::memory_order_relaxed);
    }
}

void EngineSynth::prepare(int32_t sampleRate, int32_t channelCount) noexcept {
    if (sampleRate <= 0) sampleRate = 48000;
    sampleRate_ = sampleRate;
    channelCount_ = channelCount > 0 ? channelCount : 1;

    exhaust_.prepare(sampleRate_);

    const float sr = static_cast<float>(sampleRate_);
    // ~28 Hz DC blockers eliminate unipolar buildup and keep waveform centered at 0.
    preExhaustDc_.prepare(28.0f, sr);
    masterDc_.prepare(26.0f, sr);

    throttleSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.020f * sr)), 0.0f, 1.0f);
    gainSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.020f * sr)), 0.0f, 1.0f);
    paramSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.025f * sr)), 0.0f, 1.0f);

    // Anti-pop smoothers for rev limiter gate (~1.5 ms), ignition toggle (~6 ms), backfire onset (~0.8 ms).
    sparkGateSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0015f * sr)), 0.005f, 1.0f);
    ignitionMixCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0060f * sr)), 0.002f, 1.0f);
    popSigSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0008f * sr)), 0.01f, 1.0f);

    // ~0.38 ms attack preserves explosive gasoline ignition snap while curbing aliasing clicks.
    ignitionAttackCoef_ = clampf(1.0f - std::exp(-1.0f / (0.00038f * sr)), 0.015f, 1.0f);

    // Combustion crack transient bandpass (~450-3200 Hz for richer mid-high bark).
    crackDecay_ = std::exp(-1.0f / (0.0032f * sr));
    crackHpCoef_ = onePoleHpAlpha(450.0f, sr);
    crackLpCoef_ = onePoleLpCoef(3200.0f, sr);

    // Exhaust gas flow noise bandpass (~550-2400 Hz), pulse-modulated per firing.
    flowHpCoef_ = onePoleHpAlpha(550.0f, sr);
    flowLpCoef_ = onePoleLpCoef(2400.0f, sr);

    // Overrun backfire pop decay.
    popEnvDecay_ = std::exp(-1.0f / (0.042f * sr));
    popCrackDecay_ = std::exp(-1.0f / (0.0065f * sr));

    localIdleRpm_ = clampf(cfgIdleRpm_.load(std::memory_order_relaxed), 900.0f, 2500.0f);
    localDefaultGear_ = clampi(cfgDefaultGear_.load(std::memory_order_relaxed), 1, kNumGears);
    localRevResponse_ = clampf(cfgRevResponse_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localEngineBrakeIntensity_ =
            clampf(cfgEngineBrakeIntensity_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localRevLimitFreqHz_ =
            clampf(cfgRevLimitFreqHz_.load(std::memory_order_relaxed), 10.0f, 25.0f);
    localCombustionCrispness_ =
            clampf(cfgCombustionCrispness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustFlow_ = clampf(cfgExhaustFlow_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localToneThickness_ = clampf(cfgToneThickness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustFreqHz_ = clampf(cfgExhaustFreqHz_.load(std::memory_order_relaxed), 55.0f, 200.0f);
    localExhaustResonance_ =
            clampf(cfgExhaustResonance_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustOpenness_ =
            clampf(cfgExhaustOpenness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireEnabled_ = cfgBackfireEnabled_.load(std::memory_order_relaxed);
    localBackfireFrequency_ =
            clampf(cfgBackfireFrequency_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireIntensity_ =
            clampf(cfgBackfireIntensity_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireTone_ = clampf(cfgBackfireTone_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireMaxPops_ = clampi(cfgBackfireMaxPops_.load(std::memory_order_relaxed), 1, 5);

    smoothedRevResponse_ = localRevResponse_;
    smoothedEngineBrake_ = localEngineBrakeIntensity_;
    smoothedRevLimitFreqHz_ = localRevLimitFreqHz_;
    smoothedCombustionCrispness_ = localCombustionCrispness_;
    smoothedExhaustFlow_ = localExhaustFlow_;
    smoothedToneThickness_ = localToneThickness_;
    smoothedBackfireFreq_ = localBackfireFrequency_;
    smoothedBackfireIntensity_ = localBackfireIntensity_;
    smoothedBackfireTone_ = localBackfireTone_;

    sparkGateSmooth_ = 1.0f;
    ignitionMix_ = 1.0f;
    popSigSmooth_ = 0.0f;

    const float initLpHz = 1100.0f * std::pow(8200.0f / 1100.0f, smoothedToneThickness_);
    masterLpCoef_ = onePoleLpCoef(initLpHz, sr);
    masterMakeupGain_ = 1.25f + (1.0f - smoothedToneThickness_) * 0.25f;

    const float initPopLpHz = 420.0f * std::pow(1800.0f / 420.0f, smoothedBackfireTone_);
    popLpCoef_ = onePoleLpCoef(initPopLpHz, sr);

    rpm_ = localIdleRpm_;
    speedMps_ = 0.0f;
    gear_ = localDefaultGear_;
    prevGear_ = localDefaultGear_;
    shiftBlendTimer_ = 0.0f;
    clutchLocked_ = false;
    autoBlipTimer_ = 0.0f;
    autoBlipDuration_ = 0.12f;
    autoBlipPeak_ = 0.26f;

    revLimitActive_ = false;
    revLimitGateOpen_ = true;
    prevRevLimitGateOpen_ = true;
    revLimitPhase_ = 0.0f;
    controlCounter_ = 0;

    crankAngle_ = 0.0;
    ignitionFast_ = 0.0f;
    ignitionSlow_ = 0.0f;
    ignitionSmooth_ = 0.0f;
    pulseJitterDecay_ = 1.0f;
    lastPulseAmp_ = 1.0f;

    thumpPhase_ = 0.0f;
    thumpEnv_ = 0.0f;
    thumpFreqHz_ = 115.0f;

    crackEnv_ = 0.0f;
    crackHpPrevIn_ = 0.0f;
    crackHpState_ = 0.0f;
    crackLpState_ = 0.0f;

    flowHpPrevIn_ = 0.0f;
    flowHpState_ = 0.0f;
    flowLpState_ = 0.0f;
    flowPulseEnv_ = 0.0f;

    firingPhase_ = 0.0f;
    crankSinePhase_ = 0.0f;
    subOctavePhase_ = 0.0f;

    popEnv_ = 0.0f;
    popCrackEnv_ = 0.0f;
    popBoomPhase_ = 0.0f;
    popBoomFreqHz_ = 135.0f;
    popLpState1_ = 0.0f;
    popLpState2_ = 0.0f;
    popSmooth_ = 0.0f;
    popHoldSamples_ = 0;
    popHoldTarget_ = 0;
    multiPopDelay_ = 0;
    multiPopCount_ = 0;
    lcgState_ = 0x12345678u;
    masterLpState_ = 0.0f;

    decimateStride_ = std::max(1, sampleRate_ / 8000);
    decimateCounter_ = 0;
    decimateAccum_ = 0.0f;
    localWaveWrite_ = 0;
    waveWriteCount_.store(0, std::memory_order_release);
    for (int i = 0; i < kTelemetryWaveformSize; ++i) {
        waveRing_[i].store(0.0f, std::memory_order_relaxed);
    }

    telemRpm_.store(rpm_, std::memory_order_relaxed);
    telemLoad_.store(0.0f, std::memory_order_relaxed);
    telemGear_.store(gear_, std::memory_order_relaxed);
    telemRevLimit_.store(0, std::memory_order_relaxed);
    telemBackfire_.store(0, std::memory_order_relaxed);

    throttleTarget_ = 0.0f;
    smoothedThrottle_ = 0.0f;
    masterGainTarget_ = clampf(ctlMasterGain_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    smoothedGain_ = masterGainTarget_;

    lastConfigVersion_ = 0xFFFFFFFFu;
    prepared_ = true;
}

void EngineSynth::setConfig(int cylinders, const float* ignitionAnglesDeg, int angleCount,
                            int defaultGear, bool ignitionEnabled, float redlineRpm,
                            float idleRpm, float revResponse, float engineBrakeIntensity,
                            float revLimitFreqHz, float combustionCrispness,
                            float exhaustFlow, float toneThickness, float exhaustFreqHz,
                            float exhaustResonance, float exhaustOpenness,
                            bool backfireEnabled, float backfireFrequency,
                            float backfireIntensity, float backfireTone,
                            int backfireMaxPops) noexcept {
    cfgCylinders_.store(clampi(cylinders, 1, kMaxCylinders), std::memory_order_relaxed);
    const int count = clampi(angleCount, 0, kMaxIgnitionAngles);
    cfgAngleCount_.store(count, std::memory_order_relaxed);
    for (int i = 0; i < kMaxIgnitionAngles; ++i) {
        float a = 0.0f;
        if (ignitionAnglesDeg != nullptr && i < count) a = ignitionAnglesDeg[i];
        cfgIgnitionAngles_[i].store(a, std::memory_order_relaxed);
    }
    cfgDefaultGear_.store(clampi(defaultGear, 1, kNumGears), std::memory_order_relaxed);
    cfgIgnitionEnabled_.store(ignitionEnabled, std::memory_order_relaxed);
    cfgRedlineRpm_.store(clampf(redlineRpm, 4000.0f, 20000.0f), std::memory_order_relaxed);
    cfgIdleRpm_.store(clampf(idleRpm, 900.0f, 2500.0f), std::memory_order_relaxed);
    cfgRevResponse_.store(clampf(revResponse, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgEngineBrakeIntensity_.store(clampf(engineBrakeIntensity, 0.0f, 1.0f),
                                   std::memory_order_relaxed);
    cfgRevLimitFreqHz_.store(clampf(revLimitFreqHz, 10.0f, 25.0f), std::memory_order_relaxed);
    cfgCombustionCrispness_.store(clampf(combustionCrispness, 0.0f, 1.0f),
                                  std::memory_order_relaxed);
    cfgExhaustFlow_.store(clampf(exhaustFlow, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgToneThickness_.store(clampf(toneThickness, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgExhaustFreqHz_.store(clampf(exhaustFreqHz, 55.0f, 200.0f), std::memory_order_relaxed);
    cfgExhaustResonance_.store(clampf(exhaustResonance, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgExhaustOpenness_.store(clampf(exhaustOpenness, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgBackfireEnabled_.store(backfireEnabled, std::memory_order_relaxed);
    cfgBackfireFrequency_.store(clampf(backfireFrequency, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgBackfireIntensity_.store(clampf(backfireIntensity, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgBackfireTone_.store(clampf(backfireTone, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgBackfireMaxPops_.store(clampi(backfireMaxPops, 1, 5), std::memory_order_relaxed);
    configVersion_.fetch_add(1, std::memory_order_release);
}

void EngineSynth::setControls(float throttle, int gear, bool ignitionEnabled,
                              float masterGain) noexcept {
    ctlThrottle_.store(clampf(throttle, 0.0f, 1.0f), std::memory_order_relaxed);
    ctlGear_.store(clampi(gear, 0, kNumGears), std::memory_order_relaxed);
    ctlIgnitionEnabled_.store(ignitionEnabled, std::memory_order_relaxed);
    ctlMasterGain_.store(clampf(masterGain, 0.0f, 1.0f), std::memory_order_relaxed);
}

void EngineSynth::applyConfigIfChanged() noexcept {
    const uint32_t v = configVersion_.load(std::memory_order_acquire);
    if (v == lastConfigVersion_) return;
    lastConfigVersion_ = v;

    localCylinders_ = clampi(cfgCylinders_.load(std::memory_order_relaxed), 1, kMaxCylinders);
    localAngleCount_ = clampi(cfgAngleCount_.load(std::memory_order_relaxed), 0, kMaxIgnitionAngles);
    for (int i = 0; i < kMaxIgnitionAngles; ++i) {
        localAngles_[i] = (i < localAngleCount_)
                                  ? cfgIgnitionAngles_[i].load(std::memory_order_relaxed)
                                  : 0.0f;
    }
    localDefaultGear_ = clampi(cfgDefaultGear_.load(std::memory_order_relaxed), 1, kNumGears);
    localCfgIgnition_ = cfgIgnitionEnabled_.load(std::memory_order_relaxed);
    localRedlineRpm_ = clampf(cfgRedlineRpm_.load(std::memory_order_relaxed), 4000.0f, 20000.0f);
    localIdleRpm_ = clampf(cfgIdleRpm_.load(std::memory_order_relaxed), 900.0f, 2500.0f);
    localRevResponse_ = clampf(cfgRevResponse_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localEngineBrakeIntensity_ =
            clampf(cfgEngineBrakeIntensity_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localRevLimitFreqHz_ =
            clampf(cfgRevLimitFreqHz_.load(std::memory_order_relaxed), 10.0f, 25.0f);
    localCombustionCrispness_ =
            clampf(cfgCombustionCrispness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustFlow_ = clampf(cfgExhaustFlow_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localToneThickness_ = clampf(cfgToneThickness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustFreqHz_ = clampf(cfgExhaustFreqHz_.load(std::memory_order_relaxed), 55.0f, 200.0f);
    localExhaustResonance_ =
            clampf(cfgExhaustResonance_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustOpenness_ =
            clampf(cfgExhaustOpenness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireEnabled_ = cfgBackfireEnabled_.load(std::memory_order_relaxed);
    localBackfireFrequency_ =
            clampf(cfgBackfireFrequency_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireIntensity_ =
            clampf(cfgBackfireIntensity_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireTone_ = clampf(cfgBackfireTone_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireMaxPops_ = clampi(cfgBackfireMaxPops_.load(std::memory_order_relaxed), 1, 5);

    exhaust_.setParams(localExhaustFreqHz_, localExhaustResonance_,
                       localExhaustOpenness_, localCylinders_);
}

float EngineSynth::torqueFactor(float rpm) const noexcept {
    // High-revving motorcycle torque curve tuned to pull strongly all the way to 20,000 RPM.
    if (rpm < 2000.0f) return 0.78f + 0.12f * (rpm / 2000.0f);
    if (rpm < 9000.0f) {
        const float t = (rpm - 2000.0f) / 7000.0f;
        return 0.90f + 0.10f * std::sin(0.5f * kPi * t);
    }
    if (rpm < 15000.0f) {
        return 1.00f - 0.10f * ((rpm - 9000.0f) / 6000.0f);
    }
    if (rpm < 20000.0f) {
        return 0.90f - 0.14f * ((rpm - 15000.0f) / 5000.0f);
    }
    return 0.76f;
}

uint32_t EngineSynth::nextLcg() noexcept {
    lcgState_ = lcgState_ * 1664525u + 1013904223u;
    return lcgState_;
}

float EngineSynth::nextNoise() noexcept {
    return static_cast<float>(static_cast<int32_t>(nextLcg() >> 8) - 8388608) *
           (1.0f / 8388608.0f);
}

void EngineSynth::updatePhysics(float effThrottle, bool ignitionEnabled) noexcept {
    const float dt = static_cast<float>(kControlTickSamples) / static_cast<float>(sampleRate_);
    const float redline = clampf(localRedlineRpm_, 4000.0f, 20000.0f);
    const float idleRpm = clampf(localIdleRpm_, 900.0f, 2500.0f);
    const float maxRpm = std::min(21000.0f, redline * 1.02f);
    const bool throttleClosed = (effThrottle < 0.04f);

    // User-tunable rev response multiplier (0.0 -> 0.25x relaxed/heavy, 0.45 -> 0.72x, 1.0 -> 1.30x snappy).
    const float revScale = 0.25f + 1.05f * smoothedRevResponse_;

    // Handle gear transitions safely (including rapid consecutive up/down shifts).
    if (gear_ != prevGear_) {
        const bool isDownshift = (prevGear_ > 0 && gear_ >= 1 && gear_ < prevGear_);
        if (isDownshift) {
            const float newRatio = kGearRatios[gear_ - 1] * kFinalDrive;
            const float wheelRpm = (speedMps_ / (kTwoPi * kWheelRadius)) * 60.0f;
            const float projectedCoupledRpm = wheelRpm * newRatio;

            // Slipper-clutch over-rev guard: never let downshift trap speedMps_ above redline.
            if (projectedCoupledRpm > redline * 1.005f) {
                speedMps_ = speedFromRpm(redline * 0.99f, newRatio);
                rpm_ = std::min(rpm_, redline * 0.99f);
                autoBlipTimer_ = 0.0f;
                revLimitActive_ = true;
            } else if (ignitionEnabled &&
                       rpm_ > idleRpm + 400.0f &&
                       rpm_ < redline * 0.85f &&
                       projectedCoupledRpm < redline * 0.88f &&
                       effThrottle < 0.15f &&
                       autoBlipTimer_ <= 0.0f) {
                // Natural mild downshift blip only when safely below redline & not already blipping.
                const float rpmFactor = clampf((rpm_ - idleRpm) / 9000.0f, 0.0f, 1.0f);
                autoBlipDuration_ = 0.10f + 0.025f * rpmFactor;
                autoBlipTimer_ = autoBlipDuration_;
                autoBlipPeak_ = 0.24f + 0.10f * rpmFactor;
            }
        } else {
            // Upshift cancels any lingering auto-blip immediately.
            autoBlipTimer_ = 0.0f;
        }
        shiftBlendTimer_ = 0.08f;
        clutchLocked_ = false;
        prevGear_ = gear_;
    }

    if (shiftBlendTimer_ > 0.0f) {
        shiftBlendTimer_ = std::max(0.0f, shiftBlendTimer_ - dt);
    }

    // Periodic rev limiter with tight hysteresis so it bounces cleanly at redline.
    if (!ignitionEnabled) {
        revLimitActive_ = false;
        revLimitGateOpen_ = true;
        prevRevLimitGateOpen_ = true;
        revLimitPhase_ = 0.0f;
    } else if (rpm_ >= redline) {
        revLimitActive_ = true;
    } else if (revLimitActive_ && (rpm_ <= redline - 320.0f || throttleClosed)) {
        if (rpm_ <= redline - 200.0f) {
            revLimitActive_ = false;
            revLimitGateOpen_ = true;
            prevRevLimitGateOpen_ = true;
            revLimitPhase_ = 0.0f;
        }
    }

    if (revLimitActive_) {
        prevRevLimitGateOpen_ = revLimitGateOpen_;
        revLimitPhase_ += smoothedRevLimitFreqHz_ * dt;
        if (revLimitPhase_ >= 1.0f) revLimitPhase_ -= std::floor(revLimitPhase_);
        revLimitGateOpen_ = (revLimitPhase_ < 0.42f);

        // Emit a punchy pop on the falling edge of the limiter gate.
        if (prevRevLimitGateOpen_ && !revLimitGateOpen_ && !throttleClosed &&
            localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.05f) {
            if (popEnv_ < 0.05f) popBoomPhase_ = 0.0f;
            popEnv_ = std::max(popEnv_, 0.50f + 0.45f * smoothedBackfireIntensity_);
            popCrackEnv_ = std::max(popCrackEnv_, 0.65f + 0.35f * smoothedBackfireIntensity_);
            popBoomFreqHz_ = 135.0f + 40.0f * smoothedBackfireTone_;
            popHoldTarget_ = static_cast<int>(0.065f * static_cast<float>(sampleRate_));
            popHoldSamples_ = popHoldTarget_;
        }
    } else {
        revLimitGateOpen_ = true;
        prevRevLimitGateOpen_ = true;
    }

    // Engine torque at crank (Nm), scaled by user's revResponse parameter.
    float torque = 0.0f;
    if (ignitionEnabled && (!revLimitActive_ || revLimitGateOpen_)) {
        torque = torqueFactor(rpm_) * 128.0f * effThrottle * revScale;
        if (rpm_ < idleRpm + 180.0f) {
            torque += std::max(0.0f, idleRpm - rpm_) * 0.07f + 4.5f;
        }
    }
    const float friction = 5.5f + 0.0018f * rpm_;
    const bool gearEngaged = (gear_ >= 1 && gear_ <= kNumGears);

    if (!gearEngaged) {
        clutchLocked_ = false;
        const float inertia = 0.065f;
        if (ignitionEnabled) {
            if (throttleClosed && rpm_ > idleRpm + 50.0f) {
                const float decelRpmPerSec = 1600.0f + 3400.0f * smoothedEngineBrake_;
                rpm_ = std::max(idleRpm, rpm_ - decelRpmPerSec * dt);
            } else {
                const float dOmega = (torque - friction) / inertia;
                const float omega = rpm_ * kTwoPi / 60.0f + dOmega * dt;
                rpm_ = omega * 60.0f / kTwoPi;
                if (rpm_ < idleRpm * 0.96f && throttleClosed) {
                    rpm_ = idleRpm * 0.96f;
                }
            }
        } else {
            rpm_ = rpm_ - 3200.0f * dt;
        }
        if (speedMps_ > 0.0f) {
            const float decel = 0.8f + 0.015f * speedMps_ * speedMps_;
            speedMps_ = std::max(0.0f, speedMps_ - decel * dt);
        }
    } else {
        const float ratio = kGearRatios[gear_ - 1] * kFinalDrive;
        // 1.00 in 1st gear down to 0.38 in 6th gear so higher gears always brake gentler.
        const float gearRatioNorm = kGearRatios[gear_ - 1] / kGearRatios[0];
        const float maxAllowedSpeed = speedFromRpm(redline * 1.005f, ratio);
        // Smooth range from almost free coasting (0.04 at 0%) to strong engine braking (2.6 at 100%).
        const float brakeMult = 0.04f + 2.56f * smoothedEngineBrake_;
        const float closedFactor = 1.0f - effThrottle;

        float force = torque * ratio * kDrivetrainEff / kWheelRadius;
        if (force > 4800.0f) force = 4800.0f;

        // While rev-limiting, stop accumulating excess vehicle speed above redline.
        if (revLimitActive_ && speedMps_ >= maxAllowedSpeed * 0.992f) {
            force = 0.0f;
        }

        // Moderate aero drag keeps 6th-gear high-speed coasting realistic instead of wall-hitting.
        const float drag = 0.14f * speedMps_ * speedMps_;
        const float rolling = speedMps_ > 0.05f ? 32.0f : 0.0f;
        // Physical engine braking scales naturally with gear ratio (stronger in low gears).
        const float engineBrakeForce =
                (speedMps_ > 0.05f)
                        ? (friction * ratio * (0.95f * brakeMult) / kWheelRadius) * closedFactor
                        : 0.0f;

        float accel = (force - (drag + rolling + engineBrakeForce)) / kVehicleMass;

        // Overrun deceleration assist ONLY scales with user's engineBrakeIntensity AND gearRatioNorm.
        // At 0% engine brake there is no forced brake wall; at redline over-rev, always release cleanly.
        if (throttleClosed && speedMps_ > 0.05f) {
            const float rpmRatio =
                    clampf((rpm_ - idleRpm) / std::max(redline - idleRpm, 1000.0f), 0.0f, 1.2f);
            float overrunRpmDrop = 0.0f;
            if (smoothedEngineBrake_ > 0.01f) {
                overrunRpmDrop =
                        (2400.0f * smoothedEngineBrake_) * gearRatioNorm * (0.45f + 0.70f * rpmRatio);
            }
            if (rpm_ > redline * 0.97f) {
                overrunRpmDrop = std::max(overrunRpmDrop, 1800.0f);
            }
            if (overrunRpmDrop > 0.0f) {
                const float overrunSpeedDrop =
                        (overrunRpmDrop / 60.0f) * (kTwoPi * kWheelRadius) / ratio;
                accel = std::min(accel, -overrunSpeedDrop);
            }
        }

        speedMps_ = std::max(0.0f, speedMps_ + accel * dt);
        // Hard-cap vehicle speed so coupledRpm never drifts indefinitely above redline.
        if (speedMps_ > maxAllowedSpeed) {
            speedMps_ = maxAllowedSpeed;
        }

        const float wheelRpm = (speedMps_ / (kTwoPi * kWheelRadius)) * 60.0f;
        const float coupledRpm = wheelRpm * ratio;

        if (!ignitionEnabled) {
            clutchLocked_ = false;
            rpm_ = rpm_ - 3200.0f * dt;
        } else if (throttleClosed && rpm_ > idleRpm + 80.0f) {
            if (rpm_ > coupledRpm + 60.0f) {
                // Clutch is still slipping (e.g. quick rev from standstill):
                // drop directly at an engine-brake-scaled rate with no double-dt lag.
                const float dropPerSec =
                        (900.0f + 2600.0f * smoothedEngineBrake_) * (0.6f + 0.4f * gearRatioNorm);
                rpm_ = std::max(idleRpm, std::max(coupledRpm, rpm_ - dropPerSec * dt));
            } else {
                // Clutch coupled: track coupledRpm smoothly so engine brake follows gear ratio.
                const float target = std::max(idleRpm, coupledRpm);
                rpm_ += (target - rpm_) * std::min(1.0f, 16.0f * dt);
            }
            if (coupledRpm < idleRpm) clutchLocked_ = false;
        } else {
            // Smooth clutch engagement without artificial minSlipTarget jump or plateau.
            if (coupledRpm < idleRpm * 0.94f && effThrottle < 0.05f) {
                clutchLocked_ = false;
            }
            if (!clutchLocked_ && shiftBlendTimer_ <= 0.0f &&
                coupledRpm >= std::max(idleRpm, rpm_ - 120.0f)) {
                clutchLocked_ = true;
            }

            if (clutchLocked_) {
                if (shiftBlendTimer_ > 0.0f) {
                    rpm_ += (coupledRpm - rpm_) * std::min(1.0f, 20.0f * dt);
                } else {
                    rpm_ = coupledRpm;
                }
            } else {
                // Smooth inertia-based clutch slip launch: rises continuously from idle with ZERO stall.
                const float slipInertia = 0.075f + 0.012f * static_cast<float>(gear_ - 1);
                const float clutchDrag = clampf((rpm_ - coupledRpm) * 0.012f, 0.0f, 55.0f) *
                                         (0.35f + 0.65f * effThrottle);
                const float netTorque = torque - friction * 0.75f - clutchDrag * 0.35f;
                const float dRpm = (netTorque / slipInertia) * (60.0f / kTwoPi) * dt;
                float nextRpm = rpm_ + dRpm;

                if (shiftBlendTimer_ > 0.0f) {
                    // During gear shift, gently guide RPM toward the new gear's coupled speed.
                    nextRpm += (coupledRpm - nextRpm) * std::min(1.0f, 12.0f * dt);
                }

                // Never let slipping RPM drop below coupledRpm while accelerating under load.
                if (nextRpm < coupledRpm) nextRpm = coupledRpm;
                if (nextRpm < idleRpm) nextRpm = idleRpm;
                rpm_ = nextRpm;
            }
        }
    }

    // Bounce cleanly between redline-240 and redline while limiter is active & throttle open.
    if (revLimitActive_ && !throttleClosed && rpm_ > redline + 60.0f) {
        rpm_ = redline + 60.0f;
    }

    rpm_ = clampf(rpm_, 0.0f, maxRpm);
}

void EngineSynth::render(float* interleavedOut, int32_t numFrames) noexcept {
    if (interleavedOut == nullptr || numFrames <= 0) return;
    if (!prepared_) {
        const int ch = channelCount_ > 0 ? channelCount_ : 1;
        const int32_t total = numFrames * ch;
        for (int32_t i = 0; i < total; ++i) interleavedOut[i] = 0.0f;
        return;
    }

    applyConfigIfChanged();

    throttleTarget_ = clampf(ctlThrottle_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    masterGainTarget_ = clampf(ctlMasterGain_.load(std::memory_order_relaxed), 0.0f, 1.0f);

    const float sr = static_cast<float>(sampleRate_);
    const float dt = 1.0f / sr;
    constexpr float cycleDeg = 720.0f;
    const int32_t channels = channelCount_;

    for (int32_t frame = 0; frame < numFrames; ++frame) {
        // ---- Per-sample parameter smoothing ----
        smoothedThrottle_ += throttleSmoothCoef_ * (throttleTarget_ - smoothedThrottle_);
        smoothedGain_ += gainSmoothCoef_ * (masterGainTarget_ - smoothedGain_);
        smoothedRevResponse_ +=
                paramSmoothCoef_ * (localRevResponse_ - smoothedRevResponse_);
        smoothedEngineBrake_ +=
                paramSmoothCoef_ * (localEngineBrakeIntensity_ - smoothedEngineBrake_);
        smoothedRevLimitFreqHz_ +=
                paramSmoothCoef_ * (localRevLimitFreqHz_ - smoothedRevLimitFreqHz_);
        smoothedCombustionCrispness_ +=
                paramSmoothCoef_ * (localCombustionCrispness_ - smoothedCombustionCrispness_);
        smoothedExhaustFlow_ += paramSmoothCoef_ * (localExhaustFlow_ - smoothedExhaustFlow_);
        smoothedToneThickness_ +=
                paramSmoothCoef_ * (localToneThickness_ - smoothedToneThickness_);
        smoothedBackfireFreq_ +=
                paramSmoothCoef_ * (localBackfireFrequency_ - smoothedBackfireFreq_);
        smoothedBackfireIntensity_ +=
                paramSmoothCoef_ * (localBackfireIntensity_ - smoothedBackfireIntensity_);
        smoothedBackfireTone_ += paramSmoothCoef_ * (localBackfireTone_ - smoothedBackfireTone_);

        // Auto downshift blip envelope (smooth bell pulse).
        float autoBlipEnv = 0.0f;
        if (autoBlipTimer_ > 0.0f) {
            const float norm = 1.0f - (autoBlipTimer_ / std::max(autoBlipDuration_, 0.001f));
            const float shaped = (norm < 0.30f)
                                         ? (norm / 0.30f)
                                         : (1.0f - (norm - 0.30f) / 0.70f);
            autoBlipEnv = autoBlipPeak_ * clampf(shaped, 0.0f, 1.0f);
            autoBlipTimer_ = std::max(0.0f, autoBlipTimer_ - dt);
        }

        const float effThrottle = clampf(std::max(smoothedThrottle_, autoBlipEnv), 0.0f, 1.0f);

        // ---- Control-rate physics & filter coefficient updates (every 16 samples) ----
        if (controlCounter_ <= 0) {
            controlCounter_ = kControlTickSamples;
            const bool ignitionEnabled =
                    localCfgIgnition_ && ctlIgnitionEnabled_.load(std::memory_order_relaxed);
            gear_ = clampi(ctlGear_.load(std::memory_order_relaxed), 0, kNumGears);
            updatePhysics(effThrottle, ignitionEnabled);

            // Master LP controlled by "音色厚薄" (1100 Hz thick .. 8200 Hz bright/sharp).
            const float lpHz = 1100.0f * std::pow(8200.0f / 1100.0f, smoothedToneThickness_);
            masterLpCoef_ = onePoleLpCoef(lpHz, sr);
            masterMakeupGain_ = 1.25f + (1.0f - smoothedToneThickness_) * 0.25f;

            // Backfire tone LP cutoff (420 Hz deep boom .. 1800 Hz sharp rifle crack).
            const float popLpHz = 420.0f * std::pow(1800.0f / 420.0f, smoothedBackfireTone_);
            popLpCoef_ = onePoleLpCoef(popLpHz, sr);

            // Overrun backfire triggering (completely silent when backfireEnabled is false).
            if (!localBackfireEnabled_ || smoothedBackfireIntensity_ <= 0.001f ||
                smoothedBackfireFreq_ <= 0.001f) {
                if (!localBackfireEnabled_) {
                    multiPopCount_ = 0;
                    popEnv_ = 0.0f;
                    popCrackEnv_ = 0.0f;
                    popHoldSamples_ = 0;
                }
            } else if (ignitionEnabled && !revLimitActive_ && effThrottle < 0.08f &&
                       rpm_ > 3000.0f) {
                const float prob = 0.0006f + 0.0080f * smoothedBackfireFreq_;
                const uint32_t r = nextLcg();
                if ((r & 0xFFFFu) < static_cast<uint32_t>(prob * 65536.0f)) {
                    const float intensity = smoothedBackfireIntensity_;
                    if (popEnv_ < 0.05f) popBoomPhase_ = 0.0f;
                    popEnv_ = 0.80f + 0.70f * intensity;
                    popCrackEnv_ = 0.90f + 0.60f * intensity;
                    popBoomFreqHz_ = 125.0f + 55.0f * smoothedBackfireTone_;
                    popHoldTarget_ = static_cast<int>(0.095f * sr);
                    popHoldSamples_ = popHoldTarget_;
                    const int maxPops = clampi(localBackfireMaxPops_, 1, 5);
                    if (maxPops > 1) {
                        const uint32_t roll = nextLcg() & 15u;
                        const uint32_t thresh =
                                static_cast<uint32_t>(4.0f + smoothedBackfireFreq_ * 10.0f);
                        if (roll < thresh) {
                            const int extra =
                                    1 + static_cast<int>(nextLcg() %
                                                         static_cast<uint32_t>(maxPops - 1));
                            multiPopCount_ = extra;
                            multiPopDelay_ = static_cast<int>(
                                    (0.032f + 0.022f * static_cast<float>(nextLcg() & 3u)) * sr);
                        }
                    }
                }
            }

            telemRpm_.store(rpm_, std::memory_order_relaxed);
            telemLoad_.store(effThrottle, std::memory_order_relaxed);
            telemGear_.store(gear_, std::memory_order_relaxed);
            telemRevLimit_.store(revLimitActive_ ? 1 : 0, std::memory_order_relaxed);
            telemBackfire_.store(
                    (localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.001f &&
                     (popHoldSamples_ > 0 || popEnv_ > 0.05f))
                            ? 1
                            : 0,
                    std::memory_order_relaxed);
        }
        --controlCounter_;

        const bool ignitionEnabled =
                localCfgIgnition_ && ctlIgnitionEnabled_.load(std::memory_order_relaxed);
        const bool sparkAllowed = ignitionEnabled && (!revLimitActive_ || revLimitGateOpen_);

        // Smooth spark gate & ignition on/off envelopes to eliminate digital clicks.
        const float gateTarget = sparkAllowed ? 1.0f : 0.0f;
        sparkGateSmooth_ += sparkGateSmoothCoef_ * (gateTarget - sparkGateSmooth_);
        const float ignTarget = (ignitionEnabled && rpm_ > 30.0f) ? 1.0f : 0.0f;
        ignitionMix_ += ignitionMixCoef_ * (ignTarget - ignitionMix_);

        // ---- Crank phase & ignition angle events ----
        const double prevAngle = crankAngle_;
        double curAngle = prevAngle +
                          (static_cast<double>(rpm_) / 60.0) * static_cast<double>(cycleDeg) *
                                  static_cast<double>(dt);
        if (curAngle >= static_cast<double>(cycleDeg)) {
            curAngle = std::fmod(curAngle, static_cast<double>(cycleDeg));
        }
        if (curAngle < 0.0) curAngle = 0.0;
        crankAngle_ = curAngle;

        float fired = 0.0f;
        if (localAngleCount_ > 0) {
            for (int i = 0; i < localAngleCount_; ++i) {
                float a = std::fmod(localAngles_[i], cycleDeg);
                if (a < 0.0f) a += cycleDeg;
                bool crossed;
                if (curAngle >= prevAngle) {
                    crossed = (static_cast<double>(a) > prevAngle &&
                               static_cast<double>(a) <= curAngle);
                } else {
                    crossed = (static_cast<double>(a) > prevAngle ||
                               static_cast<double>(a) <= curAngle);
                }
                if (crossed) fired += 1.0f;
            }
        }

        const float cylinders = static_cast<float>(localCylinders_);
        const float firingFreq = std::max((rpm_ / 60.0f) * cylinders * 0.5f, 4.0f);
        const float firingInterval = 1.0f / firingFreq;
        const float rpmNorm = clampf(rpm_ / 18000.0f, 0.0f, 1.0f);

        // Trigger bipolar combustion pressure impulse + physical body thump + ignition crack.
        if (fired > 0.0f && sparkAllowed) {
            const float f = std::min(fired, 2.0f);
            const float ampJitter = 0.88f + 0.24f * (static_cast<float>(nextLcg() & 0xFFu) / 255.0f);
            pulseJitterDecay_ = 0.90f + 0.20f * (static_cast<float>(nextLcg() & 0xFFu) / 255.0f);
            lastPulseAmp_ = ampJitter;

            ignitionFast_ = std::min(ignitionFast_ + 1.05f * f * ampJitter, 2.2f);
            ignitionSlow_ = std::min(ignitionSlow_ + 0.58f * f * ampJitter, 1.4f);

            // Only reset thump phase when previous cycle has decayed to avoid step-click pops.
            if (thumpEnv_ < 0.08f) {
                thumpPhase_ = 0.0f;
            }
            thumpEnv_ = std::min(thumpEnv_ + 1.0f * f * ampJitter, 1.5f);
            // Slight RPM tracking keeps high-RPM punches tight and ferocious.
            thumpFreqHz_ = (localCylinders_ == 1)
                                   ? (78.0f + 95.0f * rpmNorm)
                                   : (95.0f + 165.0f * rpmNorm);

            crackEnv_ = std::min(crackEnv_ + 1.05f * f * ampJitter, 1.8f);
            flowPulseEnv_ = std::min(flowPulseEnv_ + 0.95f * f, 1.3f);
        }

        // Dynamic pulse decay with NO 2.2 ms floor: stays razor-sharp even at 20,000 RPM!
        const float widthScale = (localCylinders_ == 1) ? 0.14f :
                                 (localCylinders_ == 2) ? 0.17f : 0.22f;
        const float fastTau = clampf(firingInterval * widthScale * pulseJitterDecay_, 0.00032f, 0.0045f);
        const float slowTau = clampf(fastTau * 2.4f, 0.00078f, 0.0110f);
        ignitionFast_ *= std::exp(-dt / fastTau);
        ignitionSlow_ *= std::exp(-dt / slowTau);

        // Bipolar zero-mean difference pulse (steep positive spike + natural negative trough).
        const float rawBipolar = ignitionFast_ - ignitionSlow_;
        ignitionSmooth_ += ignitionAttackCoef_ * (rawBipolar - ignitionSmooth_);

        // Physical body thump oscillator (pure AC, decays fast so 1-cyl keeps clean gaps).
        const float thumpTau = clampf(firingInterval * (localCylinders_ == 1 ? 0.24f : 0.34f),
                                      0.0008f, 0.0095f);
        thumpEnv_ *= std::exp(-dt / thumpTau);
        thumpPhase_ += thumpFreqHz_ * dt;
        if (thumpPhase_ >= 1.0f) thumpPhase_ -= std::floor(thumpPhase_);
        const float thumpWave = (std::sin(kTwoPi * thumpPhase_) +
                                 0.35f * std::sin(2.0f * kTwoPi * thumpPhase_)) *
                                thumpEnv_;

        // Combustion crack bandpass (~450-3200 Hz) triggered per firing.
        crackEnv_ *= crackDecay_;
        const float crackRaw = nextNoise();
        crackHpState_ = crackHpCoef_ * (crackHpState_ + crackRaw - crackHpPrevIn_);
        crackHpPrevIn_ = crackRaw;
        crackLpState_ += crackLpCoef_ * (crackHpState_ - crackLpState_);
        if (!(crackLpState_ == crackLpState_)) crackLpState_ = 0.0f;
        const float crackSig =
                crackLpState_ * crackEnv_ * (0.40f + 1.25f * smoothedCombustionCrispness_);

        // Pulse-modulated exhaust gas flow noise (gives organic breath, NOT radio static!).
        const float flowTau = clampf(firingInterval * 0.42f, 0.0012f, 0.018f);
        flowPulseEnv_ *= std::exp(-dt / flowTau);
        const float flowRaw = nextNoise();
        flowHpState_ = flowHpCoef_ * (flowHpState_ + flowRaw - flowHpPrevIn_);
        flowHpPrevIn_ = flowRaw;
        flowLpState_ += flowLpCoef_ * (flowHpState_ - flowLpState_);
        if (!(flowLpState_ == flowLpState_)) flowLpState_ = 0.0f;

        // Per-cylinder harmonic continuity: 1-cyl has ZERO continuous sine drone.
        float contScale = 1.0f;
        if (localCylinders_ == 1) contScale = 0.0f;
        else if (localCylinders_ == 2) contScale = 0.14f;
        else if (localCylinders_ == 3) contScale = 0.38f;
        else if (localCylinders_ == 4) contScale = 0.68f;
        else if (localCylinders_ == 5) contScale = 0.85f;

        firingPhase_ += firingFreq * dt;
        if (firingPhase_ >= 1.0f) firingPhase_ -= std::floor(firingPhase_);
        const float firingWave = 0.56f * std::sin(kTwoPi * firingPhase_) +
                                 0.28f * std::sin(2.0f * kTwoPi * firingPhase_) +
                                 0.16f * std::sin(3.0f * kTwoPi * firingPhase_);

        const float crankFreq = rpm_ / 60.0f;
        crankSinePhase_ += crankFreq * dt;
        if (crankSinePhase_ >= 1.0f) crankSinePhase_ -= std::floor(crankSinePhase_);
        const float crankSine = std::sin(kTwoPi * crankSinePhase_);

        subOctavePhase_ += (crankFreq * 0.5f) * dt;
        if (subOctavePhase_ >= 1.0f) subOctavePhase_ -= std::floor(subOctavePhase_);
        const float subSine = std::sin(kTwoPi * subOctavePhase_);

        const float loadScale = 0.52f + 0.48f * effThrottle;
        const float driveGain = 1.35f + 1.15f * effThrottle;
        // RPM-aware loudness compensation: monotonically fuller & louder as RPM climbs.
        const float rpmGain = 0.72f + 0.48f * rpmNorm;

        float excitation = 0.0f;
        if (ignitionMix_ > 0.0005f) {
            const float pulseDrive = fastTanh(ignitionSmooth_ * driveGain * 1.45f) * 1.10f;
            const float thumpAmt = (localCylinders_ == 1) ? 0.92f :
                                   (localCylinders_ == 2) ? 0.72f : 0.48f;
            const float bodyPunch = thumpWave * thumpAmt;

            // Keep airflow noise firmly secondary and modulated by cylinder exhaust puffs.
            const float flowFloor = (localCylinders_ <= 2) ? 0.04f : 0.14f;
            const float flowAmp = smoothedExhaustFlow_ *
                                  (0.05f + 0.13f * effThrottle) *
                                  (flowFloor + (1.0f - flowFloor) * flowPulseEnv_);
            const float flowSig = flowLpState_ * flowAmp;

            // Smooth spark gate eliminates click pops during rev-limiter fuel cut.
            const float bedAmp = (0.04f + (0.30f + 0.34f * rpmNorm) * sparkGateSmooth_) * contScale;
            const float harmonicBody = (firingWave * 0.62f +
                                        crankSine * (0.24f + 0.08f * effThrottle) +
                                        subSine * 0.14f) *
                                       bedAmp;

            excitation = ((pulseDrive + bodyPunch + crackSig * 0.68f + harmonicBody) *
                                  loadScale * rpmGain +
                          flowSig) *
                         ignitionMix_;
        }

        // First DC blocker strictly removes any residual offset before comb filtering.
        const float cleanExcitation = preExhaustDc_.process(excitation);

        // ---- Exhaust DSP ----
        const float wet = exhaust_.process(cleanExcitation);
        float preMaster = wet * exhaust_.wetMix() + cleanExcitation * exhaust_.dryMix();

        // ---- Backfire / overrun pops (concussive boom + sharp crack, bypasses comb filter) ----
        if (popHoldSamples_ > 0) --popHoldSamples_;
        if (multiPopCount_ > 0 && localBackfireEnabled_) {
            if (--multiPopDelay_ <= 0) {
                if (popEnv_ < 0.05f) popBoomPhase_ = 0.0f;
                popEnv_ = std::max(popEnv_, 0.75f + 0.65f * smoothedBackfireIntensity_);
                popCrackEnv_ = std::max(popCrackEnv_, 0.85f + 0.55f * smoothedBackfireIntensity_);
                popBoomFreqHz_ = 125.0f + 55.0f * smoothedBackfireTone_;
                popHoldSamples_ = popHoldTarget_;
                --multiPopCount_;
                multiPopDelay_ = static_cast<int>(0.036f * sr);
            }
        }
        float rawPopSignal = 0.0f;
        if (localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.001f &&
            (popEnv_ > 0.001f || popCrackEnv_ > 0.001f) && ignitionMix_ > 0.0005f) {
            // Pitch-dropping concussive low-end boom.
            popBoomFreqHz_ += (48.0f - popBoomFreqHz_) * (dt * 38.0f);
            popBoomPhase_ += popBoomFreqHz_ * dt;
            if (popBoomPhase_ >= 1.0f) popBoomPhase_ -= std::floor(popBoomPhase_);
            const float boomWave = std::sin(kTwoPi * popBoomPhase_) * popEnv_;

            // Filtered noise crack layer.
            const float popNoise = nextNoise();
            popLpState1_ += popLpCoef_ * (popNoise - popLpState1_);
            if (!(popLpState1_ == popLpState1_)) popLpState1_ = 0.0f;
            popLpState2_ += popLpCoef_ * (popLpState1_ - popLpState2_);
            if (!(popLpState2_ == popLpState2_)) popLpState2_ = 0.0f;
            const float crackBurst = popLpState2_ * popCrackEnv_ * 2.2f;

            popSmooth_ += 0.28f * (std::min(popEnv_, 1.35f) - popSmooth_);
            const float popGain = 0.30f + 1.35f * smoothedBackfireIntensity_;
            rawPopSignal =
                    fastTanh((boomWave * 1.15f + crackBurst) * 1.85f) * popGain * 0.95f *
                    ignitionMix_;
        } else {
            popSmooth_ *= popEnvDecay_;
        }
        // Subtle onset smoothing prevents harsh step clicks when backfire fires.
        popSigSmooth_ += popSigSmoothCoef_ * (rawPopSignal - popSigSmooth_);
        preMaster += popSigSmooth_;
        popEnv_ *= popEnvDecay_;
        popCrackEnv_ *= popCrackDecay_;

        // ---- Master LP + DC blocker + soft clip ----
        masterLpState_ += masterLpCoef_ * (preMaster - masterLpState_);
        if (!(masterLpState_ == masterLpState_)) masterLpState_ = 0.0f;

        const float dcBlocked = masterDc_.process(masterLpState_);
        const float mixed = fastTanh(dcBlocked * masterMakeupGain_);
        const float outSample = clampf(mixed * smoothedGain_, -1.0f, 1.0f);

        for (int32_t ch = 0; ch < channels; ++ch) {
            interleavedOut[frame * channels + ch] = outSample;
        }

        // ---- Waveform telemetry decimation ----
        decimateAccum_ += outSample;
        if (++decimateCounter_ >= decimateStride_) {
            const float avg = decimateAccum_ / static_cast<float>(decimateStride_);
            decimateAccum_ = 0.0f;
            decimateCounter_ = 0;
            const uint32_t pos = localWaveWrite_ & (kTelemetryWaveformSize - 1);
            waveRing_[pos].store(avg, std::memory_order_relaxed);
            ++localWaveWrite_;
            waveWriteCount_.store(localWaveWrite_, std::memory_order_release);
        }
    }
}

void EngineSynth::readTelemetry(float* out) const noexcept {
    if (out == nullptr) return;
    out[0] = telemRpm_.load(std::memory_order_relaxed);
    out[1] = clampf(telemLoad_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    out[2] = static_cast<float>(telemGear_.load(std::memory_order_relaxed));
    out[3] = telemRevLimit_.load(std::memory_order_relaxed) ? 1.0f : 0.0f;
    out[4] = telemBackfire_.load(std::memory_order_relaxed) ? 1.0f : 0.0f;
    out[5] = 0.0f;
    out[6] = 0.0f;
    out[7] = 0.0f;

    const uint32_t total = waveWriteCount_.load(std::memory_order_acquire);
    for (int i = 0; i < kTelemetryWaveformSize; ++i) {
        const int64_t seq = static_cast<int64_t>(total) - kTelemetryWaveformSize + i;
        float v = 0.0f;
        if (seq >= 0) {
            const uint32_t idx = static_cast<uint32_t>(seq) & (kTelemetryWaveformSize - 1);
            v = waveRing_[idx].load(std::memory_order_relaxed);
        }
        out[kTelemetryWaveformOffset + i] = v;
    }
}
```

### `app/src/main/cpp/EngineSynth.h`
```c
#pragma once

#include <atomic>
#include <cstdint>

#include "ExhaustDsp.h"

// Real-time engine sound synthesizer.
// Control thread: prepare / setConfig / setControls / readTelemetry.
// Audio thread: render (zero allocation, zero locks, zero logging).
class EngineSynth {
public:
    static constexpr int kMaxCylinders = 6;
    static constexpr int kMaxIgnitionAngles = 6;
    static constexpr int kTelemetryWaveformSize = 512;
    static constexpr int kTelemetrySize = 520;
    static constexpr int kTelemetryWaveformOffset = 8;

    EngineSynth() noexcept;

    // Control thread, before starting the audio stream. Allocates all buffers.
    void prepare(int32_t sampleRate, int32_t channelCount) noexcept;

    // Control thread (20 parameters matching NativeAudioBridge.nativeSetConfig).
    void setConfig(int cylinders, const float* ignitionAnglesDeg, int angleCount,
                   int defaultGear, bool ignitionEnabled, float redlineRpm, float idleRpm,
                   float revResponse, float engineBrakeIntensity, float revLimitFreqHz,
                   float combustionCrispness, float exhaustFlow, float toneThickness,
                   float exhaustFreqHz, float exhaustResonance, float exhaustOpenness,
                   bool backfireEnabled, float backfireFrequency,
                   float backfireIntensity, float backfireTone,
                   int backfireMaxPops) noexcept;

    // Control thread (manual blip removed; downshift auto-blip runs internally).
    void setControls(float throttle, int gear, bool ignitionEnabled,
                     float masterGain) noexcept;

    // Audio thread.
    void render(float* interleavedOut, int32_t numFrames) noexcept;

    // Control thread (lock-free snapshot).
    void readTelemetry(float* out) const noexcept;

private:
    static constexpr int kControlTickSamples = 16;
    static constexpr int kNumGears = 6;

    struct DcBlocker {
        float prevIn = 0.0f;
        float prevOut = 0.0f;
        float r = 0.996f;

        void prepare(float cutoffHz, float sampleRate) noexcept;
        void reset() noexcept {
            prevIn = 0.0f;
            prevOut = 0.0f;
        }
        inline float process(float x) noexcept {
            float y = x - prevIn + r * prevOut;
            if (!(y == y)) y = 0.0f;
            prevIn = x;
            prevOut = y;
            return y;
        }
    };

    void applyConfigIfChanged() noexcept;
    void updatePhysics(float effThrottle, bool ignitionEnabled) noexcept;
    float torqueFactor(float rpm) const noexcept;
    uint32_t nextLcg() noexcept;
    float nextNoise() noexcept;

    // ---- Atomics written by control thread ----
    std::atomic<int> cfgCylinders_{4};
    std::atomic<float> cfgIgnitionAngles_[kMaxIgnitionAngles];
    std::atomic<int> cfgAngleCount_{4};
    std::atomic<int> cfgDefaultGear_{1};
    std::atomic<bool> cfgIgnitionEnabled_{true};
    std::atomic<float> cfgRedlineRpm_{8000.0f};
    std::atomic<float> cfgIdleRpm_{1300.0f};
    std::atomic<float> cfgRevResponse_{0.45f};
    std::atomic<float> cfgEngineBrakeIntensity_{0.50f};
    std::atomic<float> cfgRevLimitFreqHz_{16.0f};
    std::atomic<float> cfgCombustionCrispness_{0.55f};
    std::atomic<float> cfgExhaustFlow_{0.45f};
    std::atomic<float> cfgToneThickness_{0.50f};
    std::atomic<float> cfgExhaustFreqHz_{110.0f};
    std::atomic<float> cfgExhaustResonance_{0.45f};
    std::atomic<float> cfgExhaustOpenness_{0.50f};
    std::atomic<bool> cfgBackfireEnabled_{true};
    std::atomic<float> cfgBackfireFrequency_{0.45f};
    std::atomic<float> cfgBackfireIntensity_{0.40f};
    std::atomic<float> cfgBackfireTone_{0.45f};
    std::atomic<int> cfgBackfireMaxPops_{3};
    std::atomic<uint32_t> configVersion_{0};

    std::atomic<float> ctlThrottle_{0.0f};
    std::atomic<int> ctlGear_{1};
    std::atomic<bool> ctlIgnitionEnabled_{true};
    std::atomic<float> ctlMasterGain_{0.85f};

    // Telemetry snapshot atomics.
    std::atomic<float> telemRpm_{0.0f};
    std::atomic<float> telemLoad_{0.0f};
    std::atomic<int> telemGear_{1};
    std::atomic<int> telemRevLimit_{0};
    std::atomic<int> telemBackfire_{0};

    // Lock-free decimated waveform ring.
    std::atomic<float> waveRing_[kTelemetryWaveformSize];
    std::atomic<uint32_t> waveWriteCount_{0};

    // ---- Audio-thread-only state ----
    int32_t sampleRate_ = 48000;
    int32_t channelCount_ = 2;
    bool prepared_ = false;

    ExhaustDsp exhaust_;
    DcBlocker preExhaustDc_;
    DcBlocker masterDc_;

    uint32_t lastConfigVersion_ = 0xFFFFFFFFu;
    int localCylinders_ = 4;
    float localAngles_[kMaxIgnitionAngles] = {};
    int localAngleCount_ = 0;
    int localDefaultGear_ = 1;
    bool localCfgIgnition_ = true;
    float localRedlineRpm_ = 8000.0f;
    float localIdleRpm_ = 1300.0f;
    float localRevResponse_ = 0.45f;
    float localEngineBrakeIntensity_ = 0.50f;
    float localRevLimitFreqHz_ = 16.0f;
    float localCombustionCrispness_ = 0.55f;
    float localExhaustFlow_ = 0.45f;
    float localToneThickness_ = 0.50f;
    float localExhaustFreqHz_ = 110.0f;
    float localExhaustResonance_ = 0.45f;
    float localExhaustOpenness_ = 0.50f;
    bool localBackfireEnabled_ = true;
    float localBackfireFrequency_ = 0.45f;
    float localBackfireIntensity_ = 0.40f;
    float localBackfireTone_ = 0.45f;
    int localBackfireMaxPops_ = 3;

    // Smoothed control & tuning values.
    float throttleTarget_ = 0.0f;
    float masterGainTarget_ = 0.85f;
    float smoothedThrottle_ = 0.0f;
    float smoothedGain_ = 0.85f;
    float smoothedRevResponse_ = 0.45f;
    float smoothedEngineBrake_ = 0.50f;
    float smoothedRevLimitFreqHz_ = 16.0f;
    float smoothedCombustionCrispness_ = 0.55f;
    float smoothedExhaustFlow_ = 0.45f;
    float smoothedToneThickness_ = 0.50f;
    float smoothedBackfireFreq_ = 0.45f;
    float smoothedBackfireIntensity_ = 0.40f;
    float smoothedBackfireTone_ = 0.45f;
    float throttleSmoothCoef_ = 0.001f;
    float gainSmoothCoef_ = 0.001f;
    float paramSmoothCoef_ = 0.001f;

    // Anti-pop transition smoothers.
    float sparkGateSmooth_ = 1.0f;
    float sparkGateSmoothCoef_ = 0.02f;
    float ignitionMix_ = 1.0f;
    float ignitionMixCoef_ = 0.005f;
    float popSigSmooth_ = 0.0f;
    float popSigSmoothCoef_ = 0.05f;

    // Physics & auto downshift blip.
    float rpm_ = 1300.0f;
    float speedMps_ = 0.0f;
    int gear_ = 1;
    int prevGear_ = 1;
    float shiftBlendTimer_ = 0.0f;
    bool clutchLocked_ = false;
    float autoBlipTimer_ = 0.0f;
    float autoBlipDuration_ = 0.12f;
    float autoBlipPeak_ = 0.28f;

    // Periodic rev limiter gate ("da-da-da" fuel cut).
    bool revLimitActive_ = false;
    bool revLimitGateOpen_ = true;
    bool prevRevLimitGateOpen_ = true;
    float revLimitPhase_ = 0.0f;
    int controlCounter_ = 0;

    // Crank / bipolar multi-layer combustion excitation.
    double crankAngle_ = 0.0;
    float ignitionFast_ = 0.0f;
    float ignitionSlow_ = 0.0f;
    float ignitionSmooth_ = 0.0f;
    float ignitionAttackCoef_ = 0.08f;
    float pulseJitterDecay_ = 1.0f;
    float lastPulseAmp_ = 1.0f;

    // Low-mid physical cylinder thump oscillator (re-triggered on every spark).
    float thumpPhase_ = 0.0f;
    float thumpEnv_ = 0.0f;
    float thumpFreqHz_ = 115.0f;

    // Combustion crack transient (bandpass noise burst per spark).
    float crackEnv_ = 0.0f;
    float crackDecay_ = 0.99f;
    float crackHpPrevIn_ = 0.0f;
    float crackHpState_ = 0.0f;
    float crackHpCoef_ = 0.93f;
    float crackLpState_ = 0.0f;
    float crackLpCoef_ = 0.35f;

    // Pulse-modulated exhaust gas flow noise (prevents steady radio-static hiss).
    float flowHpPrevIn_ = 0.0f;
    float flowHpState_ = 0.0f;
    float flowHpCoef_ = 0.92f;
    float flowLpState_ = 0.0f;
    float flowLpCoef_ = 0.28f;
    float flowPulseEnv_ = 0.0f;

    // Harmonic oscillators (scaled down strongly on 1-2 cyl).
    float firingPhase_ = 0.0f;
    float crankSinePhase_ = 0.0f;
    float subOctavePhase_ = 0.0f;

    // Backfire / overrun pops (concussive boom + crack; bypasses comb filter).
    float popEnv_ = 0.0f;
    float popEnvDecay_ = 0.997f;
    float popCrackEnv_ = 0.0f;
    float popCrackDecay_ = 0.990f;
    float popBoomPhase_ = 0.0f;
    float popBoomFreqHz_ = 135.0f;
    float popLpState1_ = 0.0f;
    float popLpState2_ = 0.0f;
    float popLpCoef_ = 0.08f;
    float popSmooth_ = 0.0f;
    int popHoldSamples_ = 0;
    int popHoldTarget_ = 0;
    int multiPopDelay_ = 0;
    int multiPopCount_ = 0;

    uint32_t lcgState_ = 0x12345678u;
    float masterLpState_ = 0.0f;
    float masterLpCoef_ = 0.35f;
    float masterMakeupGain_ = 1.45f;

    // Telemetry waveform decimation.
    int32_t decimateStride_ = 6;
    int32_t decimateCounter_ = 0;
    float decimateAccum_ = 0.0f;
    uint32_t localWaveWrite_ = 0;
};
```

### `app/src/main/cpp/ExhaustDsp.cpp`
```cpp
#include "ExhaustDsp.h"

#include <algorithm>
#include <cmath>

namespace {
    // Second comb is detuned slightly to create a broader exhaust resonance.
    constexpr float kCombDetune = 1.31f;
    constexpr int32_t kMaxDelaySamples = 16384;
    constexpr int32_t kMinDelaySamples = 8;
    constexpr float kMaxFeedback = 0.89f;

    inline float clampf(float v, float lo, float hi) noexcept {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    inline int clampi(int v, int lo, int hi) noexcept {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    inline float onePoleCoef(float hz, float sr) noexcept {
        if (hz <= 0.0f || sr <= 0.0f) return 0.0f;
        float a = 1.0f - std::exp(-6.2831853f * hz / sr);
        return clampf(a, 0.0f, 1.0f);
    }
}  // namespace

void ExhaustDsp::prepare(int32_t sampleRate) noexcept {
    sampleRate_ = sampleRate > 0 ? sampleRate : 48000;

    // Lowest selectable pipe resonance is 55 Hz (period ~0.0182 s); keep generous room
    // for low-frequency delay lines even at high native sample rates.
    const float seconds = std::max(0.06f, 4.0f / 45.0f);
    int32_t size = static_cast<int32_t>(seconds * static_cast<float>(sampleRate_)) + 4;
    size = std::min(std::max(size, 256), kMaxDelaySamples);
    bufSize_ = size;

    for (int c = 0; c < kNumCombs; ++c) {
        combs_[c].buffer.assign(static_cast<size_t>(bufSize_), 0.0f);
        combs_[c].writeIdx = 0;
        combs_[c].lpState = 0.0f;
        combs_[c].delaySamples = kMinDelaySamples;
    }

    // Smoothing (~25 ms time constant) for continuous parameter changes.
    smoothCoef_ = 1.0f - std::exp(-1.0f / (0.025f * static_cast<float>(sampleRate_)));
    smoothCoef_ = clampf(smoothCoef_, 0.0f, 1.0f);
    outLpState_ = 0.0f;
    currentFreqHz_ = -1.0f;
    updated_ = false;

    setParams(110.0f, 0.45f, 0.50f, 4);
}

void ExhaustDsp::setParams(float freqHz, float resonance, float openness, int cylinders) noexcept {
    const float f = clampf(freqHz, 55.0f, 200.0f);
    const float r = clampf(resonance, 0.0f, 1.0f);
    const float o = clampf(openness, 0.0f, 1.0f);
    const int cyl = clampi(cylinders, 1, 6);
    const float sr = static_cast<float>(sampleRate_);

    // Strongly suppress comb ringing on 1-2 cylinder engines so inter-firing gaps stay
    // crisp and distinct instead of smearing into a multi-cylinder hum at high RPM.
    float cylFbScale = 1.0f;
    float cylWetScale = 1.0f;
    float cylDryBoost = 0.0f;
    if (cyl == 1) {
        cylFbScale = 0.16f;
        cylWetScale = 0.28f;
        cylDryBoost = 0.46f;
    } else if (cyl == 2) {
        cylFbScale = 0.42f;
        cylWetScale = 0.56f;
        cylDryBoost = 0.24f;
    } else if (cyl == 3) {
        cylFbScale = 0.72f;
        cylWetScale = 0.80f;
        cylDryBoost = 0.10f;
    }

    // Resonance maps to feedback (hard-capped at 0.89f to avoid self-oscillation howling).
    const float baseFb = 0.04f + r * 0.85f;
    targetFreq_ = f;
    targetFeedback_ = clampf(baseFb * cylFbScale, 0.0f, kMaxFeedback);

    // Openness maps logarithmically to loop & output low-pass cutoff frequencies.
    const float loopLpHz = 550.0f * std::pow(5600.0f / 550.0f, o);
    const float outLpHz = 700.0f * std::pow(5200.0f / 700.0f, o);
    targetDampCoef_ = std::max(onePoleCoef(loopLpHz, sr), 0.015f);
    targetOutLpCoef_ = std::max(onePoleCoef(outLpHz, sr), 0.015f);

    targetGain_ = 0.80f + o * 0.40f;
    targetWetMix_ = clampf((0.42f + r * 0.50f) * cylWetScale, 0.10f, 0.95f);
    targetDryMix_ = clampf((0.52f - r * 0.24f) + cylDryBoost, 0.18f, 0.88f);

    if (!updated_) {
        feedback_ = targetFeedback_;
        dampCoef_ = targetDampCoef_;
        outLpCoef_ = targetOutLpCoef_;
        gain_ = targetGain_;
        dryMix_ = targetDryMix_;
        wetMix_ = targetWetMix_;
        updated_ = true;
    }

    if (currentFreqHz_ < 0.0f || std::fabs(f - currentFreqHz_) > 0.25f) {
        currentFreqHz_ = f;
        applyDelayLengths();
    }
}

void ExhaustDsp::applyDelayLengths() noexcept {
    if (bufSize_ <= 0) return;
    const float sr = static_cast<float>(sampleRate_);
    const float baseDelay = sr / std::max(targetFreq_, 20.0f);
    const int32_t maxDelay = bufSize_ - 2;
    for (int c = 0; c < kNumCombs; ++c) {
        const float mul = (c == 0) ? 1.0f : kCombDetune;
        int32_t d = static_cast<int32_t>(baseDelay * mul);
        d = std::min(std::max(d, kMinDelaySamples), maxDelay);
        combs_[c].delaySamples = d;
    }
}

float ExhaustDsp::process(float in) noexcept {
    if (bufSize_ <= 0) return 0.0f;

    feedback_ += smoothCoef_ * (targetFeedback_ - feedback_);
    dampCoef_ += smoothCoef_ * (targetDampCoef_ - dampCoef_);
    outLpCoef_ += smoothCoef_ * (targetOutLpCoef_ - outLpCoef_);
    gain_ += smoothCoef_ * (targetGain_ - gain_);
    dryMix_ += smoothCoef_ * (targetDryMix_ - dryMix_);
    wetMix_ += smoothCoef_ * (targetWetMix_ - wetMix_);

    const float fb = clampf(feedback_, 0.0f, kMaxFeedback);
    const float dc = clampf(dampCoef_, 0.001f, 1.0f);
    const float oc = clampf(outLpCoef_, 0.001f, 1.0f);
    const float g = clampf(gain_, 0.0f, 2.0f);

    const float input = fastTanh(in * 0.5f) * 2.0f;
    float sum = 0.0f;

    for (int c = 0; c < kNumCombs; ++c) {
        Comb& comb = combs_[c];
        int32_t readIdx = comb.writeIdx - comb.delaySamples;
        if (readIdx < 0) readIdx += bufSize_;
        if (readIdx >= bufSize_) readIdx -= bufSize_;

        const float delayed = comb.buffer[static_cast<size_t>(readIdx)];
        comb.lpState += dc * (delayed - comb.lpState);
        if (!(comb.lpState == comb.lpState)) comb.lpState = 0.0f;  // NaN guard

        const float writeVal = fastTanh(input * 0.5f + fb * comb.lpState);
        comb.buffer[static_cast<size_t>(comb.writeIdx)] = writeVal;
        comb.writeIdx = (comb.writeIdx + 1 >= bufSize_) ? 0 : (comb.writeIdx + 1);

        sum += delayed;
    }

    const float rawWet = (sum * 0.5f) * g;
    outLpState_ += oc * (rawWet - outLpState_);
    if (!(outLpState_ == outLpState_)) outLpState_ = 0.0f;

    return fastTanh(outLpState_);
}

void ExhaustDsp::reset() noexcept {
    for (int c = 0; c < kNumCombs; ++c) {
        Comb& comb = combs_[c];
        std::fill(comb.buffer.begin(), comb.buffer.end(), 0.0f);
        comb.writeIdx = 0;
        comb.lpState = 0.0f;
    }
    feedback_ = targetFeedback_;
    dampCoef_ = targetDampCoef_;
    outLpCoef_ = targetOutLpCoef_;
    gain_ = targetGain_;
    dryMix_ = targetDryMix_;
    wetMix_ = targetWetMix_;
    outLpState_ = 0.0f;
    currentFreqHz_ = -1.0f;
    updated_ = false;
}

```

### `app/src/main/cpp/ExhaustDsp.h`
```c
#pragma once

#include <cstdint>
#include <vector>

// Fast, bounded soft-clip approximation. Input clamped to avoid blow-up.
inline float fastTanh(float x) noexcept {
    if (x > 3.0f) x = 3.0f;
    else if (x < -3.0f) x = -3.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// Parallel feedback comb exhaust resonator driven by continuous parameters.
// All delay buffers are allocated in prepare(); process() is allocation-free,
// lock-free and bounded.
class ExhaustDsp {
public:
    static constexpr int kNumCombs = 2;

    ExhaustDsp() = default;

    // Control thread, before stream starts. Allocates delay lines.
    void prepare(int32_t sampleRate) noexcept;

    // Audio-thread safe (no allocation).
    // freqHz: 55..200 Hz (pipe diameter / fundamental resonance)
    // resonance: 0..1 (comb feedback / hollow pipe amount, hard-capped at 0.89)
    // openness: 0..1 (loop & output LP brightness / straight-through feel)
    // cylinders: 1..6 (reduces ringing on 1-2 cyl so inter-pulse gaps stay clean)
    void setParams(float freqHz, float resonance, float openness, int cylinders) noexcept;

    // Audio thread: one mono sample in, resonant soft-clipped exhaust out.
    float process(float in) noexcept;

    void reset() noexcept;

    float dryMix() const noexcept { return dryMix_; }
    float wetMix() const noexcept { return wetMix_; }

private:
    struct Comb {
        std::vector<float> buffer;
        int32_t writeIdx = 0;
        int32_t delaySamples = 1;
        float lpState = 0.0f;
    };

    int32_t sampleRate_ = 48000;
    int32_t bufSize_ = 0;
    Comb combs_[kNumCombs];

    float currentFreqHz_ = -1.0f;

    // Targets set by setParams() (audio thread).
    float targetFreq_ = 110.0f;
    float targetFeedback_ = 0.35f;
    float targetDampCoef_ = 0.12f;
    float targetOutLpCoef_ = 0.14f;
    float targetGain_ = 0.95f;
    float targetDryMix_ = 0.25f;
    float targetWetMix_ = 0.78f;

    // Smoothed values used by process().
    float feedback_ = 0.35f;
    float dampCoef_ = 0.12f;
    float outLpCoef_ = 0.14f;
    float gain_ = 0.95f;
    float dryMix_ = 0.25f;
    float wetMix_ = 0.78f;
    float outLpState_ = 0.0f;
    float smoothCoef_ = 0.005f;
    bool updated_ = false;

    void applyDelayLengths() noexcept;
};

```

### `app/src/main/cpp/OboePlayer.cpp`
```cpp
#include "OboePlayer.h"

#include <android/log.h>

namespace {
constexpr const char* kLogTag = "OboePlayer";
}

OboePlayer::~OboePlayer() {
    close();
}

bool OboePlayer::openStreamLocked() {
    oboe::AudioStreamBuilder builder;
    builder.setDirection(oboe::Direction::Output);
    builder.setPerformanceMode(oboe::PerformanceMode::LowLatency);
    builder.setFormat(oboe::AudioFormat::Float);
    builder.setChannelCount(2);
    builder.setUsage(oboe::Usage::Game);
    builder.setContentType(oboe::ContentType::Music);
    builder.setDataCallback(this);
    builder.setErrorCallback(this);

    std::shared_ptr<oboe::AudioStream> stream;
    const oboe::Result openResult = builder.openStream(stream);
    if (openResult != oboe::Result::OK || !stream) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "openStream failed: %d", static_cast<int>(openResult));
        return false;
    }

    // Always query the real device parameters; never assume 44.1/48 kHz.
    int32_t sampleRate = stream->getSampleRate();
    int32_t channelCount = stream->getChannelCount();
    if (sampleRate <= 0) sampleRate = 48000;
    if (channelCount <= 0) channelCount = 2;

    stream_ = stream;

    // Allocate DSP buffers before the stream starts (control thread only).
    if (synth_ != nullptr) {
        synth_->prepare(sampleRate, channelCount);
    }

    // Triple-buffer burst sizing reduces occasional xrun clicks/pops on real Android devices
    // while keeping low latency (typically ~12-16 ms).
    const int32_t framesPerBurst = stream->getFramesPerBurst();
    if (framesPerBurst > 0) {
        const int32_t target = framesPerBurst * 3;
        const oboe::Result sizeResult = stream->setBufferSizeInFrames(target);
        if (sizeResult != oboe::Result::OK) {
            __android_log_print(ANDROID_LOG_WARN, kLogTag,
                                "setBufferSizeInFrames failed: %d",
                                static_cast<int>(sizeResult));
        }
    }
    return true;
}

bool OboePlayer::start(EngineSynth* synth) {
    std::lock_guard<std::mutex> lock(controlMutex_);
    if (synth == nullptr) return false;
    synth_ = synth;

    if (stream_) {
        const oboe::StreamState state = stream_->getState();
        if (state == oboe::StreamState::Closed || state == oboe::StreamState::Disconnected) {
            stream_.reset();
        }
    }

    if (!stream_) {
        if (!openStreamLocked()) {
            running_.store(false, std::memory_order_release);
            return false;
        }
    }

    const oboe::StreamState state = stream_->getState();
    if (state == oboe::StreamState::Started) {
        running_.store(true, std::memory_order_release);
        return true;
    }

    const oboe::Result startResult = stream_->requestStart();
    if (startResult != oboe::Result::OK) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "requestStart failed: %d", static_cast<int>(startResult));
        stream_->close();
        stream_.reset();
        running_.store(false, std::memory_order_release);
        return false;
    }

    running_.store(true, std::memory_order_release);
    return true;
}

void OboePlayer::stop() {
    std::lock_guard<std::mutex> lock(controlMutex_);
    if (stream_) {
        const oboe::StreamState state = stream_->getState();
        if (state == oboe::StreamState::Started || state == oboe::StreamState::Starting ||
            state == oboe::StreamState::Pausing || state == oboe::StreamState::Paused) {
            const oboe::Result stopResult = stream_->requestStop();
            if (stopResult != oboe::Result::OK) {
                __android_log_print(ANDROID_LOG_WARN, kLogTag,
                                    "requestStop failed: %d", static_cast<int>(stopResult));
            }
        }
        const oboe::StreamState after = stream_->getState();
        if (after == oboe::StreamState::Closed || after == oboe::StreamState::Disconnected) {
            stream_.reset();
        }
    }
    running_.store(false, std::memory_order_release);
}

void OboePlayer::close() {
    std::lock_guard<std::mutex> lock(controlMutex_);
    running_.store(false, std::memory_order_release);
    if (stream_) {
        const oboe::StreamState state = stream_->getState();
        if (state == oboe::StreamState::Started || state == oboe::StreamState::Starting ||
            state == oboe::StreamState::Pausing || state == oboe::StreamState::Paused) {
            stream_->requestStop();
        }
        stream_->close();
        stream_.reset();
    }
}

oboe::DataCallbackResult OboePlayer::onAudioReady(oboe::AudioStream* oboeStream, void* audioData,
                                                  int32_t numFrames) {
    if (synth_ == nullptr || audioData == nullptr || numFrames <= 0) {
        return oboe::DataCallbackResult::Stop;
    }
    if (oboeStream == nullptr || oboeStream->getFormat() != oboe::AudioFormat::Float) {
        return oboe::DataCallbackResult::Stop;
    }
    auto* out = static_cast<float*>(audioData);
    synth_->render(out, numFrames);
    return oboe::DataCallbackResult::Continue;
}

void OboePlayer::onErrorAfterClose(oboe::AudioStream* oboeStream, oboe::Result error) {
    (void) oboeStream;
    (void) error;
    // Do not block or log here. A subsequent start() sees the Closed stream
    // state and reopens it.
    running_.store(false, std::memory_order_release);
}
```

### `app/src/main/cpp/OboePlayer.h`
```c
#pragma once

#include <atomic>
#include <memory>
#include <mutex>

#include <oboe/Oboe.h>

#include "EngineSynth.h"

// Owns the Oboe output stream and forwards the real-time data callback into
// EngineSynth::render(). All stream lifecycle operations happen on the control
// thread under controlMutex_; the audio callback performs no locking,
// allocation, or logging.
class OboePlayer : public oboe::AudioStreamDataCallback,
                   public oboe::AudioStreamErrorCallback {
public:
    OboePlayer() = default;
    ~OboePlayer() override;

    OboePlayer(const OboePlayer&) = delete;
    OboePlayer& operator=(const OboePlayer&) = delete;

    // Control thread. Opens (if needed), prepares the synth, and starts playback.
    // Safe to call when already running.
    bool start(EngineSynth* synth);

    // Control thread. Stops playback but keeps the stream open for fast resume.
    void stop();

    // Control thread. Stops, closes and releases the stream.
    void close();

    bool isRunning() const noexcept { return running_.load(std::memory_order_acquire); }

    // oboe::AudioStreamDataCallback (audio thread).
    oboe::DataCallbackResult onAudioReady(oboe::AudioStream* oboeStream, void* audioData,
                                          int32_t numFrames) override;

    // oboe::AudioStreamErrorCallback (Oboe error thread; must not block).
    void onErrorAfterClose(oboe::AudioStream* oboeStream, oboe::Result error) override;

private:
    bool openStreamLocked();

    std::mutex controlMutex_;
    std::shared_ptr<oboe::AudioStream> stream_;
    EngineSynth* synth_ = nullptr;
    std::atomic<bool> running_{false};
};

```

### `app/src/main/cpp/jni_bridge.cpp`
```cpp
#include <jni.h>

#include <cstdint>
#include <new>

#include "EngineSynth.h"
#include "OboePlayer.h"

namespace {
struct NativeEngine {
    EngineSynth synth;
    OboePlayer player;
};

inline NativeEngine* engineFromHandle(jlong handle) noexcept {
    return reinterpret_cast<NativeEngine*>(static_cast<intptr_t>(handle));
}
}  // namespace

extern "C" {

JNIEXPORT jlong JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeCreate(JNIEnv*, jobject) {
    NativeEngine* engine = new (std::nothrow) NativeEngine();
    return reinterpret_cast<jlong>(engine);
}

JNIEXPORT void JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeDestroy(JNIEnv*, jobject,
                                                                         jlong handle) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return;
    engine->player.close();
    delete engine;
}

JNIEXPORT jboolean JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeStart(JNIEnv*, jobject,
                                                                       jlong handle) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return JNI_FALSE;
    return engine->player.start(&engine->synth) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeStop(JNIEnv*, jobject,
                                                                      jlong handle) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return;
    engine->player.stop();
}

JNIEXPORT void JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeSetConfig(
        JNIEnv* env, jobject, jlong handle, jint cylinders, jfloatArray ignitionAngles,
        jint defaultGear, jboolean ignitionEnabled, jfloat redlineRpm, jfloat idleRpm,
        jfloat revResponse, jfloat engineBrakeIntensity, jfloat revLimitFreqHz,
        jfloat combustionCrispness, jfloat exhaustFlow, jfloat toneThickness,
        jfloat exhaustFreqHz, jfloat exhaustResonance, jfloat exhaustOpenness,
        jboolean backfireEnabled, jfloat backfireFrequency, jfloat backfireIntensity,
        jfloat backfireTone, jint backfireMaxPops) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return;

    float angles[EngineSynth::kMaxIgnitionAngles] = {};
    int angleCount = 0;
    if (ignitionAngles != nullptr && env != nullptr) {
        const jsize len = env->GetArrayLength(ignitionAngles);
        angleCount = static_cast<int>(len);
        if (angleCount > EngineSynth::kMaxIgnitionAngles) {
            angleCount = EngineSynth::kMaxIgnitionAngles;
        }
        if (angleCount < 0) angleCount = 0;
        if (angleCount > 0) {
            env->GetFloatArrayRegion(ignitionAngles, 0, angleCount, angles);
        }
    }

    engine->synth.setConfig(
            static_cast<int>(cylinders), angles, angleCount,
            static_cast<int>(defaultGear), ignitionEnabled != JNI_FALSE,
            static_cast<float>(redlineRpm), static_cast<float>(idleRpm),
            static_cast<float>(revResponse), static_cast<float>(engineBrakeIntensity),
            static_cast<float>(revLimitFreqHz), static_cast<float>(combustionCrispness),
            static_cast<float>(exhaustFlow), static_cast<float>(toneThickness),
            static_cast<float>(exhaustFreqHz), static_cast<float>(exhaustResonance),
            static_cast<float>(exhaustOpenness), backfireEnabled != JNI_FALSE,
            static_cast<float>(backfireFrequency), static_cast<float>(backfireIntensity),
            static_cast<float>(backfireTone), static_cast<int>(backfireMaxPops));
}

JNIEXPORT void JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeSetControls(
        JNIEnv*, jobject, jlong handle, jfloat throttle, jint gear, jboolean ignitionEnabled,
        jfloat masterGain) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return;
    engine->synth.setControls(static_cast<float>(throttle), static_cast<int>(gear),
                              ignitionEnabled != JNI_FALSE, static_cast<float>(masterGain));
}

JNIEXPORT void JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeReadTelemetry(
        JNIEnv* env, jobject, jlong handle, jfloatArray out) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr || env == nullptr || out == nullptr) return;
    if (env->GetArrayLength(out) < EngineSynth::kTelemetrySize) return;

    float tmp[EngineSynth::kTelemetrySize] = {};
    engine->synth.readTelemetry(tmp);
    env->SetFloatArrayRegion(out, 0, EngineSynth::kTelemetrySize, tmp);
}

JNIEXPORT jboolean JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeIsRunning(JNIEnv*, jobject,
                                                                           jlong handle) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return JNI_FALSE;
    return engine->player.isRunning() ? JNI_TRUE : JNI_FALSE;
}

}  // extern "C"
```

### `app/src/main/java/com/example/engine_note_sim/EngineViewModel.kt`
```kotlin
package com.example.engine_note_sim

import android.app.Application
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.DefaultLifecycleObserver
import androidx.lifecycle.LifecycleOwner
import com.example.engine_note_sim.audio.NativeAudioBridge
import com.example.engine_note_sim.audio.TelemetryBuffer
import com.example.engine_note_sim.model.EngineConfig
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

class EngineViewModel(application: Application) : AndroidViewModel(application), DefaultLifecycleObserver {

    private val handle: Long = NativeAudioBridge.nativeCreate()

    private val _config = MutableStateFlow(EngineConfig())
    val config: StateFlow<EngineConfig> = _config.asStateFlow()

    private val _gear = MutableStateFlow(EngineConfig().defaultGear)
    val gear: StateFlow<Int> = _gear.asStateFlow()

    val telemetry = TelemetryBuffer()

    private var _throttle by mutableFloatStateOf(0f)
    val throttle: Float get() = _throttle

    private var inForeground = false
    private var hasAudioFocus = false
    private var noisyMuted = false

    private val audioManager = application.getSystemService(Context.AUDIO_SERVICE) as AudioManager

    private val audioAttributes = AudioAttributes.Builder()
        .setUsage(AudioAttributes.USAGE_GAME)
        .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
        .build()

    private val audioFocusRequest: AudioFocusRequest = AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
        .setAudioAttributes(audioAttributes)
        .setAcceptsDelayedFocusGain(false)
        .setWillPauseWhenDucked(false)
        .setOnAudioFocusChangeListener { focusChange ->
            when (focusChange) {
                AudioManager.AUDIOFOCUS_GAIN -> {
                    hasAudioFocus = true
                    noisyMuted = false
                    resumeIfAllowed()
                }
                AudioManager.AUDIOFOCUS_LOSS -> {
                    hasAudioFocus = false
                    suspendAudio()
                }
                AudioManager.AUDIOFOCUS_LOSS_TRANSIENT,
                AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK -> {
                    suspendAudio()
                }
                else -> {
                    suspendAudio()
                }
            }
        }
        .build()

    private var audioFocusRequested = false

    private val noisyReceiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context?, intent: Intent?) {
            if (intent?.action == AudioManager.ACTION_AUDIO_BECOMING_NOISY) {
                noisyMuted = true
                suspendAudio()
            }
        }
    }

    init {
        pushConfig(_config.value)
        pushControls(0f)

        application.registerReceiver(
            noisyReceiver,
            IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY),
            Context.RECEIVER_NOT_EXPORTED
        )
    }

    private fun pushConfig(config: EngineConfig) {
        if (handle == 0L) return
        NativeAudioBridge.nativeSetConfig(
            handle,
            config.cylinders,
            config.ignitionAngles,
            config.defaultGear,
            config.ignitionEnabled,
            config.redlineRpm,
            config.idleRpm,
            config.revResponse,
            config.engineBrakeIntensity,
            config.revLimitFreqHz,
            config.combustionCrispness,
            config.exhaustFlow,
            config.toneThickness,
            config.exhaustFreqHz,
            config.exhaustResonance,
            config.exhaustOpenness,
            config.backfireEnabled,
            config.backfireFrequency,
            config.backfireIntensity,
            config.backfireTone,
            config.backfireMaxPops,
        )
    }

    private fun pushControls(masterGain: Float) {
        if (handle == 0L) return
        NativeAudioBridge.nativeSetControls(
            handle,
            _throttle,
            _gear.value,
            _config.value.ignitionEnabled,
            masterGain,
        )
    }

    private fun currentGain(): Float {
        return if (inForeground && hasAudioFocus && !noisyMuted) ACTIVE_GAIN else 0f
    }

    private fun suspendAudio() {
        pushControls(0f)
        if (handle != 0L) {
            NativeAudioBridge.nativeStop(handle)
        }
    }

    private fun resumeIfAllowed() {
        if (!inForeground || !hasAudioFocus || noisyMuted) return
        pushControls(ACTIVE_GAIN)
        if (handle != 0L) {
            NativeAudioBridge.nativeStart(handle)
        }
    }

    fun updateConfig(transform: (EngineConfig) -> EngineConfig) {
        val old = _config.value
        val rawUpdated = transform(old)
        val safeCylinders = rawUpdated.cylinders.coerceIn(
            EngineConfig.MIN_CYLINDERS,
            EngineConfig.MAX_CYLINDERS
        )
        val validPresets = EngineConfig.crankPresetsFor(safeCylinders)
        val safePresetId = if (validPresets.any { it.id == rawUpdated.crankPresetId }) {
            rawUpdated.crankPresetId
        } else {
            validPresets.first().id
        }

        val updated = rawUpdated.copy(
            cylinders = safeCylinders,
            crankPresetId = safePresetId,
            defaultGear = rawUpdated.defaultGear.coerceIn(EngineConfig.MIN_GEAR, EngineConfig.MAX_GEAR),
            redlineRpm = rawUpdated.redlineRpm.coerceIn(EngineConfig.MIN_REDLINE_RPM, EngineConfig.MAX_REDLINE_RPM),
            idleRpm = rawUpdated.idleRpm.coerceIn(EngineConfig.MIN_IDLE_RPM, EngineConfig.MAX_IDLE_RPM),
            revResponse = rawUpdated.revResponse.coerceIn(0f, 1f),
            engineBrakeIntensity = rawUpdated.engineBrakeIntensity.coerceIn(0f, 1f),
            revLimitFreqHz = rawUpdated.revLimitFreqHz.coerceIn(
                EngineConfig.MIN_REV_LIMIT_FREQ_HZ,
                EngineConfig.MAX_REV_LIMIT_FREQ_HZ
            ),
            combustionCrispness = rawUpdated.combustionCrispness.coerceIn(0f, 1f),
            exhaustFlow = rawUpdated.exhaustFlow.coerceIn(0f, 1f),
            toneThickness = rawUpdated.toneThickness.coerceIn(0f, 1f),
            exhaustFreqHz = rawUpdated.exhaustFreqHz.coerceIn(
                EngineConfig.MIN_EXHAUST_FREQ_HZ,
                EngineConfig.MAX_EXHAUST_FREQ_HZ
            ),
            exhaustResonance = rawUpdated.exhaustResonance.coerceIn(0f, 1f),
            exhaustOpenness = rawUpdated.exhaustOpenness.coerceIn(0f, 1f),
            backfireFrequency = rawUpdated.backfireFrequency.coerceIn(0f, 1f),
            backfireIntensity = rawUpdated.backfireIntensity.coerceIn(0f, 1f),
            backfireTone = rawUpdated.backfireTone.coerceIn(0f, 1f),
            backfireMaxPops = rawUpdated.backfireMaxPops.coerceIn(
                EngineConfig.MIN_BACKFIRE_MAX_POPS,
                EngineConfig.MAX_BACKFIRE_MAX_POPS
            ),
        )

        if (updated == old) return

        _config.value = updated
        if (updated.defaultGear != old.defaultGear) {
            _gear.value = updated.defaultGear
        }

        pushConfig(updated)
        pushControls(currentGain())
    }

    fun shiftUp() {
        val newGear = (_gear.value + 1).coerceIn(EngineConfig.MIN_GEAR, EngineConfig.MAX_GEAR)
        if (newGear != _gear.value) {
            _gear.value = newGear
            pushControls(currentGain())
        }
    }

    fun shiftDown() {
        val newGear = (_gear.value - 1).coerceIn(EngineConfig.MIN_GEAR, EngineConfig.MAX_GEAR)
        if (newGear != _gear.value) {
            _gear.value = newGear
            pushControls(currentGain())
        }
    }

    fun setThrottle(value: Float) {
        _throttle = value.coerceIn(0f, 1f)
        pushControls(currentGain())
    }

    fun refreshTelemetry() {
        telemetry.refresh(handle)
    }

    override fun onStart(owner: LifecycleOwner) {
        super.onStart(owner)
        inForeground = true
        noisyMuted = false

        val result = audioManager.requestAudioFocus(audioFocusRequest)
        audioFocusRequested = true
        if (result == AudioManager.AUDIOFOCUS_REQUEST_GRANTED) {
            hasAudioFocus = true
            resumeIfAllowed()
        } else {
            hasAudioFocus = false
        }
    }

    override fun onStop(owner: LifecycleOwner) {
        super.onStop(owner)
        inForeground = false
        suspendAudio()

        if (audioFocusRequested) {
            audioManager.abandonAudioFocusRequest(audioFocusRequest)
            audioFocusRequested = false
        }
        hasAudioFocus = false
    }

    override fun onCleared() {
        super.onCleared()
        suspendAudio()

        runCatching {
            getApplication<Application>().unregisterReceiver(noisyReceiver)
        }

        if (audioFocusRequested) {
            runCatching {
                audioManager.abandonAudioFocusRequest(audioFocusRequest)
            }
            audioFocusRequested = false
        }

        if (handle != 0L) {
            NativeAudioBridge.nativeDestroy(handle)
        }
    }

    companion object {
        const val ACTIVE_GAIN = 0.85f
    }
}
```

### `app/src/main/java/com/example/engine_note_sim/MainActivity.kt`
```kotlin
package com.example.engine_note_sim

import android.os.Bundle
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.viewModels
import com.example.engine_note_sim.ui.dashboard.DashboardRoute
import com.example.engine_note_sim.ui.theme.EnginenotesimTheme

class MainActivity : ComponentActivity() {
    private val viewModel: EngineViewModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        lifecycle.addObserver(viewModel)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        setContent {
            EnginenotesimTheme(darkTheme = true, dynamicColor = false) {
                DashboardRoute(viewModel = viewModel)
            }
        }
    }
}

```

### `app/src/main/java/com/example/engine_note_sim/audio/NativeAudioBridge.kt`
```kotlin
package com.example.engine_note_sim.audio

object NativeAudioBridge {
    const val TELEMETRY_RPM = 0
    const val TELEMETRY_LOAD = 1
    const val TELEMETRY_GEAR = 2
    const val TELEMETRY_REV_LIMIT = 3
    const val TELEMETRY_BACKFIRE = 4
    const val TELEMETRY_WAVEFORM_OFFSET = 8
    const val TELEMETRY_WAVEFORM_SIZE = 512
    const val TELEMETRY_SIZE = TELEMETRY_WAVEFORM_OFFSET + TELEMETRY_WAVEFORM_SIZE

    init {
        System.loadLibrary("engine_synth")
    }

    external fun nativeCreate(): Long
    external fun nativeDestroy(handle: Long)
    external fun nativeStart(handle: Long): Boolean
    external fun nativeStop(handle: Long)
    external fun nativeSetConfig(
        handle: Long,
        cylinders: Int,
        ignitionAngles: FloatArray,
        defaultGear: Int,
        ignitionEnabled: Boolean,
        redlineRpm: Float,
        idleRpm: Float,
        revResponse: Float,
        engineBrakeIntensity: Float,
        revLimitFreqHz: Float,
        combustionCrispness: Float,
        exhaustFlow: Float,
        toneThickness: Float,
        exhaustFreqHz: Float,
        exhaustResonance: Float,
        exhaustOpenness: Float,
        backfireEnabled: Boolean,
        backfireFrequency: Float,
        backfireIntensity: Float,
        backfireTone: Float,
        backfireMaxPops: Int,
    )
    external fun nativeSetControls(
        handle: Long,
        throttle: Float,
        gear: Int,
        ignitionEnabled: Boolean,
        masterGain: Float,
    )
    external fun nativeReadTelemetry(handle: Long, out: FloatArray)
    external fun nativeIsRunning(handle: Long): Boolean
}
```

### `app/src/main/java/com/example/engine_note_sim/audio/TelemetryBuffer.kt`
```kotlin
package com.example.engine_note_sim.audio

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue

class TelemetryBuffer {
    private val raw = FloatArray(NativeAudioBridge.TELEMETRY_SIZE)
    val waveform = FloatArray(NativeAudioBridge.TELEMETRY_WAVEFORM_SIZE)

    var rpm by mutableFloatStateOf(0f)
        private set
    var load by mutableFloatStateOf(0f)
        private set
    var gear by mutableIntStateOf(0)
        private set
    var revLimit by mutableStateOf(false)
        private set
    var backfire by mutableStateOf(false)
        private set

    fun refresh(handle: Long) {
        if (handle == 0L) return
        NativeAudioBridge.nativeReadTelemetry(handle, raw)
        rpm = raw[NativeAudioBridge.TELEMETRY_RPM]
        load = raw[NativeAudioBridge.TELEMETRY_LOAD].coerceIn(0f, 1f)
        gear = raw[NativeAudioBridge.TELEMETRY_GEAR].toInt()
        revLimit = raw[NativeAudioBridge.TELEMETRY_REV_LIMIT] > 0.5f
        backfire = raw[NativeAudioBridge.TELEMETRY_BACKFIRE] > 0.5f
        raw.copyInto(
            destination = waveform,
            destinationOffset = 0,
            startIndex = NativeAudioBridge.TELEMETRY_WAVEFORM_OFFSET,
            endIndex = NativeAudioBridge.TELEMETRY_WAVEFORM_OFFSET + NativeAudioBridge.TELEMETRY_WAVEFORM_SIZE,
        )
    }
}

```

### `app/src/main/java/com/example/engine_note_sim/model/EngineConfig.kt`
```kotlin
package com.example.engine_note_sim.model

data class CrankPreset(
    val id: String,
    val label: String,
    val anglesDeg: FloatArray,
)

data class EngineConfig(
    val cylinders: Int = 4,
    val crankPresetId: String = "c4_180",
    val defaultGear: Int = 1,
    val ignitionEnabled: Boolean = true,
    val redlineRpm: Float = 8000f,
    val idleRpm: Float = 1300f,
    val revResponse: Float = 0.45f,
    val engineBrakeIntensity: Float = 0.50f,
    val revLimitFreqHz: Float = 16f,
    val combustionCrispness: Float = 0.55f,
    val exhaustFlow: Float = 0.45f,
    val toneThickness: Float = 0.50f,
    val exhaustFreqHz: Float = 110f,
    val exhaustResonance: Float = 0.45f,
    val exhaustOpenness: Float = 0.50f,
    val backfireEnabled: Boolean = true,
    val backfireFrequency: Float = 0.45f,
    val backfireIntensity: Float = 0.40f,
    val backfireTone: Float = 0.45f,
    val backfireMaxPops: Int = 3,
) {
    val cycleAngleDeg: Int get() = 720

    val crankPreset: CrankPreset
        get() {
            val presets = crankPresetsFor(cylinders)
            return presets.firstOrNull { it.id == crankPresetId } ?: presets.first()
        }

    val ignitionAngles: FloatArray
        get() = crankPreset.anglesDeg

    companion object {
        const val MIN_CYLINDERS = 1
        const val MAX_CYLINDERS = 6
        const val MIN_GEAR = 1
        const val MAX_GEAR = 6
        const val MIN_REDLINE_RPM = 4000f
        const val MAX_REDLINE_RPM = 20000f
        const val MIN_IDLE_RPM = 900f
        const val MAX_IDLE_RPM = 2500f
        const val MIN_REV_LIMIT_FREQ_HZ = 10f
        const val MAX_REV_LIMIT_FREQ_HZ = 25f
        const val MIN_EXHAUST_FREQ_HZ = 55f
        const val MAX_EXHAUST_FREQ_HZ = 200f
        const val MIN_BACKFIRE_MAX_POPS = 1
        const val MAX_BACKFIRE_MAX_POPS = 5

        private val PRESETS_BY_CYLINDERS: Map<Int, List<CrankPreset>> = mapOf(
            1 to listOf(CrankPreset("c1_720", "720° 單缸", floatArrayOf(0f))),
            2 to listOf(
                CrankPreset("c2_180", "180°", floatArrayOf(0f, 180f)),
                CrankPreset("c2_270", "270°", floatArrayOf(0f, 270f)),
                CrankPreset("c2_360", "360°", floatArrayOf(0f, 360f)),
            ),
            3 to listOf(
                CrankPreset("c3_120", "120° 等間隔", floatArrayOf(0f, 240f, 480f)),
                CrankPreset("c3_tplane", "T-plane", floatArrayOf(0f, 180f, 450f)),
            ),
            4 to listOf(
                CrankPreset("c4_180", "180° 直四", floatArrayOf(0f, 180f, 360f, 540f)),
                CrankPreset("c4_cross", "十字曲軸", floatArrayOf(0f, 270f, 450f, 540f)),
            ),
            5 to listOf(CrankPreset("c5_144", "144° 等間隔", floatArrayOf(0f, 144f, 288f, 432f, 576f))),
            6 to listOf(CrankPreset("c6_120", "120° 等間隔", floatArrayOf(0f, 120f, 240f, 360f, 480f, 600f))),
        )

        fun crankPresetsFor(cylinders: Int): List<CrankPreset> {
            val safe = cylinders.coerceIn(MIN_CYLINDERS, MAX_CYLINDERS)
            return PRESETS_BY_CYLINDERS[safe] ?: PRESETS_BY_CYLINDERS.getValue(4)
        }
    }
}
```

### `app/src/main/java/com/example/engine_note_sim/ui/dashboard/DashboardPalette.kt`
```kotlin
package com.example.engine_note_sim.ui.dashboard

import androidx.compose.ui.graphics.Color

internal object DashboardPalette {
    val Background = Color(0xFF07090D)
    val Panel = Color(0xFF121722)
    val PanelBorder = Color(0xFF243044)
    val Needle = Color(0xFFFF3B30)
    val Accent = Color(0xFFFFB300)
    val Cyan = Color(0xFF00E5FF)
    val ShiftGreen = Color(0xFF38D96B)
    val ShiftAmber = Color(0xFFFFC107)
    val ShiftRed = Color(0xFFFF3B30)
    val TextPrimary = Color(0xFFF2F5F7)
    val TextSecondary = Color(0xFF8B97A8)
}

```

### `app/src/main/java/com/example/engine_note_sim/ui/dashboard/DashboardScreen.kt`
```kotlin
package com.example.engine_note_sim.ui.dashboard

import android.os.SystemClock
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.engine_note_sim.EngineViewModel
import com.example.engine_note_sim.model.EngineConfig
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.isActive
import kotlin.math.roundToInt
import kotlin.math.sin

@Composable
fun DashboardRoute(
    viewModel: EngineViewModel,
    modifier: Modifier = Modifier,
) {
    val config by viewModel.config.collectAsState()
    val gear by viewModel.gear.collectAsState()
    val telemetry = viewModel.telemetry
    var showTuning by rememberSaveable { mutableStateOf(false) }
    val haptic = LocalHapticFeedback.current

    LaunchedEffect(viewModel) {
        while (isActive) {
            withFrameNanos {
                viewModel.refreshTelemetry()
            }
        }
    }

    LaunchedEffect(viewModel) {
        var lastHapticAt = 0L
        snapshotFlow { telemetry.revLimit }
            .distinctUntilChanged()
            .collect { active ->
                val now = SystemClock.elapsedRealtime()
                if (active && now - lastHapticAt > 500L) {
                    lastHapticAt = now
                    haptic.performHapticFeedback(HapticFeedbackType.LongPress)
                }
            }
    }

    DashboardScreen(
        config = config,
        gear = gear,
        throttleProvider = { viewModel.throttle },
        rpmProvider = { telemetry.rpm },
        revLimitProvider = { telemetry.revLimit },
        backfireProvider = { telemetry.backfire },
        waveformProvider = { telemetry.waveform },
        onThrottleChange = viewModel::setThrottle,
        onShiftUp = {
            viewModel.shiftUp()
            haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove)
        },
        onShiftDown = {
            viewModel.shiftDown()
            haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove)
        },
        onToggleIgnition = {
            viewModel.updateConfig { it.copy(ignitionEnabled = !it.ignitionEnabled) }
            haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove)
        },
        onOpenTuning = { showTuning = true },
        modifier = modifier,
    )

    if (showTuning) {
        TuningSheet(
            config = config,
            onConfigChange = viewModel::updateConfig,
            onDismiss = { showTuning = false },
        )
    }
}

@Composable
fun DashboardScreen(
    config: EngineConfig,
    gear: Int,
    throttleProvider: () -> Float,
    rpmProvider: () -> Float,
    revLimitProvider: () -> Boolean,
    backfireProvider: () -> Boolean,
    waveformProvider: () -> FloatArray,
    onThrottleChange: (Float) -> Unit,
    onShiftUp: () -> Unit,
    onShiftDown: () -> Unit,
    onToggleIgnition: () -> Unit,
    onOpenTuning: () -> Unit,
    modifier: Modifier = Modifier,
) {
    Box(
        modifier = modifier
            .fillMaxSize()
            .background(DashboardPalette.Background),
    ) {
        Column(
            modifier = Modifier
                .fillMaxSize()
                .windowInsetsPadding(WindowInsets.safeDrawing)
                .padding(horizontal = 16.dp, vertical = 8.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween,
            ) {
                Column(modifier = Modifier.weight(1f)) {
                    Text(
                        text = "ENGINE NOTE SIM",
                        color = DashboardPalette.TextPrimary,
                        fontSize = 18.sp,
                        fontWeight = FontWeight.Bold,
                        letterSpacing = 1.5.sp,
                    )
                    Text(
                        text = "${config.cylinders}缸 · ${config.crankPreset.label} · 紅線 ${config.redlineRpm.roundToInt()} RPM",
                        color = DashboardPalette.TextSecondary,
                        fontSize = 11.sp,
                    )
                }
                Row(
                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    FilledTonalButton(
                        onClick = onToggleIgnition,
                        shape = RoundedCornerShape(10.dp),
                        border = BorderStroke(
                            1.dp,
                            if (config.ignitionEnabled) DashboardPalette.ShiftGreen else DashboardPalette.ShiftRed,
                        ),
                        contentPadding = PaddingValues(horizontal = 12.dp, vertical = 8.dp),
                        colors = ButtonDefaults.filledTonalButtonColors(
                            containerColor = if (config.ignitionEnabled) {
                                DashboardPalette.ShiftGreen.copy(alpha = 0.16f)
                            } else {
                                DashboardPalette.ShiftRed.copy(alpha = 0.14f)
                            },
                            contentColor = if (config.ignitionEnabled) {
                                DashboardPalette.ShiftGreen
                            } else {
                                DashboardPalette.ShiftRed
                            },
                        ),
                    ) {
                        Text(
                            text = if (config.ignitionEnabled) "點火 ON" else "熄火",
                            fontSize = 12.sp,
                            fontWeight = FontWeight.Bold,
                        )
                    }
                    FilledTonalButton(
                        onClick = onOpenTuning,
                        shape = RoundedCornerShape(10.dp),
                        border = BorderStroke(1.dp, DashboardPalette.PanelBorder),
                        contentPadding = PaddingValues(horizontal = 14.dp, vertical = 8.dp),
                        colors = ButtonDefaults.filledTonalButtonColors(
                            containerColor = DashboardPalette.Panel,
                            contentColor = DashboardPalette.Accent,
                        ),
                    ) {
                        Text(
                            text = "調校",
                            fontSize = 13.sp,
                            fontWeight = FontWeight.Bold,
                        )
                    }
                }
            }

            ShiftLights(
                rpmProvider = rpmProvider,
                redlineRpm = config.redlineRpm,
                modifier = Modifier.fillMaxWidth(),
            )

            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .weight(1f),
                contentAlignment = Alignment.Center,
            ) {
                Tachometer(
                    rpmProvider = rpmProvider,
                    redlineRpm = config.redlineRpm,
                    modifier = Modifier.fillMaxSize(),
                )
            }

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(12.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                RpmReadout(
                    rpmProvider = rpmProvider,
                    revLimitProvider = revLimitProvider,
                    backfireProvider = backfireProvider,
                    modifier = Modifier.weight(1f),
                )
                Oscilloscope(
                    refreshProvider = rpmProvider,
                    waveformProvider = waveformProvider,
                    modifier = Modifier
                        .weight(1f)
                        .height(56.dp),
                )
            }

            // Left: gear controls | Right: throttle zone (matches right-hand motorcycle twistgrip)
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .height(190.dp),
                horizontalArrangement = Arrangement.spacedBy(14.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Column(
                    modifier = Modifier
                        .width(104.dp)
                        .fillMaxHeight(),
                    verticalArrangement = Arrangement.spacedBy(8.dp),
                    horizontalAlignment = Alignment.CenterHorizontally,
                ) {
                    ShiftButton(
                        symbol = "▲",
                        enabled = gear < EngineConfig.MAX_GEAR,
                        onClick = onShiftUp,
                        modifier = Modifier
                            .fillMaxWidth()
                            .weight(1f),
                    )
                    Column(horizontalAlignment = Alignment.CenterHorizontally) {
                        GearIndicator(gear = gear)
                        Text(
                            text = "GEAR ${if (gear == 0) "N" else gear}",
                            color = DashboardPalette.TextSecondary,
                            fontSize = 10.sp,
                            fontWeight = FontWeight.SemiBold,
                            letterSpacing = 1.sp,
                        )
                    }
                    ShiftButton(
                        symbol = "▼",
                        enabled = gear > EngineConfig.MIN_GEAR,
                        onClick = onShiftDown,
                        modifier = Modifier
                            .fillMaxWidth()
                            .weight(1f),
                    )
                }
                ThrottleZone(
                    throttleProvider = throttleProvider,
                    onThrottleChange = onThrottleChange,
                    modifier = Modifier
                        .weight(1f)
                        .fillMaxHeight(),
                )
            }
        }
    }
}

@Preview(showBackground = true, backgroundColor = 0xFF07090D, widthDp = 390, heightDp = 800)
@Composable
private fun DashboardScreenPreview() {
    val previewWaveform = FloatArray(512) { i -> (sin(i * 0.08f) * 0.7f).toFloat() }
    DashboardScreen(
        config = EngineConfig(),
        gear = 3,
        throttleProvider = { 0.45f },
        rpmProvider = { 6850f },
        revLimitProvider = { false },
        backfireProvider = { true },
        waveformProvider = { previewWaveform },
        onThrottleChange = {},
        onShiftUp = {},
        onShiftDown = {},
        onToggleIgnition = {},
        onOpenTuning = {},
    )
}

```

### `app/src/main/java/com/example/engine_note_sim/ui/dashboard/GearPanel.kt`
```kotlin
package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.sizeIn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

@Composable
fun GearIndicator(gear: Int, modifier: Modifier = Modifier) {
    val label = if (gear == 0) "N" else gear.toString()
    Box(
        modifier = modifier
            .clip(RoundedCornerShape(10.dp))
            .background(DashboardPalette.Panel)
            .padding(horizontal = 12.dp, vertical = 4.dp),
        contentAlignment = Alignment.Center,
    ) {
        Text(
            text = label,
            color = DashboardPalette.Cyan,
            fontSize = 26.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = FontFamily.Monospace,
        )
    }
}

@Composable
fun ShiftButton(
    symbol: String,
    enabled: Boolean,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
) {
    val contentColor = if (enabled) DashboardPalette.TextPrimary else DashboardPalette.TextSecondary.copy(alpha = 0.4f)
    FilledTonalButton(
        onClick = onClick,
        enabled = enabled,
        modifier = modifier.sizeIn(minHeight = 48.dp),
        shape = RoundedCornerShape(12.dp),
        contentPadding = PaddingValues(horizontal = 4.dp, vertical = 0.dp),
        border = BorderStroke(1.dp, DashboardPalette.PanelBorder),
        colors = ButtonDefaults.filledTonalButtonColors(
            containerColor = DashboardPalette.Panel,
            contentColor = contentColor,
            disabledContainerColor = DashboardPalette.Panel.copy(alpha = 0.55f),
            disabledContentColor = contentColor,
        ),
    ) {
        Text(
            text = symbol,
            fontSize = 20.sp,
            fontWeight = FontWeight.Bold,
            color = Color.Unspecified,
        )
    }
}

@Preview(showBackground = true, backgroundColor = 0xFF07090D)
@Composable
private fun GearPanelPreview() {
    androidx.compose.foundation.layout.Column(
        horizontalAlignment = Alignment.CenterHorizontally,
        modifier = Modifier.padding(12.dp),
    ) {
        ShiftButton(symbol = "▲", enabled = true, onClick = {}, modifier = Modifier.padding(4.dp))
        GearIndicator(gear = 3, modifier = Modifier.padding(4.dp))
        ShiftButton(symbol = "▼", enabled = false, onClick = {}, modifier = Modifier.padding(4.dp))
    }
}

```

### `app/src/main/java/com/example/engine_note_sim/ui/dashboard/Oscilloscope.kt`
```kotlin
package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawWithCache
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp

@Composable
fun Oscilloscope(
    refreshProvider: () -> Float,
    waveformProvider: () -> FloatArray,
    modifier: Modifier = Modifier,
) {
    Spacer(
        modifier = modifier
            .clip(RoundedCornerShape(10.dp))
            .background(DashboardPalette.Panel)
            .drawWithCache {
                val path = Path()
                val strokeWidth = 1.5.dp.toPx()
                val stroke = Stroke(width = strokeWidth)
                val centerY = size.height * 0.5f
                val halfHeight = size.height * 0.46f
                val centerLineColor = DashboardPalette.PanelBorder
                val waveColor = DashboardPalette.Cyan
                val width = size.width
                onDrawBehind {
                    drawLine(
                        color = centerLineColor,
                        start = Offset(0f, centerY),
                        end = Offset(width, centerY),
                        strokeWidth = 1f,
                    )
                    // Subscribe to per-frame telemetry updates in the draw phase only.
                    refreshProvider()
                    val samples = waveformProvider()
                    if (width <= 0f || halfHeight <= 0f || samples.size < 2) return@onDrawBehind
                    path.reset()
                    val step = width / (samples.size - 1).toFloat()
                    var prevX = 0f
                    var prevY = centerY - samples[0].coerceIn(-1f, 1f) * halfHeight
                    path.moveTo(prevX, prevY)
                    for (i in 1 until samples.size) {
                        val x = i * step
                        val y = centerY - samples[i].coerceIn(-1f, 1f) * halfHeight
                        path.lineTo(x, y)
                        prevX = x
                        prevY = y
                    }
                    drawPath(path = path, color = waveColor, style = stroke)
                }
            },
    )
}

@Preview(widthDp = 200, heightDp = 56)
@Composable
private fun OscilloscopePreview() {
    val samples = FloatArray(512) { i -> kotlin.math.sin(i * 0.08f) * 0.7f }
    Oscilloscope(
        refreshProvider = { 0f },
        waveformProvider = { samples },
        modifier = Modifier
            .fillMaxSize()
            .padding(4.dp),
    )
}

```

### `app/src/main/java/com/example/engine_note_sim/ui/dashboard/RpmReadout.kt`
```kotlin
package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

@Composable
fun RpmReadout(
    rpmProvider: () -> Float,
    revLimitProvider: () -> Boolean,
    backfireProvider: () -> Boolean,
    modifier: Modifier = Modifier,
) {
    val rpmQuantized by remember(rpmProvider) {
        derivedStateOf { (rpmProvider() / 10f).toInt() * 10 }
    }
    val revLimit = revLimitProvider()
    val backfire = backfireProvider()

    Column(
        modifier = modifier,
        verticalArrangement = Arrangement.spacedBy(4.dp),
    ) {
        Row(verticalAlignment = Alignment.Bottom) {
            Text(
                text = rpmQuantized.toString(),
                color = DashboardPalette.TextPrimary,
                fontSize = 34.sp,
                fontWeight = FontWeight.Bold,
                fontFamily = FontFamily.Monospace,
                lineHeight = 36.sp,
            )
            Text(
                text = " RPM",
                color = DashboardPalette.TextSecondary,
                fontSize = 13.sp,
                fontWeight = FontWeight.Medium,
                modifier = Modifier.padding(bottom = 4.dp),
            )
        }
        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            if (revLimit) {
                StatusPill(text = "斷油", color = DashboardPalette.ShiftRed)
            }
            if (backfire) {
                StatusPill(text = "回火", color = DashboardPalette.Accent)
            }
        }
    }
}

@Composable
private fun StatusPill(text: String, color: androidx.compose.ui.graphics.Color) {
    Text(
        text = text,
        color = color,
        fontSize = 11.sp,
        fontWeight = FontWeight.Bold,
        modifier = Modifier
            .clip(RoundedCornerShape(6.dp))
            .background(color.copy(alpha = 0.18f))
            .padding(horizontal = 6.dp, vertical = 2.dp),
    )
}

@Preview(showBackground = true, backgroundColor = 0xFF07090D)
@Composable
private fun RpmReadoutPreview() {
    RpmReadout(
        rpmProvider = { 7420f },
        revLimitProvider = { true },
        backfireProvider = { false },
        modifier = Modifier.padding(12.dp),
    )
}

```

### `app/src/main/java/com/example/engine_note_sim/ui/dashboard/ShiftLights.kt`
```kotlin
package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp

private const val SHIFT_LIGHT_COUNT = 7
private const val SHIFT_LIGHT_BASE_THRESHOLD = 0.70f
private const val SHIFT_LIGHT_STEP = 0.045f

@Composable
fun ShiftLights(
    rpmProvider: () -> Float,
    redlineRpm: Float,
    modifier: Modifier = Modifier,
) {
    Canvas(
        modifier = modifier
            .fillMaxWidth()
            .height(18.dp)
            .clip(RoundedCornerShape(9.dp))
            .background(DashboardPalette.Panel)
            .padding(horizontal = 10.dp, vertical = 4.dp),
    ) {
        if (size.width <= 0f || size.height <= 0f) return@Canvas
        val rpm = rpmProvider()
        val fraction = (rpm / redlineRpm.coerceAtLeast(1f)).coerceIn(0f, 1.2f)
        val radius = (size.height * 0.5f).coerceAtLeast(1f)
        val spacing = (size.width - radius * 2f) / (SHIFT_LIGHT_COUNT - 1).coerceAtLeast(1)
        val centerY = size.height * 0.5f

        for (index in 0 until SHIFT_LIGHT_COUNT) {
            val threshold = SHIFT_LIGHT_BASE_THRESHOLD + index * SHIFT_LIGHT_STEP
            val lit = fraction >= threshold
            val color = when {
                index <= 2 -> DashboardPalette.ShiftGreen
                index <= 4 -> DashboardPalette.ShiftAmber
                else -> DashboardPalette.ShiftRed
            }
            val center = Offset(radius + spacing * index, centerY)
            if (lit) {
                drawCircle(color = color.copy(alpha = 0.22f), radius = radius * 1.9f, center = center)
                drawCircle(color = color, radius = radius * 0.9f, center = center)
            } else {
                drawCircle(color = color.copy(alpha = 0.12f), radius = radius * 0.9f, center = center)
            }
        }
    }
}

@Preview(widthDp = 320)
@Composable
private fun ShiftLightsPreview() {
    ShiftLights(rpmProvider = { 6200f }, redlineRpm = 8000f)
}

```

### `app/src/main/java/com/example/engine_note_sim/ui/dashboard/Tachometer.kt`
```kotlin
package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawWithCache
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.TextLayoutResult
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.ceil
import kotlin.math.cos
import kotlin.math.min
import kotlin.math.sin

private const val TACH_START_ANGLE = 135f
private const val TACH_SWEEP_ANGLE = 270f

private fun dynamicMaxRpm(redlineRpm: Float): Float {
    val raw = redlineRpm * 1.12f
    val step = 2000f
    return (ceil(raw / step) * step).coerceIn(8000f, 22000f)
}

@Composable
fun Tachometer(
    rpmProvider: () -> Float,
    redlineRpm: Float,
    modifier: Modifier = Modifier,
    maxRpm: Float = dynamicMaxRpm(redlineRpm),
) {
    val textMeasurer = rememberTextMeasurer()
    Spacer(
        modifier = modifier.drawWithCache {
            val safeMaxRpm = maxRpm.coerceAtLeast(1f)
            val width = size.width
            val height = size.height
            val valid = width > 0f && height > 0f
            val center = Offset(width / 2f, height / 2f)
            val radius = min(width, height) * 0.43f
            val ringStroke = 10.dp.toPx()
            val arcTopLeft = Offset(center.x - radius, center.y - radius)
            val arcSize = Size(radius * 2f, radius * 2f)
            val tickOuter = radius - ringStroke / 2f - 2.dp.toPx()
            val majorLen = 14.dp.toPx()
            val minorLen = 7.dp.toPx()
            val labelRadius = tickOuter - majorLen - 12.dp.toPx()
            val needleLength = tickOuter - 2.dp.toPx()

            fun angleFor(rpm: Float): Float = TACH_START_ANGLE + (rpm / safeMaxRpm) * TACH_SWEEP_ANGLE
            fun direction(angleDeg: Float): Offset {
                val rad = Math.toRadians(angleDeg.toDouble())
                return Offset(cos(rad).toFloat(), sin(rad).toFloat())
            }

            // Use 2000 RPM major ticks above 12k so labels remain clean and legible.
            val majorStep = if (safeMaxRpm > 12000f) 2000f else 1000f
            val minorStep = majorStep / 2f

            val majorTicks = Path()
            val minorTicks = Path()
            var tickRpm = 0f
            while (tickRpm <= safeMaxRpm + 0.5f) {
                val isMajor = ((tickRpm % majorStep) < 0.5f) || ((majorStep - (tickRpm % majorStep)) < 0.5f)
                val dir = direction(angleFor(tickRpm))
                val length = if (isMajor) majorLen else minorLen
                val start = center + dir * tickOuter
                val end = center + dir * (tickOuter - length)
                (if (isMajor) majorTicks else minorTicks).apply {
                    moveTo(start.x, start.y)
                    lineTo(end.x, end.y)
                }
                tickRpm += minorStep
            }

            val labelStyle = TextStyle(
                color = DashboardPalette.TextSecondary,
                fontSize = 11.sp,
                fontWeight = FontWeight.Medium,
            )
            val labels = ArrayList<Pair<TextLayoutResult, Offset>>()
            var labelRpm = 0f
            while (labelRpm <= safeMaxRpm + 0.5f) {
                val layout = textMeasurer.measure(
                    text = (labelRpm / 1000f).toInt().toString(),
                    style = labelStyle,
                )
                val pos = center + direction(angleFor(labelRpm)) * labelRadius
                val topLeft = Offset(pos.x - layout.size.width / 2f, pos.y - layout.size.height / 2f)
                labels += layout to topLeft
                labelRpm += majorStep
            }

            val captionLayout = textMeasurer.measure(
                text = "RPM x1000",
                style = TextStyle(
                    color = DashboardPalette.TextSecondary.copy(alpha = 0.7f),
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Medium,
                ),
            )
            val captionTopLeft = Offset(
                center.x - captionLayout.size.width / 2f,
                center.y + radius * 0.42f,
            )

            val redlineFraction = (redlineRpm / safeMaxRpm).coerceIn(0f, 1f)
            val redlineAngle = TACH_START_ANGLE + redlineFraction * TACH_SWEEP_ANGLE
            val trackStroke = Stroke(width = ringStroke, cap = StrokeCap.Round)
            val glowStroke = Stroke(width = ringStroke * 2.4f, cap = StrokeCap.Round)
            val progressBrush = Brush.sweepGradient(
                0f to DashboardPalette.ShiftRed,
                0.125f to DashboardPalette.ShiftRed,
                0.375f to DashboardPalette.Cyan,
                0.75f to DashboardPalette.Accent,
                1f to DashboardPalette.ShiftRed,
                center = center,
            )
            val needleStroke = 4.dp.toPx()
            val hubRadius = 9.dp.toPx()
            val tailLength = radius * 0.14f
            val majorTickColor = DashboardPalette.TextSecondary
            val minorTickColor = DashboardPalette.PanelBorder
            val trackColor = DashboardPalette.PanelBorder
            val redlineColor = DashboardPalette.ShiftRed
            val needleColor = DashboardPalette.Needle

            onDrawBehind {
                if (!valid) return@onDrawBehind

                drawArc(
                    color = trackColor,
                    startAngle = TACH_START_ANGLE,
                    sweepAngle = TACH_SWEEP_ANGLE,
                    useCenter = false,
                    topLeft = arcTopLeft,
                    size = arcSize,
                    style = trackStroke,
                )
                if (redlineFraction < 1f) {
                    drawArc(
                        color = redlineColor,
                        startAngle = redlineAngle,
                        sweepAngle = (1f - redlineFraction) * TACH_SWEEP_ANGLE,
                        useCenter = false,
                        topLeft = arcTopLeft,
                        size = arcSize,
                        style = trackStroke,
                    )
                }

                drawPath(path = minorTicks, color = minorTickColor, style = Stroke(width = 1.5.dp.toPx()))
                drawPath(path = majorTicks, color = majorTickColor, style = Stroke(width = 2.dp.toPx()))
                labels.forEach { (layout, offset) -> drawText(layout, topLeft = offset) }
                drawText(captionLayout, topLeft = captionTopLeft)

                // Dynamic layer: read high-frequency RPM only in the draw phase.
                val rpm = rpmProvider()
                val fraction = (rpm / safeMaxRpm).coerceIn(0f, 1f)
                val sweep = fraction * TACH_SWEEP_ANGLE

                drawArc(
                    color = DashboardPalette.Accent.copy(alpha = 0.16f),
                    startAngle = TACH_START_ANGLE,
                    sweepAngle = sweep,
                    useCenter = false,
                    topLeft = arcTopLeft,
                    size = arcSize,
                    style = glowStroke,
                )
                drawArc(
                    brush = progressBrush,
                    startAngle = TACH_START_ANGLE,
                    sweepAngle = sweep,
                    useCenter = false,
                    topLeft = arcTopLeft,
                    size = arcSize,
                    style = trackStroke,
                )

                val needleDir = direction(TACH_START_ANGLE + sweep)
                val tip = center + needleDir * needleLength
                val tail = center - needleDir * tailLength
                drawLine(
                    color = needleColor,
                    start = tail,
                    end = tip,
                    strokeWidth = needleStroke,
                    cap = StrokeCap.Round,
                )
                drawCircle(color = needleColor, radius = hubRadius, center = center)
                drawCircle(color = DashboardPalette.Panel, radius = hubRadius * 0.45f, center = center)
            }
        },
    )
}

@Preview(showBackground = true, backgroundColor = 0xFF07090D, widthDp = 320, heightDp = 320)
@Composable
private fun TachometerPreview() {
    Tachometer(
        rpmProvider = { 16850f },
        redlineRpm = 20000f,
        modifier = Modifier
            .fillMaxSize()
            .padding(8.dp),
    )
}

```

### `app/src/main/java/com/example/engine_note_sim/ui/dashboard/ThrottleZone.kt`
```kotlin
package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

private val ThrottleShape = RoundedCornerShape(14.dp)

@Composable
fun ThrottleZone(
    throttleProvider: () -> Float,
    onThrottleChange: (Float) -> Unit,
    modifier: Modifier = Modifier,
) {
    val callbackState = rememberUpdatedState(onThrottleChange)
    val shape = ThrottleShape
    Box(
        modifier = modifier
            .clip(shape)
            .background(DashboardPalette.Panel)
            .drawBehind {
                if (size.height <= 0f || size.width <= 0f) return@drawBehind
                val throttle = throttleProvider().coerceIn(0f, 1f)
                if (throttle > 0f) {
                    val fillHeight = size.height * throttle
                    val top = size.height - fillHeight
                    drawRect(
                        brush = Brush.verticalGradient(
                            colors = listOf(
                                DashboardPalette.Accent.copy(alpha = 0.55f),
                                DashboardPalette.Accent.copy(alpha = 0.12f),
                            ),
                            startY = top,
                            endY = size.height,
                        ),
                        topLeft = Offset(0f, top),
                        size = Size(size.width, fillHeight),
                    )
                }
                for (i in 1..9) {
                    val y = size.height * i / 10f
                    drawLine(
                        color = DashboardPalette.PanelBorder.copy(alpha = 0.8f),
                        start = Offset(10.dp.toPx(), y),
                        end = Offset(size.width - 10.dp.toPx(), y),
                        strokeWidth = 1f,
                    )
                }
            }
            .border(1.dp, DashboardPalette.PanelBorder, shape)
            .pointerInput(Unit) {
                awaitEachGesture {
                    val down = awaitFirstDown(requireUnconsumed = false)
                    down.consume()
                    val height = size.height.coerceAtLeast(1)
                    fun emit(y: Float) {
                        callbackState.value((1f - y / height).coerceIn(0f, 1f))
                    }
                    emit(down.position.y)
                    try {
                        while (true) {
                            val event = awaitPointerEvent()
                            val pressedChanges = event.changes.filter { it.pressed }
                            if (pressedChanges.isEmpty()) break
                            val active = pressedChanges.last()
                            active.consume()
                            emit(active.position.y)
                        }
                    } finally {
                        callbackState.value(0f)
                    }
                }
            },
    ) {
        Text(
            text = "THROTTLE",
            color = DashboardPalette.TextSecondary,
            fontSize = 12.sp,
            fontWeight = FontWeight.Bold,
            letterSpacing = 1.5.sp,
            modifier = Modifier
                .align(Alignment.TopCenter)
                .padding(top = 10.dp),
        )
    }
}

@Preview(showBackground = true, backgroundColor = 0xFF07090D, widthDp = 320, heightDp = 220)
@Composable
private fun ThrottleZonePreview() {
    ThrottleZone(
        throttleProvider = { 0.6f },
        onThrottleChange = {},
        modifier = Modifier
            .padding(12.dp)
            .size(width = 260.dp, height = 190.dp),
    )
}

```

### `app/src/main/java/com/example/engine_note_sim/ui/dashboard/TuningSheet.kt`
```kotlin
package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.rememberModalBottomSheetState
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.engine_note_sim.model.EngineConfig
import kotlin.math.abs
import kotlin.math.roundToInt

private val CYLINDER_OPTIONS = listOf(1, 2, 3, 4, 5, 6)

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun TuningSheet(
    config: EngineConfig,
    onConfigChange: ((EngineConfig) -> EngineConfig) -> Unit,
    onDismiss: () -> Unit,
    modifier: Modifier = Modifier,
) {
    ModalBottomSheet(
        onDismissRequest = onDismiss,
        sheetState = rememberModalBottomSheetState(skipPartiallyExpanded = true),
        modifier = modifier,
        containerColor = DashboardPalette.Panel,
    ) {
        TuningSheetContent(
            config = config,
            onConfigChange = onConfigChange,
        )
    }
}

@Composable
fun TuningSheetContent(
    config: EngineConfig,
    onConfigChange: ((EngineConfig) -> EngineConfig) -> Unit,
    modifier: Modifier = Modifier,
) {
    val crankPresets = remember(config.cylinders) { EngineConfig.crankPresetsFor(config.cylinders) }
    val changeState = rememberUpdatedState(onConfigChange)

    // LazyColumn avoids measuring/recomposing all sliders at once during scroll or drag.
    LazyColumn(
        modifier = modifier
            .fillMaxWidth()
            .navigationBarsPadding(),
        contentPadding = PaddingValues(horizontal = 20.dp, vertical = 16.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        item(key = "title") {
            Text(
                text = "引擎調校",
                color = DashboardPalette.TextPrimary,
                fontSize = 20.sp,
                fontWeight = FontWeight.Bold,
            )
        }

        // ---- 1. 引擎基礎 ----
        item(key = "hdr_base") { GroupHeader("引擎基礎") }

        item(key = "cylinders") {
            TuningSection(title = "汽缸數") {
                CYLINDER_OPTIONS.forEach { count ->
                    ToggleChip(
                        label = count.toString(),
                        selected = config.cylinders == count,
                        onClick = { changeState.value { it.copy(cylinders = count) } },
                    )
                }
            }
        }

        item(key = "crank") {
            TuningSection(title = "曲軸角度") {
                crankPresets.forEach { preset ->
                    ToggleChip(
                        label = preset.label,
                        selected = config.crankPreset.id == preset.id,
                        onClick = { changeState.value { it.copy(crankPresetId = preset.id) } },
                    )
                }
            }
        }

        item(key = "idle_rpm") {
            NumericTuningSlider(
                title = "怠速轉速",
                value = config.idleRpm,
                valueRange = EngineConfig.MIN_IDLE_RPM..EngineConfig.MAX_IDLE_RPM,
                unit = "RPM",
                isInteger = true,
                formatValue = { "${it.roundToInt()} RPM" },
                onValueChange = { value ->
                    changeState.value {
                        it.copy(
                            idleRpm = value.coerceIn(
                                EngineConfig.MIN_IDLE_RPM,
                                EngineConfig.MAX_IDLE_RPM,
                            ),
                        )
                    }
                },
            )
        }

        item(key = "redline_rpm") {
            NumericTuningSlider(
                title = "紅線轉速",
                value = config.redlineRpm,
                valueRange = EngineConfig.MIN_REDLINE_RPM..EngineConfig.MAX_REDLINE_RPM,
                unit = "RPM",
                isInteger = true,
                formatValue = { "${it.roundToInt()} RPM" },
                onValueChange = { value ->
                    changeState.value {
                        it.copy(
                            redlineRpm = value.coerceIn(
                                EngineConfig.MIN_REDLINE_RPM,
                                EngineConfig.MAX_REDLINE_RPM,
                            ),
                        )
                    }
                },
            )
        }

        item(key = "default_gear") {
            TuningSection(title = "預設檔位") {
                for (gear in EngineConfig.MIN_GEAR..EngineConfig.MAX_GEAR) {
                    ToggleChip(
                        label = gear.toString(),
                        selected = config.defaultGear == gear,
                        onClick = { changeState.value { it.copy(defaultGear = gear) } },
                    )
                }
            }
        }

        item(key = "div_1") { HorizontalDivider(color = DashboardPalette.PanelBorder) }

        // ---- 2. 駕駛體感 ----
        item(key = "hdr_feel") { GroupHeader("駕駛體感") }

        item(key = "rev_response") {
            NumericTuningSlider(
                title = "拉轉反應",
                hint = "← 沉穩重飛輪 ｜ 輕快高轉速 →",
                value = config.revResponse * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(revResponse = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "engine_brake") {
            NumericTuningSlider(
                title = "引擎煞車",
                hint = "← 滑順滑行 ｜ 強烈檔煞 →",
                value = config.engineBrakeIntensity * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(engineBrakeIntensity = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "rev_limit_hz") {
            NumericTuningSlider(
                title = "斷油節奏頻率",
                hint = "← 緩慢噠噠 ｜ 急促連擊 →",
                value = config.revLimitFreqHz,
                valueRange = EngineConfig.MIN_REV_LIMIT_FREQ_HZ..EngineConfig.MAX_REV_LIMIT_FREQ_HZ,
                unit = "Hz",
                isInteger = false,
                formatValue = { "${(it * 10f).roundToInt() / 10f} Hz" },
                onValueChange = { value ->
                    changeState.value {
                        it.copy(
                            revLimitFreqHz = value.coerceIn(
                                EngineConfig.MIN_REV_LIMIT_FREQ_HZ,
                                EngineConfig.MAX_REV_LIMIT_FREQ_HZ,
                            ),
                        )
                    }
                },
            )
        }

        item(key = "div_2") { HorizontalDivider(color = DashboardPalette.PanelBorder) }

        // ---- 3. 燃燒與排氣 ----
        item(key = "hdr_exhaust") { GroupHeader("燃燒與排氣") }

        item(key = "crispness") {
            NumericTuningSlider(
                title = "燃燒脆感",
                hint = "← 圓潤低鳴 ｜ 尖銳爆裂 →",
                value = config.combustionCrispness * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(combustionCrispness = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "flow") {
            NumericTuningSlider(
                title = "排氣氣流",
                hint = "← 乾淨脈衝 ｜ 強勁氣流噪聲 →",
                value = config.exhaustFlow * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(exhaustFlow = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "thickness") {
            NumericTuningSlider(
                title = "音色厚薄",
                hint = "← 低沉厚實 ｜ 清亮尖銳 →",
                value = config.toneThickness * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(toneThickness = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "exhaust_freq") {
            NumericTuningSlider(
                title = "排氣管徑頻率",
                hint = "← 粗管低沉 (55 Hz) ｜ 細管高亢 (200 Hz) →",
                value = config.exhaustFreqHz,
                valueRange = EngineConfig.MIN_EXHAUST_FREQ_HZ..EngineConfig.MAX_EXHAUST_FREQ_HZ,
                unit = "Hz",
                isInteger = true,
                formatValue = { "${it.roundToInt()} Hz" },
                onValueChange = { value ->
                    changeState.value {
                        it.copy(
                            exhaustFreqHz = value.coerceIn(
                                EngineConfig.MIN_EXHAUST_FREQ_HZ,
                                EngineConfig.MAX_EXHAUST_FREQ_HZ,
                            ),
                        )
                    }
                },
            )
        }

        item(key = "exhaust_res") {
            NumericTuningSlider(
                title = "排氣共鳴",
                hint = "← 悶實安靜 ｜ 空管金屬感 →",
                value = config.exhaustResonance * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(exhaustResonance = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "exhaust_open") {
            NumericTuningSlider(
                title = "排氣開放度",
                hint = "← 原廠抑制 ｜ 直通全開 →",
                value = config.exhaustOpenness * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(exhaustOpenness = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "div_3") { HorizontalDivider(color = DashboardPalette.PanelBorder) }

        // ---- 4. 回火設定 ----
        item(key = "hdr_backfire") { GroupHeader("回火設定") }

        item(key = "backfire_switch") {
            SwitchRow(
                title = if (config.backfireEnabled) "收油回火（開啟）" else "收油回火（不回火）",
                checked = config.backfireEnabled,
                onCheckedChange = { enabled ->
                    changeState.value { it.copy(backfireEnabled = enabled) }
                },
            )
        }

        if (config.backfireEnabled) {
            item(key = "bf_freq") {
                NumericTuningSlider(
                    title = "回火頻率",
                    hint = "← 偶爾回火 ｜ 頻繁連爆 →",
                    value = config.backfireFrequency * 100f,
                    valueRange = 0f..100f,
                    unit = "%",
                    isInteger = true,
                    formatValue = { "${it.roundToInt()}%" },
                    onValueChange = { pct ->
                        changeState.value { it.copy(backfireFrequency = (pct / 100f).coerceIn(0f, 1f)) }
                    },
                )
            }

            item(key = "bf_int") {
                NumericTuningSlider(
                    title = "回火強度",
                    hint = "← 溫和收油 ｜ 炸街爆音 →",
                    value = config.backfireIntensity * 100f,
                    valueRange = 0f..100f,
                    unit = "%",
                    isInteger = true,
                    formatValue = { "${it.roundToInt()}%" },
                    onValueChange = { pct ->
                        changeState.value { it.copy(backfireIntensity = (pct / 100f).coerceIn(0f, 1f)) }
                    },
                )
            }

            item(key = "bf_tone") {
                NumericTuningSlider(
                    title = "回火音色",
                    hint = "← 悶響低爆 (420 Hz) ｜ 脆爆尖響 (1800 Hz) →",
                    value = config.backfireTone * 100f,
                    valueRange = 0f..100f,
                    unit = "%",
                    isInteger = true,
                    formatValue = { "${it.roundToInt()}%" },
                    onValueChange = { pct ->
                        changeState.value { it.copy(backfireTone = (pct / 100f).coerceIn(0f, 1f)) }
                    },
                )
            }

            item(key = "bf_pops") {
                NumericTuningSlider(
                    title = "連發上限",
                    value = config.backfireMaxPops.toFloat(),
                    valueRange = EngineConfig.MIN_BACKFIRE_MAX_POPS.toFloat()..EngineConfig.MAX_BACKFIRE_MAX_POPS.toFloat(),
                    unit = "發",
                    isInteger = true,
                    steps = 3,
                    formatValue = { "${it.roundToInt()} 發" },
                    onValueChange = { value ->
                        changeState.value {
                            it.copy(
                                backfireMaxPops = value.roundToInt().coerceIn(
                                    EngineConfig.MIN_BACKFIRE_MAX_POPS,
                                    EngineConfig.MAX_BACKFIRE_MAX_POPS,
                                ),
                            )
                        }
                    },
                )
            }
        }
    }
}

@Composable
private fun GroupHeader(title: String) {
    Text(
        text = title,
        color = DashboardPalette.Cyan,
        fontSize = 13.sp,
        fontWeight = FontWeight.Bold,
        letterSpacing = 1.sp,
    )
}

@Composable
private fun SwitchRow(
    title: String,
    checked: Boolean,
    onCheckedChange: (Boolean) -> Unit,
) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.SpaceBetween,
    ) {
        Text(
            text = title,
            color = DashboardPalette.TextSecondary,
            fontSize = 13.sp,
            fontWeight = FontWeight.SemiBold,
        )
        Switch(
            checked = checked,
            onCheckedChange = onCheckedChange,
            colors = SwitchDefaults.colors(
                checkedThumbColor = DashboardPalette.Panel,
                checkedTrackColor = DashboardPalette.Accent,
                uncheckedThumbColor = DashboardPalette.TextSecondary,
                uncheckedTrackColor = DashboardPalette.Background,
                uncheckedBorderColor = DashboardPalette.PanelBorder,
            ),
        )
    }
}

@Composable
fun NumericTuningSlider(
    title: String,
    value: Float,
    valueRange: ClosedFloatingPointRange<Float>,
    unit: String,
    isInteger: Boolean,
    formatValue: (Float) -> String,
    onValueChange: (Float) -> Unit,
    modifier: Modifier = Modifier,
    hint: String? = null,
    steps: Int = 0,
) {
    var showDialog by remember { mutableStateOf(false) }
    var isDragging by remember { mutableStateOf(false) }
    var localValue by remember { mutableFloatStateOf(value.coerceIn(valueRange.start, valueRange.endInclusive)) }
    var lastEmitted by remember { mutableFloatStateOf(value) }
    val callbackState = rememberUpdatedState(onValueChange)

    // Keep local slider synchronized with external changes when user is not dragging.
    LaunchedEffect(value, isDragging) {
        if (!isDragging) {
            localValue = value.coerceIn(valueRange.start, valueRange.endInclusive)
            lastEmitted = value
        }
    }

    val minEmitDelta = if (isInteger) 0.5f else 0.08f

    Column(
        modifier = modifier.fillMaxWidth(),
        verticalArrangement = Arrangement.spacedBy(2.dp),
    ) {
        Text(
            text = title,
            color = DashboardPalette.TextSecondary,
            fontSize = 13.sp,
            fontWeight = FontWeight.SemiBold,
        )
        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween,
        ) {
            Slider(
                value = localValue,
                onValueChange = { next ->
                    isDragging = true
                    localValue = next
                    if (abs(next - lastEmitted) >= minEmitDelta) {
                        lastEmitted = next
                        callbackState.value(next)
                    }
                },
                onValueChangeFinished = {
                    isDragging = false
                    lastEmitted = localValue
                    callbackState.value(localValue)
                },
                valueRange = valueRange,
                steps = steps,
                colors = SliderDefaults.colors(
                    thumbColor = DashboardPalette.Accent,
                    activeTrackColor = DashboardPalette.Accent,
                    inactiveTrackColor = DashboardPalette.PanelBorder,
                    activeTickColor = DashboardPalette.Panel,
                    inactiveTickColor = DashboardPalette.TextSecondary,
                ),
                modifier = Modifier.weight(1f),
            )
            Surface(
                shape = RoundedCornerShape(8.dp),
                color = DashboardPalette.Background,
                border = BorderStroke(1.dp, DashboardPalette.PanelBorder),
                modifier = Modifier
                    .padding(start = 10.dp)
                    .clickable { showDialog = true },
            ) {
                Text(
                    text = formatValue(localValue),
                    color = DashboardPalette.Accent,
                    fontSize = 13.sp,
                    fontWeight = FontWeight.SemiBold,
                    textAlign = TextAlign.End,
                    modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp),
                )
            }
        }
        if (hint != null) {
            Text(
                text = hint,
                color = DashboardPalette.TextSecondary.copy(alpha = 0.8f),
                fontSize = 11.sp,
            )
        }
    }

    if (showDialog) {
        NumericInputDialog(
            title = title,
            initialValue = localValue,
            valueRange = valueRange,
            unit = unit,
            isInteger = isInteger,
            onDismiss = { showDialog = false },
            onConfirm = { parsed ->
                localValue = parsed
                lastEmitted = parsed
                callbackState.value(parsed)
                showDialog = false
            },
        )
    }
}

@Composable
private fun NumericInputDialog(
    title: String,
    initialValue: Float,
    valueRange: ClosedFloatingPointRange<Float>,
    unit: String,
    isInteger: Boolean,
    onDismiss: () -> Unit,
    onConfirm: (Float) -> Unit,
) {
    val initialText = if (isInteger) {
        initialValue.roundToInt().toString()
    } else {
        ((initialValue * 10f).roundToInt() / 10f).toString()
    }
    var text by remember(initialText) { mutableStateOf(initialText) }
    var errorMessage by remember { mutableStateOf<String?>(null) }

    val rangeText = if (isInteger) {
        "${valueRange.start.roundToInt()}–${valueRange.endInclusive.roundToInt()} $unit"
    } else {
        "${valueRange.start}–${valueRange.endInclusive} $unit"
    }

    AlertDialog(
        onDismissRequest = onDismiss,
        containerColor = DashboardPalette.Panel,
        title = {
            Text(
                text = "輸入$title",
                color = DashboardPalette.TextPrimary,
                fontSize = 17.sp,
                fontWeight = FontWeight.Bold,
            )
        },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text(
                    text = "允許範圍：$rangeText",
                    color = DashboardPalette.TextSecondary,
                    fontSize = 12.sp,
                )
                OutlinedTextField(
                    value = text,
                    onValueChange = { input ->
                        text = input
                        errorMessage = null
                    },
                    singleLine = true,
                    isError = errorMessage != null,
                    supportingText = errorMessage?.let { msg ->
                        { Text(text = msg, color = DashboardPalette.ShiftRed) }
                    },
                    suffix = { Text(text = unit, color = DashboardPalette.TextSecondary) },
                    keyboardOptions = KeyboardOptions(
                        keyboardType = if (isInteger) KeyboardType.Number else KeyboardType.Decimal,
                    ),
                    colors = OutlinedTextFieldDefaults.colors(
                        focusedBorderColor = DashboardPalette.Accent,
                        unfocusedBorderColor = DashboardPalette.PanelBorder,
                        focusedTextColor = DashboardPalette.TextPrimary,
                        unfocusedTextColor = DashboardPalette.TextPrimary,
                        cursorColor = DashboardPalette.Accent,
                    ),
                    modifier = Modifier.fillMaxWidth(),
                )
            }
        },
        confirmButton = {
            TextButton(
                onClick = {
                    val trimmed = text.trim()
                    val parsed = trimmed.toFloatOrNull()
                    when {
                        parsed == null -> errorMessage = "請輸入有效數字"
                        parsed < valueRange.start || parsed > valueRange.endInclusive ->
                            errorMessage = "數值需介於 $rangeText"
                        else -> onConfirm(parsed)
                    }
                },
            ) {
                Text(text = "套用", color = DashboardPalette.Accent, fontWeight = FontWeight.Bold)
            }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) {
                Text(text = "取消", color = DashboardPalette.TextSecondary)
            }
        },
    )
}

@Composable
private fun TuningSection(
    title: String,
    content: @Composable () -> Unit,
) {
    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Text(
            text = title,
            color = DashboardPalette.TextSecondary,
            fontSize = 13.sp,
            fontWeight = FontWeight.SemiBold,
        )
        Row(
            horizontalArrangement = Arrangement.spacedBy(8.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            content()
        }
    }
}

@Composable
private fun ToggleChip(
    label: String,
    selected: Boolean,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
) {
    Surface(
        onClick = onClick,
        modifier = modifier,
        shape = RoundedCornerShape(10.dp),
        color = if (selected) DashboardPalette.Accent.copy(alpha = 0.22f) else DashboardPalette.Background,
        border = BorderStroke(1.dp, if (selected) DashboardPalette.Accent else DashboardPalette.PanelBorder),
    ) {
        Text(
            text = label,
            color = if (selected) DashboardPalette.Accent else DashboardPalette.TextPrimary,
            fontSize = 14.sp,
            fontWeight = FontWeight.SemiBold,
            textAlign = TextAlign.Center,
            modifier = Modifier.padding(horizontal = 14.dp, vertical = 9.dp),
        )
    }
}

@Preview(showBackground = true, backgroundColor = 0xFF121722, widthDp = 390, heightDp = 1280)
@Composable
private fun TuningSheetContentPreview() {
    TuningSheetContent(
        config = EngineConfig(),
        onConfigChange = {},
    )
}
```

### `app/src/main/java/com/example/engine_note_sim/ui/theme/Color.kt`
```kotlin
package com.example.engine_note_sim.ui.theme

import androidx.compose.ui.graphics.Color

val Purple80 = Color(0xFFD0BCFF)
val PurpleGrey80 = Color(0xFFCCC2DC)
val Pink80 = Color(0xFFEFB8C8)

val Purple40 = Color(0xFF6650a4)
val PurpleGrey40 = Color(0xFF625b71)
val Pink40 = Color(0xFF7D5260)

```

### `app/src/main/java/com/example/engine_note_sim/ui/theme/Theme.kt`
```kotlin
package com.example.engine_note_sim.ui.theme

import android.app.Activity
import android.os.Build
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.dynamicDarkColorScheme
import androidx.compose.material3.dynamicLightColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.platform.LocalContext

private val DarkColorScheme = darkColorScheme(
    primary = Purple80,
    secondary = PurpleGrey80,
    tertiary = Pink80
)

private val LightColorScheme = lightColorScheme(
    primary = Purple40,
    secondary = PurpleGrey40,
    tertiary = Pink40

    /* Other default colors to override
    background = Color(0xFFFFFBFE),
    surface = Color(0xFFFFFBFE),
    onPrimary = Color.White,
    onSecondary = Color.White,
    onTertiary = Color.White,
    onBackground = Color(0xFF1C1B1F),
    onSurface = Color(0xFF1C1B1F),
    */
)

@Composable
fun EnginenotesimTheme(
    darkTheme: Boolean = isSystemInDarkTheme(),
    // Dynamic color is available on Android 12+
    dynamicColor: Boolean = true,
    content: @Composable () -> Unit
) {
    val colorScheme = when {
        dynamicColor && Build.VERSION.SDK_INT >= Build.VERSION_CODES.S -> {
            val context = LocalContext.current
            if (darkTheme) dynamicDarkColorScheme(context) else dynamicLightColorScheme(context)
        }

        darkTheme -> DarkColorScheme
        else -> LightColorScheme
    }

    MaterialTheme(
        colorScheme = colorScheme,
        typography = Typography,
        content = content
    )
}

```

### `app/src/main/java/com/example/engine_note_sim/ui/theme/Type.kt`
```kotlin
package com.example.engine_note_sim.ui.theme

import androidx.compose.material3.Typography
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp

// Set of Material typography styles to start with
val Typography = Typography(
    bodyLarge = TextStyle(
        fontFamily = FontFamily.Default,
        fontWeight = FontWeight.Normal,
        fontSize = 16.sp,
        lineHeight = 24.sp,
        letterSpacing = 0.5.sp
    )
    /* Other default text styles to override
    titleLarge = TextStyle(
        fontFamily = FontFamily.Default,
        fontWeight = FontWeight.Normal,
        fontSize = 22.sp,
        lineHeight = 28.sp,
        letterSpacing = 0.sp
    ),
    labelSmall = TextStyle(
        fontFamily = FontFamily.Default,
        fontWeight = FontWeight.Medium,
        fontSize = 11.sp,
        lineHeight = 16.sp,
        letterSpacing = 0.5.sp
    )
    */
)

```

### `app/src/main/keepRules/rules.keep`
```text
# Add project specific R8 rules here.
# AGP will combine all keep rule files in src/main/keepRules to pass to R8
#
# For more details, see
#   https://d.android.com/r/tools/r8/keep-rules

# If your project uses WebView with JS, uncomment the following
# and specify the fully qualified class name to the JavaScript interface
# class:
#-keepclassmembers class fqcn.of.javascript.interface.for.webview {
#   public *;
#}

# Keep JNI entry points on NativeAudioBridge (names + signatures).
-keepclasseswithmembernames,includedescriptorclasses class com.example.engine_note_sim.audio.NativeAudioBridge {
    native <methods>;
}

```

### `app/src/main/res/values/colors.xml`
```xml
<?xml version="1.0" encoding="utf-8"?>
<resources>
    <color name="purple_200">#FFBB86FC</color>
    <color name="purple_500">#FF6200EE</color>
    <color name="purple_700">#FF3700B3</color>
    <color name="teal_200">#FF03DAC5</color>
    <color name="teal_700">#FF018786</color>
    <color name="black">#FF000000</color>
    <color name="white">#FFFFFFFF</color>
</resources>

```

### `app/src/main/res/values/strings.xml`
```xml
<resources>
    <string name="app_name">engine-note-sim</string>
</resources>

```

### `app/src/main/res/values/themes.xml`
```xml
<?xml version="1.0" encoding="utf-8"?>
<resources>

    <style name="Theme.Enginenotesim" parent="android:Theme.Material.Light.NoActionBar" />
</resources>

```

### `build.gradle.kts`
```kotlin
// Top-level build file where you can add configuration options common to all sub-projects/modules.
plugins {
    alias(libs.plugins.android.application) apply false
    alias(libs.plugins.kotlin.compose) apply false
}

```

### `gradle.properties`
```properties
# Project-wide Gradle settings.
# IDE (e.g. Android Studio) users:
# Gradle settings configured through the IDE *will override*
# any settings specified in this file.
# For more details on how to configure your build environment visit
# http://www.gradle.org/docs/current/userguide/build_environment.html
# Specifies the JVM arguments used for the daemon process.
# The setting is particularly useful for tweaking memory settings.
org.gradle.jvmargs=-Xmx2048m -XX:+UseParallelGC -Dfile.encoding=UTF-8
# Enables parallel execution of tasks across decoupled projects. For more details, visit
# https://developer.android.com/r/tools/gradle-multi-project-decoupled-projects
org.gradle.parallel=true
# Enables parallel model fetching during Gradle Sync in Android Studio.
org.gradle.tooling.parallel=true
# When enabled, the Configuration Cache allows Gradle to skip the configuration
# phase entirely if nothing that affects the build configuration (such as build scripts)
# has changed. Additionally, Gradle applies performance optimizations to task execution.
org.gradle.configuration-cache=true
# When enabled, the Gradle build cache saves and reuses task outputs to speed up builds.
org.gradle.caching=true
# Kotlin code style for this project: "official" or "obsolete":
kotlin.code.style=official

```

### `gradle/gradle-daemon-jvm.properties`
```properties
#This file is generated by updateDaemonJvm
toolchainUrl.FREE_BSD.AARCH64=https\://api.foojay.io/disco/v3.0/ids/cf726b4a1c84b50457225f9bba6d7650/redirect
toolchainUrl.FREE_BSD.X86_64=https\://api.foojay.io/disco/v3.0/ids/fa1e318c287360478e3c83a9a3ef1007/redirect
toolchainUrl.LINUX.AARCH64=https\://api.foojay.io/disco/v3.0/ids/cf726b4a1c84b50457225f9bba6d7650/redirect
toolchainUrl.LINUX.X86_64=https\://api.foojay.io/disco/v3.0/ids/fa1e318c287360478e3c83a9a3ef1007/redirect
toolchainUrl.MAC_OS.AARCH64=https\://api.foojay.io/disco/v3.0/ids/c2dd35c9d0aaf0ba6ad0791320f99dfc/redirect
toolchainUrl.MAC_OS.X86_64=https\://api.foojay.io/disco/v3.0/ids/e5810bd7fd1f8a586644409d395a7e55/redirect
toolchainUrl.UNIX.AARCH64=https\://api.foojay.io/disco/v3.0/ids/cf726b4a1c84b50457225f9bba6d7650/redirect
toolchainUrl.UNIX.X86_64=https\://api.foojay.io/disco/v3.0/ids/fa1e318c287360478e3c83a9a3ef1007/redirect
toolchainUrl.WINDOWS.AARCH64=https\://api.foojay.io/disco/v3.0/ids/7b3c4877c0749019e6805bb61e421497/redirect
toolchainUrl.WINDOWS.X86_64=https\://api.foojay.io/disco/v3.0/ids/d76df094a9cbbabd3b08251f9e61444a/redirect
toolchainVersion=25

```

### `gradle/libs.versions.toml`
```toml
[versions]
agp = "9.5.3"
coreKtx = "1.10.1"
junit = "4.13.2"
junitVersion = "1.1.5"
espressoCore = "3.5.1"
lifecycleRuntimeKtx = "2.11.1"
activityCompose = "1.13.1"
kotlin = "2.2.10"
composeBom = "2026.02.01"
oboe = "1.11.2"

[libraries]
androidx-core-ktx = { group = "androidx.core", name = "core-ktx", version.ref = "coreKtx" }
junit = { group = "junit", name = "junit", version.ref = "junit" }
androidx-junit = { group = "androidx.test.ext", name = "junit", version.ref = "junitVersion" }
androidx-espresso-core = { group = "androidx.test.espresso", name = "espresso-core", version.ref = "espressoCore" }
androidx-lifecycle-runtime-ktx = { group = "androidx.lifecycle", name = "lifecycle-runtime-ktx", version.ref = "lifecycleRuntimeKtx" }
androidx-lifecycle-viewmodel-compose = { group = "androidx.lifecycle", name = "lifecycle-viewmodel-compose", version.ref = "lifecycleRuntimeKtx" }
oboe = { group = "com.google.oboe", name = "oboe", version.ref = "oboe" }
androidx-activity-compose = { group = "androidx.activity", name = "activity-compose", version.ref = "activityCompose" }
androidx-compose-bom = { group = "androidx.compose", name = "compose-bom", version.ref = "composeBom" }
androidx-compose-ui = { group = "androidx.compose.ui", name = "ui" }
androidx-compose-ui-graphics = { group = "androidx.compose.ui", name = "ui-graphics" }
androidx-compose-ui-tooling = { group = "androidx.compose.ui", name = "ui-tooling" }
androidx-compose-ui-tooling-preview = { group = "androidx.compose.ui", name = "ui-tooling-preview" }
androidx-compose-ui-test-manifest = { group = "androidx.compose.ui", name = "ui-test-manifest" }
androidx-compose-ui-test-junit4 = { group = "androidx.compose.ui", name = "ui-test-junit4" }
androidx-compose-material3 = { group = "androidx.compose.material3", name = "material3" }

[plugins]
android-application = { id = "com.android.application", version.ref = "agp" }
kotlin-compose = { id = "org.jetbrains.kotlin.plugin.compose", version.ref = "kotlin" }


```

### `gradle/wrapper/gradle-wrapper.properties`
```properties
#Fri Dec 25 09:23:34 CST 2026
distributionBase=GRADLE_USER_HOME
distributionPath=wrapper/dists
distributionSha256Sum=bbaeb2fef8710818cf0e261201dab964c572f92b942812df0c3620d62a529a01
distributionUrl=https\://services.gradle.org/distributions/gradle-9.6.0-bin.zip
networkTimeout=10000
validateDistributionUrl=true
zipStoreBase=GRADLE_USER_HOME
zipStorePath=wrapper/dists

```

### `project_status.md`
```markdown
# engine-note-sim 專案狀態與待修正清單

> 更新日期：2026-12-25  
> 用途：人類開發者查閱 & AI Agent 接續開發基準（Single Source of Truth）  
> 適用平台與定位：**摩托車角度出發**之 Android 即時引擎音浪模擬器（四衝程 720°、1–6 缸）

---

## 1. 目前架構與技術棧

- **Namespace / App ID**：`com.example.engine_note_sim`
- **Android SDK**：`minSdk = 35`、`compileSdk = 37`、`targetSdk = 37`
- **工具鏈**：AGP `9.5.3`、Gradle `9.6.0`（JVM Toolchain `25`）、Kotlin `2.2.10`、Compose BOM `2026.02.01`
- **原生層**：NDK `30.0.16248370`、CMake `4.4.5`、Oboe `1.11.2`（Prefab）、C++17（`-fno-exceptions -fno-rtti`、`c++_shared`）
- **架構原則**（詳見 `agents.md`）：
  - UI（Compose）與音訊核心分離；低頻設定走 `StateFlow<EngineConfig>` → JNI（`nativeSetConfig` 現共 **20** 參數），高頻遙測走 `withFrameNanos` → 預配置 `FloatArray(520)`，僅於 Draw Phase 讀取。
  - `OboePlayer::onAudioReady` 嚴守零配置、零鎖、零日誌；參數透過 `std::atomic` 與樣本級一階平滑更新。
  - 音質、爆音、延遲相關改動**必須以 USB 實機驗證**（優先有線耳機或內建喇叭）。

---

## 2. 本輪已完成項目（2026-12-25）

| 項目 | 狀態 | 說明與修改檔案 |
|---|---|---|
| 新增「拉轉反應」參數（`revResponse`） | ✅ 完成（離線 C++ 已驗證） | 新增 `EngineConfig.revResponse`（預設 `0.45f`，範圍 `0.0f..1.0f`），在 `TuningSheet` 的「駕駛體感」區塊加入「拉轉反應」滑桿與數值輸入。C++ 以 `revScale = 0.25f + 1.05f * smoothedRevResponse_` 縮放曲軸驅動扭力，不影響引擎煞車力道。涉及：`EngineConfig.kt`、`NativeAudioBridge.kt`、`EngineViewModel.kt`、`TuningSheet.kt`、`EngineSynth.h/.cpp`、`jni_bridge.cpp`。 |
| 修正引擎煞車過強且檔位越高掉轉越快 | ✅ 完成（離線 C++ 已驗證） | ① 移除 `brakeMult = 0.75f` 與 `overrunRpmDrop = 2600 + 2800 * brake` 的高下限，改為 `brakeMult = 0.04f + 2.56f * smoothedEngineBrake_`；② 過轉減速輔助改為同時乘上 `smoothedEngineBrake_` 與 `gearRatioNorm`（1 檔 `1.00` → 6 檔 `0.38`），讓低檔煞車明顯、高檔滑順滑行；③ 空阻係數由 `0.24f` 下調至 `0.14f`；④ 修正收油追蹤 `coupledRpm` 時 `dt * dt` 重複相乘導致離合器打滑區間掉轉異常的計算。涉及：`EngineSynth.cpp`。 |
| 消除小爆音／數位喀噠聲 | ✅ 完成（離線 C++ 已驗證，待實機聽測） | ① `thumpPhase_` 僅在前次衰減完成（`thumpEnv_ < 0.08f`）時重置，消除高轉與多缸脈衝硬截斷爆音；② 新增 `sparkGateSmooth_`（~1.5 ms）平滑斷油週期閘門；③ 新增 `ignitionMix_`（~6 ms）平滑點火開關與 `30 RPM` 切換；④ `ignitionAttackCoef_` 由 `0.22 ms` 放寬至 `0.38 ms` 保留炸裂感並抑制高頻混疊喀噠；⑤ `popBoomPhase_` 僅於 `popEnv_ < 0.05f` 時重置並加入 `popSigSmooth_`（~0.8 ms）起步平滑；⑥ `OboePlayer` 緩衝區由 `framesPerBurst * 2` 提升至 `framesPerBurst * 3` 以降低 Android 實機 xrun 爆音風險。涉及：`EngineSynth.h/.cpp`、`OboePlayer.cpp`。 |
| 保持既有核心音色 | ✅ 保持未動 | 未修改 `ExhaustDsp.h/.cpp`、雙極性點火脈衝波形、脈衝寬度縮放、裂聲／氣流帶通濾波、各缸諧波比例、DC Blocker、主低通與回火合成結構。 |

---

## 3. 既有已完成基礎項目

| 項目 | 狀態 | 關鍵位置 |
|---|---|---|
| 汽缸數限制為 1–6 缸、僅保留四衝程 720° | ✅ 完成 | `EngineConfig.kt`、`EngineSynth.h/.cpp` |
| 曲軸點火角預設（`CrankPreset`） | ✅ 完成 | `EngineConfig.kt` |
| 怠速轉速調整（`900–2500 RPM`） | ✅ 完成 | `EngineConfig.kt`、`TuningSheet.kt`、`EngineSynth.cpp` |
| 雙極性點火激發 + 雙 DC Blocker + 高轉響度補償 | ✅ 完成 | `EngineSynth.h/.cpp` |
| 週期性斷油、連續排氣參數、20k RPM、退檔自動補油與防超轉限幅 | ✅ 完成 | `ExhaustDsp.h/.cpp`、`EngineSynth.h/.cpp` |
| 左側換檔／右側油門、數值直接輸入對話框、回火完整參數化 | ✅ 完成 | `DashboardScreen.kt`、`TuningSheet.kt` |

---

## 4. `nativeSetConfig` 參數表（20 參數）

| # | 參數名稱 | 型別 | 範圍 | 預設值 |
|---:|---|---|---|---|
| 1 | `cylinders` | `Int` | `1..6` | `4` |
| 2 | `ignitionAngles` | `FloatArray` | 0°–720°（最多 6 個） | `[0, 180, 360, 540]` |
| 3 | `defaultGear` | `Int` | `1..6` | `1` |
| 4 | `ignitionEnabled` | `Boolean` | `true/false` | `true` |
| 5 | `redlineRpm` | `Float` | `4000..20000` | `8000` |
| 6 | `idleRpm` | `Float` | `900..2500` | `1300` |
| 7 | **`revResponse`（新增）** | `Float` | `0.0..1.0` | **`0.45`** |
| 8 | `engineBrakeIntensity` | `Float` | `0.0..1.0` | `0.50` |
| 9 | `revLimitFreqHz` | `Float` | `10..25` | `16` |
| 10 | `combustionCrispness` | `Float` | `0.0..1.0` | `0.55` |
| 11 | `exhaustFlow` | `Float` | `0.0..1.0` | `0.45` |
| 12 | `toneThickness` | `Float` | `0.0..1.0` | `0.50` |
| 13 | `exhaustFreqHz` | `Float` | `55..200` | `110` |
| 14 | `exhaustResonance` | `Float` | `0.0..1.0` | `0.45` |
| 15 | `exhaustOpenness` | `Float` | `0.0..1.0` | `0.50` |
| 16 | `backfireEnabled` | `Boolean` | `true/false` | `true` |
| 17 | `backfireFrequency` | `Float` | `0.0..1.0` | `0.45` |
| 18 | `backfireIntensity` | `Float` | `0.0..1.0` | `0.40` |
| 19 | `backfireTone` | `Float` | `0.0..1.0` | `0.45` |
| 20 | `backfireMaxPops` | `Int` | `1..5` | `3` |

---

## 5. 離線 C++ 驗證結果（48 kHz、4 缸直四、紅線 12,000 RPM）

### 5.1 拉轉反應（`revResponse`）1 檔全油門 0.8 秒後轉速
| `revResponse` | 0.8 秒後 RPM | 最大樣本步階 `maxDiff` |
|---:|---:|---:|
| `0.00` (0%) | `3,233 RPM` | `0.097` |
| `0.45` (45%, 預設) | `8,634 RPM` | `0.151` |
| `1.00` (100%) | `12,060 RPM` | `0.182` |

### 5.2 引擎煞車（約 9.5–10.4k RPM 放油門 1.0 秒掉轉）
| 檔位 | `brake = 0.0` | `brake = 0.5` | `brake = 1.0` |
|---|---:|---:|---:|
| 1 檔 | `703 RPM/s` | `1,921 RPM/s` | `3,138 RPM/s` |
| 3 檔 | `615 RPM/s` | `1,626 RPM/s` | `2,640 RPM/s` |
| 6 檔 | `561 RPM/s` | `1,476 RPM/s` | `2,391 RPM/s` |

> ✅ 確認：0% 時可順暢滑行、100% 時具明顯檔煞，且**所有設定下皆符合 1 檔 > 3 檔 > 6 檔**（低檔煞車較強、高檔較弱）。

### 5.3 DC 偏移、交流能量與抗爆音指標
| 場景 | `DC_Mean` | `AC_RMS` | 最大相鄰樣本差 `maxSampleDiff` |
|---|---:|---:|---:|
| 加速 + 紅線斷油（`peak = 11,965 RPM`） | `-0.00193` | `0.3901` | `0.1829` |
| 收油 + 回火連爆（1 秒掉轉 `2,231 RPM`） | — | — | `0.1139` |
| 熄火切換（Ignition OFF） | — | — | `0.0324` |

---

## 6. USB 實機待驗證清單

- [ ] 以 USB 實機（優先有線耳機與內建喇叭）確認日常拉轉、紅線斷油、收油回火與點火開關切換時**無小爆音或 xrun 雜音**。
- [ ] 驗證「拉轉反應」滑桿從 `0%`、`45%`、`100%` 的加速體感差異明顯，且音色與先前版本一致。
- [ ] 驗證「引擎煞車」於 `0%`、`50%`、`100%` 明顯可調，且 1 檔放油掉轉快於 6 檔。
- [ ] 驗證高轉放油與 4→3／6→3 降檔不會卡死在紅線。
- [ ] 確認 `release` 建置通過（`NativeAudioBridge.nativeSetConfig` 簽章與 `rules.keep` 相容）。

```

### `settings.gradle.kts`
```kotlin
pluginManagement {
    repositories {
        google {
            content {
                includeGroupByRegex("com\\.android.*")
                includeGroupByRegex("com\\.google.*")
                includeGroupByRegex("androidx.*")
            }
        }
        mavenCentral()
        gradlePluginPortal()
    }
}
plugins {
    id("org.gradle.toolchains.foojay-resolver-convention") version "1.0.0"
}
dependencyResolutionManagement {
    repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
    repositories {
        google()
        mavenCentral()
    }
}

rootProject.name = "engine-note-sim"
include(":app")

```
