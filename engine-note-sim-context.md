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
  - 主畫面為駕艙儀表板（`Tachometer`、`RpmReadout`、檔位、換檔提示燈、多點觸控 `ThrottleZone` 與升／降檔按鈕）；進階參數與車型預設（GSX-R 系列參考配置）統一放在 `TuningSheet.kt`（`ModalBottomSheet`），避免切換設定時中斷操控與試聽。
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
    - 疊加 **AM 振幅調製燃燒湍流噪聲**、**空濾盒進氣吼聲** 與獨立 **210 Hz 引擎本體結構震動旁路**（繞開尖銳排氣共振）。
  - **排氣共振器（`ExhaustDsp`）**：
    - **4 管非整數比互耦波導**（`{1.0f, 1.37f, 1.79f, 2.23f}`），由 720° 四行程排氣門開啟包絡（`valveOpen`）動態調製回饋反射係數與釋放增益。
    - 搭配帶限非對稱軟失真 `warmExhaustShape`（產生偶次諧波厚度）與 **5 段 2 階 RBJ Biquad 濾波器組**（`headerEq_`、`bodyShelf_`、`chestPeak_`、`howlPeak_`、`pipeLp_`，Direct Form II Transposed 並附 NaN 保護）。
    - 前後端皆須通過 DC blocker 與 `fastTanh` 軟限幅（`masterMakeupGain_ = 1.85f`），避免直流偏移與硬削波破音。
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

- **Kotlin**：遵循 `kotlin.code.style=official`，Compose 元件維持單一職責並提供 `@Preview`。
- **C++**：使用 C++17，標頭檔使用 `#pragma once`，避免例外處理（exceptions）與 RTTI 進入音訊路徑；核心檔案拆分為 `OboePlayer`、`EngineSynth`、`ExhaustDsp` 與 `jni_bridge.cpp`。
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
constexpr float kCycleDeg = 720.0f;
constexpr float kGearRatios[6] = {3.40f, 2.38f, 1.74f, 1.32f, 1.02f, 0.80f};
constexpr float kFinalDrive = 7.8f;
constexpr float kWheelRadius = 0.315f;
constexpr float kVehicleMass = 280.0f;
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

inline float wrap720(float deg) noexcept {
    float d = std::fmod(deg, kCycleDeg);
    if (d < 0.0f) d += kCycleDeg;
    return d;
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
    preExhaustDc_.prepare(28.0f, sr);
    masterDc_.prepare(26.0f, sr);

    throttleSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.020f * sr)), 0.0f, 1.0f);
    gainSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.020f * sr)), 0.0f, 1.0f);
    paramSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.018f * sr)), 0.0f, 1.0f);

    sparkGateSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0025f * sr)), 0.005f, 1.0f);
    combustMixCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0080f * sr)), 0.002f, 1.0f);
    motoringMixCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0250f * sr)), 0.001f, 1.0f);
    popSigSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0020f * sr)), 0.01f, 1.0f);
    ignitionAttackCoef_ = clampf(1.0f - std::exp(-1.0f / (0.00055f * sr)), 0.015f, 1.0f);

    crackHpCoef_ = onePoleHpAlpha(680.0f, sr);
    crackLpCoef_ = onePoleLpCoef(2800.0f, sr);
    flowHpCoef_ = onePoleHpAlpha(620.0f, sr);
    flowLpCoef_ = onePoleLpCoef(2100.0f, sr);
    intakeHpCoef_ = onePoleHpAlpha(750.0f, sr);
    intakeLpCoef_ = onePoleLpCoef(2400.0f, sr);

    blockLpCoef_ = onePoleLpCoef(215.0f, sr);
    motoringLpCoef_ = onePoleLpCoef(360.0f, sr);

    popEnvDecay_ = std::exp(-1.0f / (0.024f * sr));
    popCrackDecay_ = std::exp(-1.0f / (0.0055f * sr));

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
    localHighRpmHowl_ = clampf(cfgHighRpmHowl_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localIntakeRoar_ = clampf(cfgIntakeRoar_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustBass_ = clampf(cfgExhaustBass_.load(std::memory_order_relaxed), 0.0f, 1.0f);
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
    smoothedHighRpmHowl_ = localHighRpmHowl_;
    smoothedIntakeRoar_ = localIntakeRoar_;
    smoothedExhaustBass_ = localExhaustBass_;
    smoothedBackfireFreq_ = localBackfireFrequency_;
    smoothedBackfireIntensity_ = localBackfireIntensity_;
    smoothedBackfireTone_ = localBackfireTone_;

    sparkGateSmooth_ = 1.0f;
    combustMix_ = 1.0f;
    motoringMix_ = 1.0f;
    popSigSmooth_ = 0.0f;
    masterMakeupGain_ = 1.80f;

    const float initPopLpHz = 420.0f * std::pow(1800.0f / 420.0f, smoothedBackfireTone_);
    popLpCoef_ = onePoleLpCoef(initPopLpHz, sr);

    rpm_ = localIdleRpm_;
    speedMps_ = 0.0f;
    gear_ = localDefaultGear_;
    prevGear_ = localDefaultGear_;
    shiftBlendTimer_ = 0.0f;
    clutchLocked_ = false;
    lastShiftWasDownshift_ = false;
    shiftTargetRpm_ = 0.0f;
    shiftTargetTimer_ = 0.0f;
    autoBlipTimer_ = 0.0f;
    autoBlipDuration_ = 0.18f;
    autoBlipPeak_ = 0.72f;
    upshiftDipTimer_ = 0.0f;
    upshiftRecoveryTarget_ = 0.0f;
    upshiftRecoveryRate_ = 1.0f;

    revLimitActive_ = false;
    revLimitGateOpen_ = true;
    prevRevLimitGateOpen_ = true;
    revLimitPhase_ = 0.0f;
    mechOverRevTimer_ = 0.0f;
    overRevPopsLeft_ = 0;
    overRevPopCooldown_ = 0.0f;
    backfireUiHoldSamples_ = 0;
    blockLpState_ = 0.0f;
    motoringLpState_ = 0.0f;
    turbLpState_ = 0.0f;
    controlCounter_ = 0;

    crankAngle_ = 0.0;
    for (int i = 0; i < kMaxCylinders; ++i) cylJitter_[i] = 1.0f;

    ignitionFast_ = 0.0f;
    ignitionSlow_ = 0.0f;
    ignitionSmooth_ = 0.0f;
    pulseJitterDecay_ = 1.0f;

    thumpPhase_ = 0.0f;
    thumpEnv_ = 0.0f;
    thumpFreqHz_ = 110.0f;

    crackEnv_ = 0.0f;
    crackHpPrevIn_ = 0.0f;
    crackHpState_ = 0.0f;
    crackLpState_ = 0.0f;

    flowHpPrevIn_ = 0.0f;
    flowHpState_ = 0.0f;
    flowLpState_ = 0.0f;
    flowPulseEnv_ = 0.0f;

    intakeHpPrevIn_ = 0.0f;
    intakeHpState_ = 0.0f;
    intakeLpState_ = 0.0f;

    // 256-sample asymmetric combustion pressure pulse (sharp rise, smooth blowdown tail).
    {
        double sum = 0.0;
        for (int i = 0; i < kCombustionTableSize; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kCombustionTableSize);
            const float rise = 1.0f - std::exp(-t * 20.0f);
            const float decay = std::exp(-t * 4.8f);
            const float window = std::sin(kPi * t);
            const float val = rise * decay * (0.65f + 0.35f * window) *
                              (1.0f + 0.28f * std::sin(kTwoPi * t * 2.0f));
            combustionTable_[i] = val;
            sum += val;
        }
        const float mean = static_cast<float>(sum / static_cast<double>(kCombustionTableSize));
        float maxAbs = 0.001f;
        for (int i = 0; i < kCombustionTableSize; ++i) {
            combustionTable_[i] -= mean;
            if (std::fabs(combustionTable_[i]) > maxAbs) maxAbs = std::fabs(combustionTable_[i]);
        }
        for (int i = 0; i < kCombustionTableSize; ++i) {
            combustionTable_[i] /= maxAbs;
        }
    }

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

float EngineSynth::lookupCombustion(float normPhase) const noexcept {
    const float clamped = clampf(normPhase, 0.0f, 0.9999f);
    const float pos = clamped * static_cast<float>(kCombustionTableSize - 1);
    const int i0 = static_cast<int>(pos);
    const int i1 = std::min(i0 + 1, kCombustionTableSize - 1);
    const float frac = pos - static_cast<float>(i0);
    return combustionTable_[i0] + (combustionTable_[i1] - combustionTable_[i0]) * frac;
}

void EngineSynth::setConfig(int cylinders, const float* ignitionAnglesDeg, int angleCount,
                            int defaultGear, bool ignitionEnabled, float redlineRpm,
                            float idleRpm, float revResponse, float engineBrakeIntensity,
                            float revLimitFreqHz, float combustionCrispness,
                            float exhaustFlow, float toneThickness, float exhaustFreqHz,
                            float exhaustResonance, float exhaustOpenness,
                            float highRpmHowl, float intakeRoar, float exhaustBass,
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
    cfgHighRpmHowl_.store(clampf(highRpmHowl, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgIntakeRoar_.store(clampf(intakeRoar, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgExhaustBass_.store(clampf(exhaustBass, 0.0f, 1.0f), std::memory_order_relaxed);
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
                                  ? wrap720(cfgIgnitionAngles_[i].load(std::memory_order_relaxed))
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
    localHighRpmHowl_ = clampf(cfgHighRpmHowl_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localIntakeRoar_ = clampf(cfgIntakeRoar_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustBass_ = clampf(cfgExhaustBass_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireEnabled_ = cfgBackfireEnabled_.load(std::memory_order_relaxed);
    localBackfireFrequency_ =
            clampf(cfgBackfireFrequency_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireIntensity_ =
            clampf(cfgBackfireIntensity_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireTone_ = clampf(cfgBackfireTone_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireMaxPops_ = clampi(cfgBackfireMaxPops_.load(std::memory_order_relaxed), 1, 5);
}

float EngineSynth::torqueFactor(float rpm) const noexcept {
    if (rpm < 2000.0f) return 0.78f + 0.12f * (rpm / 2000.0f);
    if (rpm < 9500.0f) {
        const float t = (rpm - 2000.0f) / 7500.0f;
        return 0.90f + 0.10f * std::sin(0.5f * kPi * t);
    }
    if (rpm < 15500.0f) {
        return 1.00f - 0.10f * ((rpm - 9500.0f) / 6000.0f);
    }
    if (rpm < 20000.0f) {
        return 0.90f - 0.14f * ((rpm - 15500.0f) / 4500.0f);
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
    const float safetyMaxRpm = std::min(30000.0f, std::max(redline * 1.65f, 26000.0f));
    const bool throttleClosed = (effThrottle < 0.04f);
    const float revScale = 0.25f + 1.05f * smoothedRevResponse_;

    if (gear_ != prevGear_ && prevGear_ >= 1 && gear_ >= 1) {
        const float wheelRpm = (speedMps_ / (kTwoPi * kWheelRadius)) * 60.0f;
        const float oldRatio = kGearRatios[prevGear_ - 1] * kFinalDrive;
        const float newRatio = kGearRatios[gear_ - 1] * kFinalDrive;
        const float stepFactor = newRatio / std::max(oldRatio, 0.1f);
        const float projectedCoupledRpm = wheelRpm * newRatio;
        const bool isDownshift = (gear_ < prevGear_);

        if (isDownshift) {
            const float ratioTarget = std::max(projectedCoupledRpm, rpm_ * stepFactor);
            shiftTargetRpm_ = clampf(ratioTarget, idleRpm, safetyMaxRpm * 0.95f);
            shiftTargetTimer_ = 0.13f;
            if (projectedCoupledRpm > redline) {
                revLimitActive_ = true;
                autoBlipTimer_ = 0.0f;
            } else if (ignitionEnabled && smoothedThrottle_ < 0.35f &&
                       projectedCoupledRpm < redline * 0.98f) {
                const float rpmFactor =
                        clampf((std::max(rpm_, projectedCoupledRpm) - idleRpm) / 9000.0f, 0.0f, 1.0f);
                autoBlipDuration_ = 0.16f + 0.05f * rpmFactor;
                autoBlipTimer_ = autoBlipDuration_;
                autoBlipPeak_ = 0.62f + 0.26f * rpmFactor;
            } else {
                autoBlipTimer_ = 0.0f;
            }
            upshiftDipTimer_ = 0.0f;
            shiftBlendTimer_ = 0.13f;
            lastShiftWasDownshift_ = true;
        } else {
            autoBlipTimer_ = 0.0f;
            if (ignitionEnabled && effThrottle < 0.18f && rpm_ <= idleRpm + 260.0f) {
                upshiftDipTimer_ = 0.12f + 0.03f * static_cast<float>(gear_ - 1);
                upshiftRecoveryTarget_ = idleRpm;
                upshiftRecoveryRate_ =
                        clampf(2200.0f - 250.0f * static_cast<float>(gear_ - 1), 800.0f, 2200.0f);
                shiftTargetRpm_ = std::max(
                        idleRpm * 0.72f,
                        rpm_ * (0.76f + 0.12f * clampf(stepFactor, 0.55f, 0.90f)));
                shiftTargetTimer_ = 0.08f;
            } else {
                const float ratioTarget = std::max(
                        idleRpm * 0.85f,
                        std::min(rpm_ * stepFactor, std::max(projectedCoupledRpm, rpm_ * stepFactor)));
                shiftTargetRpm_ = clampf(ratioTarget, idleRpm * 0.85f, safetyMaxRpm * 0.95f);
                shiftTargetTimer_ = 0.12f;
                upshiftDipTimer_ = 0.0f;
            }
            shiftBlendTimer_ = 0.12f;
            lastShiftWasDownshift_ = false;
        }
        clutchLocked_ = false;
        prevGear_ = gear_;
    } else if (gear_ != prevGear_) {
        prevGear_ = gear_;
        clutchLocked_ = false;
        shiftTargetTimer_ = 0.0f;
    }

    if (shiftTargetTimer_ > 0.0f) shiftTargetTimer_ = std::max(0.0f, shiftTargetTimer_ - dt);
    if (shiftBlendTimer_ > 0.0f) shiftBlendTimer_ = std::max(0.0f, shiftBlendTimer_ - dt);

    if (!ignitionEnabled) {
        revLimitActive_ = false;
        revLimitGateOpen_ = true;
        prevRevLimitGateOpen_ = true;
        revLimitPhase_ = 0.0f;
    } else if (rpm_ >= redline) {
        revLimitActive_ = true;
    } else if (revLimitActive_ && rpm_ <= redline - 240.0f) {
        revLimitActive_ = false;
        revLimitGateOpen_ = true;
        prevRevLimitGateOpen_ = true;
        revLimitPhase_ = 0.0f;
    }

    const bool mechOverRev = (rpm_ > redline + 120.0f);
    if (overRevPopCooldown_ > 0.0f) overRevPopCooldown_ = std::max(0.0f, overRevPopCooldown_ - dt);
    if (mechOverRev) {
        if (mechOverRevTimer_ <= 0.0f) {
            overRevPopsLeft_ = clampi(localBackfireMaxPops_, 1, 3);
            overRevPopCooldown_ = 0.015f;
        }
        mechOverRevTimer_ += dt;
    } else {
        mechOverRevTimer_ = 0.0f;
        overRevPopsLeft_ = 0;
        overRevPopCooldown_ = 0.0f;
    }

    if (revLimitActive_) {
        prevRevLimitGateOpen_ = revLimitGateOpen_;
        if (mechOverRev) {
            revLimitGateOpen_ = false;
            const bool canInitialPop = (overRevPopsLeft_ > 0 && overRevPopCooldown_ <= 0.0f);
            const bool canSporadicPop =
                    (mechOverRevTimer_ >= 0.32f && overRevPopCooldown_ <= 0.0f &&
                     smoothedBackfireFreq_ > 0.08f &&
                     (nextLcg() & 0xFFu) < static_cast<uint32_t>(4 + 14 * smoothedBackfireFreq_));
            if ((canInitialPop || canSporadicPop) &&
                localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.05f && popEnv_ < 0.16f) {
                popBoomPhase_ = 0.0f;
                popEnv_ = 0.50f + 0.42f * smoothedBackfireIntensity_;
                popCrackEnv_ = 0.72f + 0.28f * smoothedBackfireIntensity_;
                popBoomFreqHz_ = 165.0f + 55.0f * smoothedBackfireTone_;
                popHoldTarget_ = static_cast<int>(0.055f * static_cast<float>(sampleRate_));
                popHoldSamples_ = popHoldTarget_;
                backfireUiHoldSamples_ = static_cast<int>(0.145f * static_cast<float>(sampleRate_));
                if (canInitialPop) {
                    --overRevPopsLeft_;
                    overRevPopCooldown_ = 0.085f + 0.035f * static_cast<float>(nextLcg() & 1u);
                } else {
                    overRevPopCooldown_ = 0.16f + 0.12f * static_cast<float>(nextLcg() & 3u) * 0.25f;
                }
            }
        } else {
            revLimitPhase_ += smoothedRevLimitFreqHz_ * dt;
            if (revLimitPhase_ >= 1.0f) revLimitPhase_ -= std::floor(revLimitPhase_);
            revLimitGateOpen_ = (revLimitPhase_ < 0.36f);
        }

        if (!mechOverRev && prevRevLimitGateOpen_ && !revLimitGateOpen_ && !throttleClosed &&
            localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.08f && popEnv_ < 0.14f) {
            if ((nextLcg() & 3u) < 2u) {
                popBoomPhase_ = 0.0f;
                popEnv_ = 0.26f + 0.30f * smoothedBackfireIntensity_;
                popCrackEnv_ = 0.45f + 0.38f * smoothedBackfireIntensity_;
                popBoomFreqHz_ = 155.0f + 45.0f * smoothedBackfireTone_;
                popHoldTarget_ = static_cast<int>(0.042f * static_cast<float>(sampleRate_));
                popHoldSamples_ = popHoldTarget_;
                backfireUiHoldSamples_ = static_cast<int>(0.125f * static_cast<float>(sampleRate_));
            }
        }
    } else {
        revLimitGateOpen_ = true;
        prevRevLimitGateOpen_ = true;
    }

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
                if (rpm_ < idleRpm * 0.96f && throttleClosed) rpm_ = idleRpm * 0.96f;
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
        const float gearRatioNorm = kGearRatios[gear_ - 1] / kGearRatios[0];
        const float brakeMult = 0.04f + 2.56f * smoothedEngineBrake_;
        const float effectiveClosedFactor = (mechOverRev || !ignitionEnabled) ? 1.0f : (1.0f - effThrottle);

        float force = torque * ratio * kDrivetrainEff / kWheelRadius;
        if (force > 5200.0f) force = 5200.0f;
        if (revLimitActive_ && rpm_ >= redline) force = 0.0f;

        const float drag = 0.14f * speedMps_ * speedMps_;
        const float rolling = speedMps_ > 0.05f ? 32.0f : 0.0f;
        const float engineBrakeForce =
                (speedMps_ > 0.05f)
                        ? (friction * ratio * (0.95f * brakeMult) / kWheelRadius) *
                                  effectiveClosedFactor
                        : 0.0f;

        float accel = (force - (drag + rolling + engineBrakeForce)) / kVehicleMass;

        if ((throttleClosed || mechOverRev || !ignitionEnabled) && speedMps_ > 0.05f) {
            const float rpmRatio =
                    clampf((rpm_ - idleRpm) / std::max(redline - idleRpm, 1000.0f), 0.0f, 1.5f);
            float overrunRpmDrop = 0.0f;
            if (smoothedEngineBrake_ > 0.01f) {
                overrunRpmDrop =
                        (2400.0f * smoothedEngineBrake_) * gearRatioNorm * (0.45f + 0.70f * rpmRatio);
            }
            if (mechOverRev) {
                overrunRpmDrop = std::max(overrunRpmDrop, 1500.0f * (0.5f + 0.5f * gearRatioNorm));
            }
            if (overrunRpmDrop > 0.0f) {
                const float overrunSpeedDrop =
                        (overrunRpmDrop / 60.0f) * (kTwoPi * kWheelRadius) / ratio;
                accel = std::min(accel, -overrunSpeedDrop);
            }
        }

        speedMps_ = std::max(0.0f, speedMps_ + accel * dt);

        const float wheelRpm = (speedMps_ / (kTwoPi * kWheelRadius)) * 60.0f;
        const float coupledRpm = wheelRpm * ratio;

        if (!ignitionEnabled) {
            clutchLocked_ = false;
            rpm_ = rpm_ - (2400.0f + 1200.0f * smoothedEngineBrake_) * dt;
        } else if (shiftTargetTimer_ > 0.0f) {
            const float rampRate = lastShiftWasDownshift_ ? 22.0f : 20.0f;
            rpm_ += (shiftTargetRpm_ - rpm_) * std::min(1.0f, rampRate * dt);
            if (lastShiftWasDownshift_ && rpm_ >= redline) revLimitActive_ = true;
            if (std::fabs(shiftTargetRpm_ - rpm_) < 45.0f) shiftTargetTimer_ = 0.0f;
        } else if (upshiftDipTimer_ > 0.0f && throttleClosed && ignitionEnabled) {
            upshiftDipTimer_ = std::max(0.0f, upshiftDipTimer_ - dt);
            if (rpm_ < upshiftRecoveryTarget_) {
                rpm_ = std::min(upshiftRecoveryTarget_, rpm_ + upshiftRecoveryRate_ * dt);
            }
        } else if (throttleClosed && rpm_ > idleRpm + 80.0f) {
            if (rpm_ > coupledRpm + 60.0f) {
                const float dropPerSec =
                        (900.0f + 2600.0f * smoothedEngineBrake_) * (0.6f + 0.4f * gearRatioNorm);
                rpm_ = std::max(idleRpm, std::max(coupledRpm, rpm_ - dropPerSec * dt));
            } else {
                const float target = std::max(idleRpm, coupledRpm);
                rpm_ += (target - rpm_) * std::min(1.0f, 20.0f * dt);
            }
            if (coupledRpm < idleRpm) clutchLocked_ = false;
        } else {
            if (coupledRpm < idleRpm * 0.94f && effThrottle < 0.05f) clutchLocked_ = false;
            if (!clutchLocked_ && shiftBlendTimer_ <= 0.0f &&
                coupledRpm >= std::max(idleRpm, rpm_ - 120.0f)) {
                clutchLocked_ = true;
            }

            if (clutchLocked_) {
                rpm_ += (coupledRpm - rpm_) * std::min(1.0f, 24.0f * dt);
            } else if (coupledRpm > rpm_ + 40.0f && shiftBlendTimer_ > 0.0f) {
                rpm_ += (coupledRpm - rpm_) * std::min(1.0f, 26.0f * dt);
                if (coupledRpm - rpm_ < 60.0f) clutchLocked_ = true;
            } else {
                const float gIdx = static_cast<float>(gear_ - 1);
                const float slipInertia = 0.062f + 0.024f * gIdx + 0.0032f * gIdx * gIdx;
                const float gearLoadDrag =
                        (12.0f * gIdx) *
                        (0.35f + 0.65f * clampf(rpm_ / std::max(redline, 1000.0f), 0.0f, 1.0f));
                const float clutchDrag = clampf((rpm_ - coupledRpm) * 0.012f, 0.0f, 55.0f) *
                                         (0.18f * (1.0f - effThrottle));
                const float netTorque = torque - friction * 0.65f - clutchDrag - gearLoadDrag;
                float dRpm = (netTorque / slipInertia) * (60.0f / kTwoPi) * dt;

                const float maxNaturalDropPerSec =
                        (750.0f + 2200.0f * smoothedEngineBrake_) * (0.55f + 0.45f * gearRatioNorm);
                if (dRpm < -maxNaturalDropPerSec * dt && rpm_ > coupledRpm + 80.0f) {
                    dRpm = -maxNaturalDropPerSec * dt;
                }

                float nextRpm = rpm_ + dRpm;
                if (shiftBlendTimer_ > 0.0f && (!lastShiftWasDownshift_ || coupledRpm > nextRpm)) {
                    nextRpm += (coupledRpm - nextRpm) * std::min(1.0f, 18.0f * dt);
                }
                if (nextRpm < coupledRpm) nextRpm = coupledRpm;
                if (nextRpm < idleRpm) nextRpm = idleRpm;
                rpm_ = nextRpm;
            }
        }
    }

    rpm_ = clampf(rpm_, 0.0f, safetyMaxRpm);
}

void EngineSynth::render(float* interleavedOut, int32_t numFrames) noexcept {
    if (interleavedOut == nullptr || numFrames <= 0) return;
    if (!prepared_) {
        const int ch = channelCount_ > 0 ? channelCount_ : 1;
        for (int32_t i = 0; i < numFrames * ch; ++i) interleavedOut[i] = 0.0f;
        return;
    }

    applyConfigIfChanged();

    throttleTarget_ = clampf(ctlThrottle_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    masterGainTarget_ = clampf(ctlMasterGain_.load(std::memory_order_relaxed), 0.0f, 1.0f);

    const float sr = static_cast<float>(sampleRate_);
    const float dt = 1.0f / sr;
    const int32_t channels = channelCount_;

    for (int32_t frame = 0; frame < numFrames; ++frame) {
        smoothedThrottle_ += throttleSmoothCoef_ * (throttleTarget_ - smoothedThrottle_);
        smoothedGain_ += gainSmoothCoef_ * (masterGainTarget_ - smoothedGain_);
        smoothedRevResponse_ += paramSmoothCoef_ * (localRevResponse_ - smoothedRevResponse_);
        smoothedEngineBrake_ += paramSmoothCoef_ * (localEngineBrakeIntensity_ - smoothedEngineBrake_);
        smoothedRevLimitFreqHz_ += paramSmoothCoef_ * (localRevLimitFreqHz_ - smoothedRevLimitFreqHz_);
        smoothedCombustionCrispness_ +=
                paramSmoothCoef_ * (localCombustionCrispness_ - smoothedCombustionCrispness_);
        smoothedExhaustFlow_ += paramSmoothCoef_ * (localExhaustFlow_ - smoothedExhaustFlow_);
        smoothedToneThickness_ += paramSmoothCoef_ * (localToneThickness_ - smoothedToneThickness_);
        smoothedHighRpmHowl_ += paramSmoothCoef_ * (localHighRpmHowl_ - smoothedHighRpmHowl_);
        smoothedIntakeRoar_ += paramSmoothCoef_ * (localIntakeRoar_ - smoothedIntakeRoar_);
        smoothedExhaustBass_ += paramSmoothCoef_ * (localExhaustBass_ - smoothedExhaustBass_);
        smoothedBackfireFreq_ += paramSmoothCoef_ * (localBackfireFrequency_ - smoothedBackfireFreq_);
        smoothedBackfireIntensity_ +=
                paramSmoothCoef_ * (localBackfireIntensity_ - smoothedBackfireIntensity_);
        smoothedBackfireTone_ += paramSmoothCoef_ * (localBackfireTone_ - smoothedBackfireTone_);

        float autoBlipEnv = 0.0f;
        if (autoBlipTimer_ > 0.0f) {
            const float norm = 1.0f - (autoBlipTimer_ / std::max(autoBlipDuration_, 0.001f));
            const float shaped = (norm < 0.18f) ? (norm / 0.18f) : (1.0f - (norm - 0.18f) / 0.82f);
            autoBlipEnv = autoBlipPeak_ * clampf(shaped, 0.0f, 1.0f);
            autoBlipTimer_ = std::max(0.0f, autoBlipTimer_ - dt);
        }

        const float effThrottle = clampf(std::max(smoothedThrottle_, autoBlipEnv), 0.0f, 1.0f);
        const float rpmNormClamped = clampf(rpm_ / 18000.0f, 0.0f, 1.0f);

        if (controlCounter_ <= 0) {
            controlCounter_ = kControlTickSamples;
            const bool ignitionEnabled =
                    localCfgIgnition_ && ctlIgnitionEnabled_.load(std::memory_order_relaxed);
            gear_ = clampi(ctlGear_.load(std::memory_order_relaxed), 0, kNumGears);
            updatePhysics(effThrottle, ignitionEnabled);

            exhaust_.setParams(localExhaustFreqHz_, localExhaustResonance_,
                               localExhaustOpenness_, localCylinders_,
                               smoothedHighRpmHowl_, smoothedExhaustBass_,
                               rpmNormClamped, smoothedToneThickness_, effThrottle);

            const float popLpHz = 420.0f * std::pow(1800.0f / 420.0f, smoothedBackfireTone_);
            popLpCoef_ = onePoleLpCoef(popLpHz, sr);

            if (!localBackfireEnabled_ || smoothedBackfireIntensity_ <= 0.001f ||
                smoothedBackfireFreq_ <= 0.001f) {
                if (!localBackfireEnabled_) {
                    multiPopCount_ = 0;
                    popEnv_ = 0.0f;
                    popCrackEnv_ = 0.0f;
                    popHoldSamples_ = 0;
                    backfireUiHoldSamples_ = 0;
                }
            } else if (ignitionEnabled && !revLimitActive_ && effThrottle < 0.08f &&
                       rpm_ > 3000.0f && popEnv_ < 0.12f) {
                const float prob = 0.0006f + 0.0080f * smoothedBackfireFreq_;
                if ((nextLcg() & 0xFFFFu) < static_cast<uint32_t>(prob * 65536.0f)) {
                    const float intensity = smoothedBackfireIntensity_;
                    popBoomPhase_ = 0.0f;
                    popEnv_ = 0.48f + 0.48f * intensity;
                    popCrackEnv_ = 0.55f + 0.45f * intensity;
                    popBoomFreqHz_ = 125.0f + 55.0f * smoothedBackfireTone_;
                    popHoldTarget_ = static_cast<int>(0.075f * sr);
                    popHoldSamples_ = popHoldTarget_;
                    backfireUiHoldSamples_ = static_cast<int>(0.145f * sr);
                    const int maxPops = clampi(localBackfireMaxPops_, 1, 5);
                    if (maxPops > 1) {
                        const uint32_t thresh =
                                static_cast<uint32_t>(4.0f + smoothedBackfireFreq_ * 10.0f);
                        if ((nextLcg() & 15u) < thresh) {
                            multiPopCount_ = 1 + static_cast<int>(
                                                         nextLcg() %
                                                         static_cast<uint32_t>(maxPops - 1));
                            multiPopDelay_ = static_cast<int>(
                                    (0.048f + 0.025f * static_cast<float>(nextLcg() & 3u)) * sr);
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
                     (backfireUiHoldSamples_ > 0 || popHoldSamples_ > 0 || popEnv_ > 0.08f))
                            ? 1
                            : 0,
                    std::memory_order_relaxed);
        }
        --controlCounter_;

        const bool ignitionEnabled =
                localCfgIgnition_ && ctlIgnitionEnabled_.load(std::memory_order_relaxed);
        const bool sparkAllowed = ignitionEnabled && (!revLimitActive_ || revLimitGateOpen_);
        const bool isOverRevAudio = ignitionEnabled && (rpm_ > localRedlineRpm_ + 100.0f);

        const float gateTarget = sparkAllowed ? 1.0f : (isOverRevAudio ? 0.65f : 0.0f);
        sparkGateSmooth_ += sparkGateSmoothCoef_ * (gateTarget - sparkGateSmooth_);

        // Separate combustion (stops when ignition OFF) vs mechanical/pumping (continues while spinning).
        const float combustTarget = (ignitionEnabled && rpm_ > 30.0f) ? 1.0f : 0.0f;
        combustMix_ += combustMixCoef_ * (combustTarget - combustMix_);
        const float motorTarget = (rpm_ > 60.0f) ? 1.0f : 0.0f;
        motoringMix_ += motoringMixCoef_ * (motorTarget - motoringMix_);

        // ---- Crank angle advance (with subtle speed ripple on 1-2 cyl for authentic thump) ----
        const float rippleAmt = (localCylinders_ == 1)
                                        ? 0.055f * (1.0f - 0.65f * rpmNormClamped)
                                        : (localCylinders_ == 2 ? 0.022f * (1.0f - 0.65f * rpmNormClamped) : 0.0f);
        const float speedRipple = 1.0f + rippleAmt * std::sin(static_cast<float>(crankAngle_) * (kPi / 180.0f));
        const double prevAngle = crankAngle_;
        double curAngle = prevAngle +
                          (static_cast<double>(rpm_) * static_cast<double>(speedRipple) / 60.0) *
                                  static_cast<double>(kCycleDeg) * static_cast<double>(dt);
        if (curAngle >= static_cast<double>(kCycleDeg)) {
            curAngle = std::fmod(curAngle, static_cast<double>(kCycleDeg));
        }
        if (curAngle < 0.0) curAngle = 0.0;
        crankAngle_ = curAngle;

        const float cylinders = static_cast<float>(std::max(1, localCylinders_));
        const float firingFreq = std::max((rpm_ / 60.0f) * cylinders * 0.5f, 4.0f);
        const float firingInterval = 1.0f / firingFreq;

        // ---- Per-cylinder pulse train & exhaust-valve modulation (fixes uneven crank angles!) ----
        const float pulseWindowDeg = (localCylinders_ == 1) ? 105.0f :
                                     (localCylinders_ == 2) ? 118.0f :
                                     (localCylinders_ == 3) ? 128.0f : 138.0f;
        const float valveWindowDeg = 190.0f;
        // Sharpness shapes the actual combustion pressure rise (not just white noise).
        const float crispPow = 1.45f - 0.72f * smoothedCombustionCrispness_;

        float perCylCombust = 0.0f;
        float perCylMotoring = 0.0f;
        float valveOpenSum = 0.0f;
        float fired = 0.0f;
        const int activeCyls = (localAngleCount_ > 0) ? localAngleCount_ : localCylinders_;
        const float cylNorm = 1.0f / std::sqrt(static_cast<float>(std::max(1, activeCyls)));

        for (int i = 0; i < activeCyls; ++i) {
            const float fireAngle = (localAngleCount_ > 0)
                                            ? localAngles_[i]
                                            : (static_cast<float>(i) * (kCycleDeg / static_cast<float>(activeCyls)));
            bool crossed;
            if (curAngle >= prevAngle) {
                crossed = (static_cast<double>(fireAngle) > prevAngle &&
                           static_cast<double>(fireAngle) <= curAngle);
            } else {
                crossed = (static_cast<double>(fireAngle) > prevAngle ||
                           static_cast<double>(fireAngle) <= curAngle);
            }
            if (crossed) {
                fired += 1.0f;
                cylJitter_[i] = 0.90f + 0.20f * (static_cast<float>(nextLcg() & 0xFFu) / 255.0f);
            }

            const float relDeg = wrap720(static_cast<float>(curAngle) - fireAngle);

            // Exhaust valve opening envelope (properly in 0..720 degrees, per cylinder!).
            if (relDeg < valveWindowDeg) {
                const float vn = relDeg / valveWindowDeg;
                valveOpenSum += std::sin(vn * kPi);
            }

            // Active cylinder combustion & motoring pumping pulse.
            if (relDeg < pulseWindowDeg) {
                const float u = relDeg / pulseWindowDeg;
                const float envWin = std::sin(u * kPi);
                const float rawTbl = lookupCombustion(std::pow(u, crispPow));
                const float cylGain = cylAsym_[i & 7] * cylJitter_[i];
                // Subtle cylinder-synced harmonic shimmer scaled with highRpmHowl & RPM.
                const float howlAmt = smoothedHighRpmHowl_ * rpmNormClamped * (localCylinders_ == 1 ? 0.14f : 0.36f);
                const float shimmer = std::sin(kTwoPi * u * 3.0f) * envWin * howlAmt;
                perCylCombust += (rawTbl * envWin + shimmer) * cylGain;

                // Air compression/vent pumping pulse (alive even when ignition is OFF!).
                perCylMotoring += (std::sin(u * kTwoPi) * envWin * 0.65f + envWin * envWin * 0.35f) *
                                  cylAsym_[i & 7];
            }
        }
        const float valveOpen = clampf(valveOpenSum * 0.85f, 0.0f, 1.0f);

        // Spark-triggered impulse & low-mid body thump (retains crisp single-cyl crest factor).
        if (fired > 0.0f && (sparkAllowed || isOverRevAudio) && combustMix_ > 0.02f) {
            const float f = std::min(fired, 2.0f);
            const float ampJitter = 0.90f + 0.20f * (static_cast<float>(nextLcg() & 0xFFu) / 255.0f);
            pulseJitterDecay_ = 0.92f + 0.16f * (static_cast<float>(nextLcg() & 0xFFu) / 255.0f);

            ignitionFast_ = std::min(ignitionFast_ + 0.78f * f * ampJitter, 1.65f);
            ignitionSlow_ = std::min(ignitionSlow_ + 0.42f * f * ampJitter, 1.05f);

            // Re-trigger thump phase for crisp uneven firing rhythm on twins/triples.
            if (localCylinders_ <= 3 || thumpEnv_ < 0.25f) {
                thumpPhase_ = 0.0f;
            }
            thumpEnv_ = std::min(thumpEnv_ + 0.72f * f * ampJitter, 1.25f);
            thumpFreqHz_ = (localCylinders_ == 1)
                                   ? (72.0f + 58.0f * rpmNormClamped)
                                   : (92.0f + 130.0f * rpmNormClamped);

            crackEnv_ = std::min(crackEnv_ + 0.65f * f * ampJitter, 1.15f);
            flowPulseEnv_ = std::min(flowPulseEnv_ + 0.85f * f, 1.15f);
        }

        const float widthScale = (localCylinders_ == 1) ? 0.11f :
                                 (localCylinders_ == 2) ? 0.14f : 0.18f;
        const float fastTau = clampf(firingInterval * widthScale * pulseJitterDecay_, 0.00030f, 0.0038f);
        const float slowTau = clampf(fastTau * 2.2f, 0.00070f, 0.0090f);
        ignitionFast_ *= std::exp(-dt / fastTau);
        ignitionSlow_ *= std::exp(-dt / slowTau);

        const float rawBipolar = ignitionFast_ - ignitionSlow_;
        ignitionSmooth_ += ignitionAttackCoef_ * (rawBipolar - ignitionSmooth_);

        const float thumpTau = clampf(firingInterval * (localCylinders_ == 1 ? 0.20f : 0.26f),
                                      0.0007f, 0.0082f);
        thumpEnv_ *= std::exp(-dt / thumpTau);
        thumpPhase_ += thumpFreqHz_ * dt;
        if (thumpPhase_ >= 1.0f) thumpPhase_ -= std::floor(thumpPhase_);
        const float tp = kTwoPi * thumpPhase_;
        const float thumpWave = (0.62f * std::sin(tp) +
                                 0.28f * std::sin(2.0f * tp) +
                                 0.12f * std::sin(3.0f * tp)) * thumpEnv_;

        // Dynamic crack decay strictly shorter than firing interval -> zero multi-cyl static saturation!
        const float crackTau = clampf(firingInterval * (localCylinders_ == 1 ? 0.10f : 0.13f),
                                      0.00042f, 0.0026f);
        crackEnv_ *= std::exp(-dt / crackTau);
        const float crackRaw = nextNoise();
        crackHpState_ = crackHpCoef_ * (crackHpState_ + crackRaw - crackHpPrevIn_);
        crackHpPrevIn_ = crackRaw;
        crackLpState_ += crackLpCoef_ * (crackHpState_ - crackLpState_);
        if (!(crackLpState_ == crackLpState_)) crackLpState_ = 0.0f;
        const float cylCrackAtten = (localCylinders_ == 1) ? 0.72f :
                                    (localCylinders_ == 2) ? 0.50f : 0.34f;
        const float crackSig =
                crackLpState_ * crackEnv_ * (0.95f * smoothedCombustionCrispness_ * cylCrackAtten);

        // Pulse-modulated exhaust gas flow noise (greatly reduced floor on multi-cylinder).
        const float flowTau = clampf(firingInterval * 0.30f, 0.0009f, 0.014f);
        flowPulseEnv_ *= std::exp(-dt / flowTau);
        const float flowRaw = nextNoise();
        flowHpState_ = flowHpCoef_ * (flowHpState_ + flowRaw - flowHpPrevIn_);
        flowHpPrevIn_ = flowRaw;
        flowLpState_ += flowLpCoef_ * (flowHpState_ - flowLpState_);
        if (!(flowLpState_ == flowLpState_)) flowLpState_ = 0.0f;
        const float flowFloor = (localCylinders_ == 1) ? 0.02f : 0.04f;
        const float overRevPumpBoost = isOverRevAudio ? 0.25f : 0.0f;
        const float flowAmp =
                (smoothedExhaustFlow_ * (0.14f + 0.34f * effThrottle) + overRevPumpBoost) *
                (flowFloor + (1.0f - flowFloor) * flowPulseEnv_) *
                (0.28f + 0.72f * sparkGateSmooth_);
        const float flowSig = flowLpState_ * flowAmp;

        // Airbox intake roar (follows throttle & per-cylinder pulse).
        const float intakeRaw = nextNoise();
        intakeHpState_ = intakeHpCoef_ * (intakeHpState_ + intakeRaw - intakeHpPrevIn_);
        intakeHpPrevIn_ = intakeRaw;
        intakeLpState_ += intakeLpCoef_ * (intakeHpState_ - intakeLpState_);
        if (!(intakeLpState_ == intakeLpState_)) intakeLpState_ = 0.0f;
        const float intakeAmp =
                smoothedIntakeRoar_ * (effThrottle * effThrottle * 0.58f + effThrottle * 0.16f) *
                (0.20f + 0.80f * flowPulseEnv_) * (0.30f + 0.70f * rpmNormClamped) *
                (0.30f + 0.70f * combustMix_);
        const float intakeSig = intakeLpState_ * intakeAmp;

        // 1st-order crank reciprocating vibration (retained on 1-cyl too!) & 0.5-order rumble.
        const float crankFreq = rpm_ / 60.0f;
        crankSinePhase_ += crankFreq * dt;
        if (crankSinePhase_ >= 1.0f) crankSinePhase_ -= std::floor(crankSinePhase_);
        const float crankSine = std::sin(kTwoPi * crankSinePhase_);

        subOctavePhase_ += (crankFreq * 0.5f) * dt;
        if (subOctavePhase_ >= 1.0f) subOctavePhase_ -= std::floor(subOctavePhase_);
        const float subSine = std::sin(kTwoPi * subOctavePhase_);

        const float mechOrderAmt = (localCylinders_ == 1) ? 0.28f :
                                   (localCylinders_ == 2) ? 0.18f : 0.10f;
        const float mechOrderWave = (crankSine * 0.65f + subSine * 0.35f) * mechOrderAmt;

        const float loadScale = 0.50f + 0.50f * effThrottle;
        const float driveGain = 1.05f + 0.65f * effThrottle;
        const float rpmGain = 0.74f + 0.34f * rpmNormClamped;

        // Active combustion excitation (per-cylinder voice sum dominates!).
        float combustExcitation = 0.0f;
        if (combustMix_ > 0.0005f) {
            const float pulseDrive = fastTanh(ignitionSmooth_ * driveGain) * 0.52f;
            const float cylVoiceSig = perCylCombust * cylNorm * 0.92f;
            const float thumpAmt = (localCylinders_ == 1) ? 0.58f :
                                   (localCylinders_ == 2) ? 0.44f : 0.26f;
            combustExcitation = ((cylVoiceSig + pulseDrive + thumpWave * thumpAmt +
                                  crackSig + mechOrderWave) *
                                         loadScale * rpmGain * sparkGateSmooth_ +
                                 flowSig * 0.90f +
                                 intakeSig * 1.15f) *
                                combustMix_;
        }

        // Motoring / ignition-off pumping sound (keeps breathing as RPM coasts down!).
        float motoringExcitation = 0.0f;
        if (motoringMix_ > 0.0005f) {
            const float motorRpmScale = clampf((rpm_ - 60.0f) / 4500.0f, 0.0f, 1.0f);
            const float rawMotor = perCylMotoring * cylNorm * 0.80f + mechOrderWave * 0.65f;
            motoringLpState_ += motoringLpCoef_ * (rawMotor - motoringLpState_);
            if (!(motoringLpState_ == motoringLpState_)) motoringLpState_ = 0.0f;
            // Audible muffled pumping when ignition is off; subtle blend when coasting.
            const float offBoost = (1.0f - combustMix_) * 0.78f + 0.14f;
            motoringExcitation = motoringLpState_ * offBoost * (0.28f + 0.72f * motorRpmScale) *
                                 motoringMix_;
        }

        const float cleanExcitation = preExhaustDc_.process(combustExcitation + motoringExcitation);

        // Gentle AM combustion turbulence (kept low to eliminate multi-cyl fizz).
        const float turbRaw = nextNoise() * flowPulseEnv_ * (0.35f + 0.65f * effThrottle);
        turbLpState_ += 0.14f * (turbRaw - turbLpState_);
        if (!(turbLpState_ == turbLpState_)) turbLpState_ = 0.0f;
        const float amCombustNoise =
                turbLpState_ * (0.04f + 0.06f * smoothedCombustionCrispness_) * combustMix_ * sparkGateSmooth_;

        // Engine-block structural rumble bypass (~215 Hz LP, alive on motoring too).
        const float blockSrc = perCylCombust * cylNorm * 0.45f * combustMix_ +
                               motoringLpState_ * 0.35f +
                               crankSine * 0.35f;
        blockLpState_ += blockLpCoef_ * (blockSrc - blockLpState_);
        if (!(blockLpState_ == blockLpState_)) blockLpState_ = 0.0f;
        const float blockRumble = blockLpState_ * (0.16f + 0.16f * smoothedExhaustBass_) *
                                  (0.45f + 0.55f * loadScale) * motoringMix_;

        // ---- Exhaust DSP ----
        const float wet = exhaust_.process(cleanExcitation + amCombustNoise, valveOpen);
        const float openScale = 0.62f + 0.48f * localExhaustOpenness_;
        const float popDuck = 1.0f - 0.26f * clampf(popEnv_, 0.0f, 1.0f);
        float preMaster = ((wet * exhaust_.wetMix() + cleanExcitation * exhaust_.dryMix()) * openScale +
                           blockRumble) * popDuck;

        // ---- Backfire / overrun pops ----
        if (popHoldSamples_ > 0) --popHoldSamples_;
        if (backfireUiHoldSamples_ > 0) --backfireUiHoldSamples_;
        if (multiPopCount_ > 0 && localBackfireEnabled_ && !revLimitActive_) {
            if (--multiPopDelay_ <= 0) {
                popBoomPhase_ = 0.0f;
                popEnv_ = 0.45f + 0.42f * smoothedBackfireIntensity_;
                popCrackEnv_ = 0.55f + 0.42f * smoothedBackfireIntensity_;
                popBoomFreqHz_ = 125.0f + 55.0f * smoothedBackfireTone_;
                popHoldSamples_ = popHoldTarget_;
                backfireUiHoldSamples_ = static_cast<int>(0.145f * sr);
                --multiPopCount_;
                multiPopDelay_ = static_cast<int>(0.052f * sr);
            }
        }
        float rawPopSignal = 0.0f;
        if (localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.001f &&
            (popEnv_ > 0.001f || popCrackEnv_ > 0.001f) && combustMix_ > 0.05f) {
            popBoomFreqHz_ += (88.0f - popBoomFreqHz_) * (dt * 34.0f);
            popBoomPhase_ += popBoomFreqHz_ * dt;
            if (popBoomPhase_ >= 1.0f) popBoomPhase_ -= std::floor(popBoomPhase_);
            const float boomWave = std::sin(kTwoPi * popBoomPhase_) * popEnv_;

            const float popNoise = nextNoise();
            popLpState1_ += popLpCoef_ * (popNoise - popLpState1_);
            if (!(popLpState1_ == popLpState1_)) popLpState1_ = 0.0f;
            popLpState2_ += popLpCoef_ * (popLpState1_ - popLpState2_);
            if (!(popLpState2_ == popLpState2_)) popLpState2_ = 0.0f;
            const float crackBurst = popLpState2_ * popCrackEnv_ * 1.40f;

            popSmooth_ += 0.28f * (std::min(popEnv_, 1.0f) - popSmooth_);
            const float popGain = 0.20f + 0.72f * smoothedBackfireIntensity_;
            rawPopSignal =
                    fastTanh((boomWave * 0.85f + crackBurst) * 1.15f) * popGain * combustMix_;
        } else {
            popSmooth_ *= popEnvDecay_;
        }
        popSigSmooth_ += popSigSmoothCoef_ * (rawPopSignal - popSigSmooth_);
        preMaster += popSigSmooth_;
        popEnv_ *= popEnvDecay_;
        popCrackEnv_ *= popCrackDecay_;

        // ---- Master DC blocker + clean soft clip ----
        const float dcBlocked = masterDc_.process(preMaster);
        const float mixed = fastTanh(dcBlocked * masterMakeupGain_);
        const float outSample = clampf(mixed * smoothedGain_, -1.0f, 1.0f);

        for (int32_t ch = 0; ch < channels; ++ch) {
            interleavedOut[frame * channels + ch] = outSample;
        }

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

// Real-time engine sound synthesizer (zero alloc, lock-free audio thread).
class EngineSynth {
public:
    static constexpr int kMaxCylinders = 6;
    static constexpr int kMaxIgnitionAngles = 6;
    static constexpr int kTelemetryWaveformSize = 512;
    static constexpr int kTelemetrySize = 520;
    static constexpr int kTelemetryWaveformOffset = 8;

    EngineSynth() noexcept;

    void prepare(int32_t sampleRate, int32_t channelCount) noexcept;

    // 23 parameters matching NativeAudioBridge.nativeSetConfig.
    void setConfig(int cylinders, const float* ignitionAnglesDeg, int angleCount,
                   int defaultGear, bool ignitionEnabled, float redlineRpm, float idleRpm,
                   float revResponse, float engineBrakeIntensity, float revLimitFreqHz,
                   float combustionCrispness, float exhaustFlow, float toneThickness,
                   float exhaustFreqHz, float exhaustResonance, float exhaustOpenness,
                   float highRpmHowl, float intakeRoar, float exhaustBass,
                   bool backfireEnabled, float backfireFrequency,
                   float backfireIntensity, float backfireTone,
                   int backfireMaxPops) noexcept;

    void setControls(float throttle, int gear, bool ignitionEnabled,
                     float masterGain) noexcept;

    void render(float* interleavedOut, int32_t numFrames) noexcept;

    void readTelemetry(float* out) const noexcept;

private:
    static constexpr int kControlTickSamples = 16;
    static constexpr int kNumGears = 6;
    static constexpr int kCombustionTableSize = 256;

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
    float lookupCombustion(float normPhase) const noexcept;

    // ---- Atomics written by control thread ----
    std::atomic<int> cfgCylinders_{4};
    std::atomic<float> cfgIgnitionAngles_[kMaxIgnitionAngles];
    std::atomic<int> cfgAngleCount_{4};
    std::atomic<int> cfgDefaultGear_{1};
    std::atomic<bool> cfgIgnitionEnabled_{true};
    std::atomic<float> cfgRedlineRpm_{14000.0f};
    std::atomic<float> cfgIdleRpm_{1350.0f};
    std::atomic<float> cfgRevResponse_{0.55f};
    std::atomic<float> cfgEngineBrakeIntensity_{0.50f};
    std::atomic<float> cfgRevLimitFreqHz_{17.0f};
    std::atomic<float> cfgCombustionCrispness_{0.65f};
    std::atomic<float> cfgExhaustFlow_{0.42f};
    std::atomic<float> cfgToneThickness_{0.60f};
    std::atomic<float> cfgExhaustFreqHz_{118.0f};
    std::atomic<float> cfgExhaustResonance_{0.58f};
    std::atomic<float> cfgExhaustOpenness_{0.72f};
    std::atomic<float> cfgHighRpmHowl_{0.72f};
    std::atomic<float> cfgIntakeRoar_{0.55f};
    std::atomic<float> cfgExhaustBass_{0.60f};
    std::atomic<bool> cfgBackfireEnabled_{true};
    std::atomic<float> cfgBackfireFrequency_{0.48f};
    std::atomic<float> cfgBackfireIntensity_{0.45f};
    std::atomic<float> cfgBackfireTone_{0.55f};
    std::atomic<int> cfgBackfireMaxPops_{3};
    std::atomic<uint32_t> configVersion_{0};

    std::atomic<float> ctlThrottle_{0.0f};
    std::atomic<int> ctlGear_{1};
    std::atomic<bool> ctlIgnitionEnabled_{true};
    std::atomic<float> ctlMasterGain_{0.85f};

    std::atomic<float> telemRpm_{0.0f};
    std::atomic<float> telemLoad_{0.0f};
    std::atomic<int> telemGear_{1};
    std::atomic<int> telemRevLimit_{0};
    std::atomic<int> telemBackfire_{0};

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
    float localRedlineRpm_ = 14000.0f;
    float localIdleRpm_ = 1350.0f;
    float localRevResponse_ = 0.55f;
    float localEngineBrakeIntensity_ = 0.50f;
    float localRevLimitFreqHz_ = 17.0f;
    float localCombustionCrispness_ = 0.65f;
    float localExhaustFlow_ = 0.42f;
    float localToneThickness_ = 0.60f;
    float localExhaustFreqHz_ = 118.0f;
    float localExhaustResonance_ = 0.58f;
    float localExhaustOpenness_ = 0.72f;
    float localHighRpmHowl_ = 0.72f;
    float localIntakeRoar_ = 0.55f;
    float localExhaustBass_ = 0.60f;
    bool localBackfireEnabled_ = true;
    float localBackfireFrequency_ = 0.48f;
    float localBackfireIntensity_ = 0.45f;
    float localBackfireTone_ = 0.55f;
    int localBackfireMaxPops_ = 3;

    float throttleTarget_ = 0.0f;
    float masterGainTarget_ = 0.85f;
    float smoothedThrottle_ = 0.0f;
    float smoothedGain_ = 0.85f;
    float smoothedRevResponse_ = 0.55f;
    float smoothedEngineBrake_ = 0.50f;
    float smoothedRevLimitFreqHz_ = 17.0f;
    float smoothedCombustionCrispness_ = 0.65f;
    float smoothedExhaustFlow_ = 0.42f;
    float smoothedToneThickness_ = 0.60f;
    float smoothedHighRpmHowl_ = 0.72f;
    float smoothedIntakeRoar_ = 0.55f;
    float smoothedExhaustBass_ = 0.60f;
    float smoothedBackfireFreq_ = 0.48f;
    float smoothedBackfireIntensity_ = 0.45f;
    float smoothedBackfireTone_ = 0.55f;
    float throttleSmoothCoef_ = 0.001f;
    float gainSmoothCoef_ = 0.001f;
    float paramSmoothCoef_ = 0.001f;

    // Anti-pop transition smoothers.
    float sparkGateSmooth_ = 1.0f;
    float sparkGateSmoothCoef_ = 0.02f;
    float combustMix_ = 1.0f;
    float combustMixCoef_ = 0.005f;
    float motoringMix_ = 1.0f;
    float motoringMixCoef_ = 0.005f;
    float popSigSmooth_ = 0.0f;
    float popSigSmoothCoef_ = 0.05f;

    // Physics & auto downshift blip.
    float rpm_ = 1350.0f;
    float speedMps_ = 0.0f;
    int gear_ = 1;
    int prevGear_ = 1;
    float shiftBlendTimer_ = 0.0f;
    bool clutchLocked_ = false;
    bool lastShiftWasDownshift_ = false;
    float shiftTargetRpm_ = 0.0f;
    float shiftTargetTimer_ = 0.0f;
    float autoBlipTimer_ = 0.0f;
    float autoBlipDuration_ = 0.12f;
    float autoBlipPeak_ = 0.72f;
    float upshiftDipTimer_ = 0.0f;
    float upshiftRecoveryTarget_ = 0.0f;
    float upshiftRecoveryRate_ = 1.0f;

    bool revLimitActive_ = false;
    bool revLimitGateOpen_ = true;
    bool prevRevLimitGateOpen_ = true;
    float revLimitPhase_ = 0.0f;
    float mechOverRevTimer_ = 0.0f;
    int overRevPopsLeft_ = 0;
    float overRevPopCooldown_ = 0.0f;
    int backfireUiHoldSamples_ = 0;
    float blockLpState_ = 0.0f;
    float blockLpCoef_ = 0.03f;
    float motoringLpState_ = 0.0f;
    float motoringLpCoef_ = 0.05f;
    float turbLpState_ = 0.0f;
    int controlCounter_ = 0;

    // Crank & per-cylinder excitation state.
    double crankAngle_ = 0.0;
    float cylJitter_[kMaxCylinders]{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    float cylAsym_[8]{1.07f, 0.93f, 1.04f, 0.96f, 1.05f, 0.94f, 1.02f, 0.98f};
    float combustionTable_[kCombustionTableSize]{};

    float ignitionFast_ = 0.0f;
    float ignitionSlow_ = 0.0f;
    float ignitionSmooth_ = 0.0f;
    float ignitionAttackCoef_ = 0.08f;
    float pulseJitterDecay_ = 1.0f;

    float thumpPhase_ = 0.0f;
    float thumpEnv_ = 0.0f;
    float thumpFreqHz_ = 110.0f;

    // Bandpass noise layers (tamed for clean multi-cylinder tone).
    float crackEnv_ = 0.0f;
    float crackHpPrevIn_ = 0.0f;
    float crackHpState_ = 0.0f;
    float crackHpCoef_ = 0.93f;
    float crackLpState_ = 0.0f;
    float crackLpCoef_ = 0.35f;

    float flowHpPrevIn_ = 0.0f;
    float flowHpState_ = 0.0f;
    float flowHpCoef_ = 0.92f;
    float flowLpState_ = 0.0f;
    float flowLpCoef_ = 0.28f;
    float flowPulseEnv_ = 0.0f;

    float intakeHpPrevIn_ = 0.0f;
    float intakeHpState_ = 0.0f;
    float intakeHpCoef_ = 0.88f;
    float intakeLpState_ = 0.0f;
    float intakeLpCoef_ = 0.30f;

    float crankSinePhase_ = 0.0f;
    float subOctavePhase_ = 0.0f;

    // Backfire / overrun pops.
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
    float masterMakeupGain_ = 1.80f;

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
    constexpr float kTwoPi = 6.28318530717958647692f;
    constexpr int32_t kMaxDelaySamples = 16384;
    constexpr int32_t kMinDelaySamples = 8;
    // Lower ceiling prevents harsh metallic ringing on multi-cylinder high RPM.
    constexpr float kMaxFeedback = 0.76f;

    inline float clampf(float v, float lo, float hi) noexcept {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    inline int clampi(int v, int lo, int hi) noexcept {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    inline float onePoleCoef(float hz, float sr) noexcept {
        if (hz <= 0.0f || sr <= 0.0f) return 0.0f;
        return clampf(1.0f - std::exp(-kTwoPi * hz / sr), 0.0f, 1.0f);
    }
}  // namespace

void Biquad::setLowPass(float hz, float q, float sr) noexcept {
    const float safeSr = sr > 1.0f ? sr : 48000.0f;
    const float fc = clampf(hz, 20.0f, safeSr * 0.45f);
    const float qq = std::max(q, 0.3f);
    const float w0 = kTwoPi * fc / safeSr;
    const float cosW0 = std::cos(w0);
    const float alpha = std::sin(w0) / (2.0f * qq);
    const float invA0 = 1.0f / (1.0f + alpha);
    b0 = ((1.0f - cosW0) * 0.5f) * invA0;
    b1 = (1.0f - cosW0) * invA0;
    b2 = b0;
    a1 = (-2.0f * cosW0) * invA0;
    a2 = (1.0f - alpha) * invA0;
}

void Biquad::setLowShelf(float hz, float gainDb, float slope, float sr) noexcept {
    const float safeSr = sr > 1.0f ? sr : 48000.0f;
    const float fc = clampf(hz, 25.0f, safeSr * 0.45f);
    const float A = std::pow(10.0f, clampf(gainDb, -18.0f, 18.0f) / 40.0f);
    const float w0 = kTwoPi * fc / safeSr;
    const float cosW0 = std::cos(w0);
    const float sinW0 = std::sin(w0);
    const float S = clampf(slope, 0.25f, 1.5f);
    const float alpha = sinW0 * 0.5f * std::sqrt(std::max(0.0f, (A + 1.0f / A) * (1.0f / S - 1.0f) + 2.0f));
    const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
    const float a0 = (A + 1.0f) + (A - 1.0f) * cosW0 + twoSqrtAAlpha;
    const float invA0 = 1.0f / std::max(a0, 1e-6f);
    b0 = A * ((A + 1.0f) - (A - 1.0f) * cosW0 + twoSqrtAAlpha) * invA0;
    b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosW0) * invA0;
    b2 = A * ((A + 1.0f) - (A - 1.0f) * cosW0 - twoSqrtAAlpha) * invA0;
    a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cosW0) * invA0;
    a2 = ((A + 1.0f) + (A - 1.0f) * cosW0 - twoSqrtAAlpha) * invA0;
}

void Biquad::setHighShelf(float hz, float gainDb, float slope, float sr) noexcept {
    const float safeSr = sr > 1.0f ? sr : 48000.0f;
    const float fc = clampf(hz, 120.0f, safeSr * 0.45f);
    const float A = std::pow(10.0f, clampf(gainDb, -18.0f, 18.0f) / 40.0f);
    const float w0 = kTwoPi * fc / safeSr;
    const float cosW0 = std::cos(w0);
    const float sinW0 = std::sin(w0);
    const float S = clampf(slope, 0.25f, 1.5f);
    const float alpha = sinW0 * 0.5f * std::sqrt(std::max(0.0f, (A + 1.0f / A) * (1.0f / S - 1.0f) + 2.0f));
    const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
    const float a0 = (A + 1.0f) - (A - 1.0f) * cosW0 + twoSqrtAAlpha;
    const float invA0 = 1.0f / std::max(a0, 1e-6f);
    b0 = A * ((A + 1.0f) + (A - 1.0f) * cosW0 + twoSqrtAAlpha) * invA0;
    b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosW0) * invA0;
    b2 = A * ((A + 1.0f) + (A - 1.0f) * cosW0 - twoSqrtAAlpha) * invA0;
    a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cosW0) * invA0;
    a2 = ((A + 1.0f) - (A - 1.0f) * cosW0 - twoSqrtAAlpha) * invA0;
}

void Biquad::setPeaking(float hz, float q, float gainDb, float sr) noexcept {
    const float safeSr = sr > 1.0f ? sr : 48000.0f;
    const float fc = clampf(hz, 30.0f, safeSr * 0.45f);
    const float qq = std::max(q, 0.3f);
    const float A = std::pow(10.0f, clampf(gainDb, -18.0f, 18.0f) / 40.0f);
    const float w0 = kTwoPi * fc / safeSr;
    const float cosW0 = std::cos(w0);
    const float alpha = std::sin(w0) / (2.0f * qq);
    const float a0 = 1.0f + alpha / A;
    const float invA0 = 1.0f / std::max(a0, 1e-6f);
    b0 = (1.0f + alpha * A) * invA0;
    b1 = (-2.0f * cosW0) * invA0;
    b2 = (1.0f - alpha * A) * invA0;
    a1 = b1;
    a2 = (1.0f - alpha / A) * invA0;
}

void ExhaustDsp::prepare(int32_t sampleRate) noexcept {
    sampleRate_ = sampleRate > 0 ? sampleRate : 48000;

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

    headerEq_.reset();
    bodyShelf_.reset();
    chestPeak_.reset();
    howlPeak_.reset();
    tiltShelf_.reset();
    pipeLp_.reset();

    smoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.018f * static_cast<float>(sampleRate_))), 0.0f, 1.0f);

    currentEffectiveFreq_ = -1.0f;
    updated_ = false;

    setParams(118.0f, 0.58f, 0.72f, 4, 0.72f, 0.60f, 0.0f, 0.60f, 0.0f);
}

void ExhaustDsp::setParams(float freqHz, float resonance, float openness, int cylinders,
                           float howl, float bass, float rpmNorm,
                           float thickness, float throttle) noexcept {
    const float f = clampf(freqHz, 55.0f, 200.0f);
    const float r = clampf(resonance, 0.0f, 1.0f);
    const float o = clampf(openness, 0.0f, 1.0f);
    const float h = clampf(howl, 0.0f, 1.0f);
    const float b = clampf(bass, 0.0f, 1.0f);
    const float rn = clampf(rpmNorm, 0.0f, 1.0f);
    const float th = clampf(thickness, 0.0f, 1.0f);
    const float tr = clampf(throttle, 0.0f, 1.0f);
    const int cyl = clampi(cylinders, 1, 6);
    const float sr = static_cast<float>(sampleRate_);

    // Dynamic exhaust-gas temperature compensation (c ~ 331.3 * sqrt(1 + T/273.15)):
    // ~300C idle/coast (~480 m/s) -> ~580C WOT high RPM (~575 m/s), ~+18% resonance shift.
    const float tempShift = 1.0f + 0.18f * clampf(0.55f * rn + 0.45f * tr, 0.0f, 1.0f);
    const float effFreq = clampf(f * tempShift, 55.0f, 260.0f);

    // Keep feedback restrained on higher cylinder counts so pulses never smear into hiss.
    float cylFbScale = 0.72f;
    float cylWetScale = 0.78f;
    float cylDryBoost = 0.0f;
    float cylHowlScale = 1.0f;
    if (cyl == 1) {
        cylFbScale = 0.28f;
        cylWetScale = 0.44f;
        cylDryBoost = 0.34f;
        cylHowlScale = 0.52f;
    } else if (cyl == 2) {
        cylFbScale = 0.50f;
        cylWetScale = 0.62f;
        cylDryBoost = 0.20f;
        cylHowlScale = 0.74f;
    } else if (cyl == 3) {
        cylFbScale = 0.64f;
        cylWetScale = 0.74f;
        cylDryBoost = 0.10f;
        cylHowlScale = 0.90f;
    }

    const float baseFb = 0.05f + r * 0.78f;
    targetFreq_ = effFreq;
    targetFeedback_ = clampf(baseFb * cylFbScale, 0.0f, kMaxFeedback);

    // Waveguide loop damping controlled cleanly by openness (muffled wool <-> open tube).
    const float loopLpHz = 420.0f * std::pow(5400.0f / 420.0f, clampf(o * 0.85f + rn * 0.15f, 0.0f, 1.0f));
    targetDampCoef_ = std::max(onePoleCoef(loopLpHz, sr), 0.015f);

    targetGain_ = 0.68f + o * 0.74f;
    targetWetMix_ = clampf((0.24f + r * 0.64f) * cylWetScale, 0.12f, 0.84f);
    targetDryMix_ = clampf((0.78f - r * 0.28f) + cylDryBoost * 0.28f, 0.28f, 0.90f);

    // 1. Header primary pipe resonance peaking EQ (stronger & clearly tied to effFreq).
    headerEq_.setPeaking(effFreq * 2.0f, 2.0f, 3.0f + r * 6.5f, sr);

    // 2. Phone-audible bass body Low-Shelf shifted slightly higher (135..240 Hz).
    const float shelfDb = -3.0f + b * 12.5f - rn * 1.5f;
    bodyShelf_.setLowShelf(clampf(effFreq * 1.35f, 130.0f, 240.0f), shelfDb, 0.82f, sr);

    // 3. Mid-pipe chest roar peaking EQ (380..540 Hz).
    const float chestFreq = 380.0f + 160.0f * rn;
    chestPeak_.setPeaking(chestFreq, 1.25f, 2.0f + b * 4.5f, sr);

    // 4. Dynamic metallic high-RPM howl peaking EQ (moderate Q/gain to avoid amplifying hiss).
    const float howlFreq = 1050.0f + 1450.0f * rn;
    const float howlDb = (h * cylHowlScale) * (1.5f + 7.5f * rn * rn + 1.5f * rn);
    howlPeak_.setPeaking(howlFreq, 1.9f, howlDb, sr);

    // 5. High-shelf brightness tilt for toneThickness (distinct from pipeLp_ openness!).
    const float tiltDb = -7.5f + th * 13.0f;
    tiltShelf_.setHighShelf(1400.0f, tiltDb, 0.75f, sr);

    // 6. 2nd-order openness Low-Pass (baffled stock 520 Hz <-> straight pipe 6800 Hz).
    const float pipeLpHz = 520.0f * std::pow(6800.0f / 520.0f, clampf(o * 0.88f + rn * 0.12f, 0.0f, 1.0f));
    pipeLp_.setLowPass(pipeLpHz, 0.72f, sr);

    if (!updated_) {
        feedback_ = targetFeedback_;
        dampCoef_ = targetDampCoef_;
        gain_ = targetGain_;
        dryMix_ = targetDryMix_;
        wetMix_ = targetWetMix_;
        updated_ = true;
    }

    if (currentEffectiveFreq_ < 0.0f || std::fabs(effFreq - currentEffectiveFreq_) > 0.35f) {
        currentEffectiveFreq_ = effFreq;
        applyDelayLengths(effFreq);
    }
}

void ExhaustDsp::applyDelayLengths(float effFreqHz) noexcept {
    if (bufSize_ <= 0) return;
    const float sr = static_cast<float>(sampleRate_);
    const float baseDelay = sr / std::max(effFreqHz, 20.0f);
    const int32_t maxDelay = bufSize_ - 2;
    static constexpr float kTubeRatios[kNumCombs] = {1.0f, 1.37f, 1.79f, 2.23f};
    for (int c = 0; c < kNumCombs; ++c) {
        int32_t d = static_cast<int32_t>(baseDelay * kTubeRatios[c]);
        d = std::min(std::max(d, kMinDelaySamples), maxDelay);
        combs_[c].delaySamples = d;
    }
}

float ExhaustDsp::process(float in, float valveOpen) noexcept {
    if (bufSize_ <= 0) return 0.0f;

    feedback_ += smoothCoef_ * (targetFeedback_ - feedback_);
    dampCoef_ += smoothCoef_ * (targetDampCoef_ - dampCoef_);
    gain_ += smoothCoef_ * (targetGain_ - gain_);
    dryMix_ += smoothCoef_ * (targetDryMix_ - dryMix_);
    wetMix_ += smoothCoef_ * (targetWetMix_ - wetMix_);

    const float vOpen = clampf(valveOpen, 0.0f, 1.0f);
    const float fb = clampf(feedback_ * (1.0f - 0.30f * vOpen), 0.0f, kMaxFeedback);
    const float ventGain = 0.84f + 0.32f * vOpen;
    const float dc = clampf(dampCoef_, 0.001f, 1.0f);
    const float g = clampf(gain_, 0.0f, 1.8f);

    const float input = warmExhaustShape(in * 0.78f, 0.20f);
    static constexpr float kTubeWeights[kNumCombs] = {0.42f, 0.25f, 0.19f, 0.14f};
    float sum = 0.0f;

    for (int c = 0; c < kNumCombs; ++c) {
        Comb& comb = combs_[c];
        int32_t readIdx = comb.writeIdx - comb.delaySamples;
        if (readIdx < 0) readIdx += bufSize_;
        if (readIdx >= bufSize_) readIdx -= bufSize_;

        const float delayed = comb.buffer[static_cast<size_t>(readIdx)];
        comb.lpState += dc * (delayed - comb.lpState);
        if (!(comb.lpState == comb.lpState)) comb.lpState = 0.0f;

        const float crossCoupling = (c > 0) ? (0.03f * sum) : 0.0f;
        const float writeVal = fastTanh(input * 0.56f + fb * comb.lpState + crossCoupling);
        comb.buffer[static_cast<size_t>(comb.writeIdx)] = writeVal;
        comb.writeIdx = (comb.writeIdx + 1 >= bufSize_) ? 0 : (comb.writeIdx + 1);

        sum += delayed * kTubeWeights[c];
    }

    const float rawWet = sum * g * ventGain;
    float shaped = headerEq_.process(rawWet * 0.76f + in * 0.34f);
    shaped = bodyShelf_.process(shaped);
    shaped = chestPeak_.process(shaped);
    shaped = howlPeak_.process(shaped);
    shaped = tiltShelf_.process(shaped);
    shaped = pipeLp_.process(shaped);

    return fastTanh(shaped * 0.86f);
}

void ExhaustDsp::reset() noexcept {
    for (int c = 0; c < kNumCombs; ++c) {
        Comb& comb = combs_[c];
        std::fill(comb.buffer.begin(), comb.buffer.end(), 0.0f);
        comb.writeIdx = 0;
        comb.lpState = 0.0f;
    }
    headerEq_.reset();
    bodyShelf_.reset();
    chestPeak_.reset();
    howlPeak_.reset();
    tiltShelf_.reset();
    pipeLp_.reset();
    feedback_ = targetFeedback_;
    dampCoef_ = targetDampCoef_;
    gain_ = targetGain_;
    dryMix_ = targetDryMix_;
    wetMix_ = targetWetMix_;
    currentEffectiveFreq_ = -1.0f;
    updated_ = false;
}

```

### `app/src/main/cpp/ExhaustDsp.h`
```c
#pragma once

#include <cstdint>
#include <vector>

inline float fastTanh(float x) noexcept {
    if (x > 3.0f) x = 3.0f;
    else if (x < -3.0f) x = -3.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float warmExhaustShape(float x, float bias = 0.18f) noexcept {
    const float absX = x < 0.0f ? -x : x;
    const float asym = x + (bias * x * x) / (1.0f + absX);
    return fastTanh(asym);
}

// 2nd-order RBJ Biquad filter (Direct Form II Transposed), -12 dB/oct.
struct Biquad {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float s1 = 0.0f, s2 = 0.0f;

    void reset() noexcept { s1 = 0.0f; s2 = 0.0f; }

    inline float process(float x) noexcept {
        float y = b0 * x + s1;
        s1 = b1 * x - a1 * y + s2;
        s2 = b2 * x - a2 * y;
        if (!(y == y) || !(s1 == s1) || !(s2 == s2)) {
            y = 0.0f; s1 = 0.0f; s2 = 0.0f;
        }
        return y;
    }

    void setLowPass(float hz, float q, float sr) noexcept;
    void setLowShelf(float hz, float gainDb, float slope, float sr) noexcept;
    void setHighShelf(float hz, float gainDb, float slope, float sr) noexcept;
    void setPeaking(float hz, float q, float gainDb, float sr) noexcept;
};

// Exhaust waveguide resonator:
// - 4-tube prime-ratio coupled waveguide with dynamic exhaust-gas temp scaling
// - Exhaust valve boundary modulation (open vents energy, closed reflects)
// - Separated Biquad formant bank (header EQ, phone-audible low-mid bass,
//   chest roar, dynamic high-RPM howl, tilt shelf, and 2-pole openness LP)
class ExhaustDsp {
public:
    static constexpr int kNumCombs = 4;

    ExhaustDsp() = default;

    void prepare(int32_t sampleRate) noexcept;

    void setParams(float freqHz, float resonance, float openness, int cylinders,
                   float howl = 0.72f, float bass = 0.60f, float rpmNorm = 0.0f,
                   float thickness = 0.60f, float throttle = 0.0f) noexcept;

    float process(float in, float valveOpen = 0.0f) noexcept;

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

    Biquad headerEq_;
    Biquad bodyShelf_;
    Biquad chestPeak_;
    Biquad howlPeak_;
    Biquad tiltShelf_;
    Biquad pipeLp_;

    float currentEffectiveFreq_ = -1.0f;

    float targetFreq_ = 118.0f;
    float targetFeedback_ = 0.42f;
    float targetDampCoef_ = 0.16f;
    float targetGain_ = 1.05f;
    float targetDryMix_ = 0.35f;
    float targetWetMix_ = 0.72f;

    float feedback_ = 0.42f;
    float dampCoef_ = 0.16f;
    float gain_ = 1.05f;
    float dryMix_ = 0.35f;
    float wetMix_ = 0.72f;

    float smoothCoef_ = 0.005f;
    bool updated_ = false;

    void applyDelayLengths(float effFreqHz) noexcept;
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
        jfloat highRpmHowl, jfloat intakeRoar, jfloat exhaustBass,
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
            static_cast<float>(exhaustOpenness),
            static_cast<float>(highRpmHowl), static_cast<float>(intakeRoar),
            static_cast<float>(exhaustBass),
            backfireEnabled != JNI_FALSE,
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
            config.highRpmHowl,
            config.intakeRoar,
            config.exhaustBass,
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
            highRpmHowl = rawUpdated.highRpmHowl.coerceIn(0f, 1f),
            intakeRoar = rawUpdated.intakeRoar.coerceIn(0f, 1f),
            exhaustBass = rawUpdated.exhaustBass.coerceIn(0f, 1f),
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
        const val ACTIVE_GAIN = 1.0f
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
        highRpmHowl: Float,
        intakeRoar: Float,
        exhaustBass: Float,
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

data class ExhaustProfile(
    val id: String,
    val label: String,
    val apply: (EngineConfig) -> EngineConfig,
)

data class EngineConfig(
    val cylinders: Int = 4,
    val crankPresetId: String = "c4_180",
    val defaultGear: Int = 1,
    val ignitionEnabled: Boolean = true,
    val redlineRpm: Float = 14000f,
    val idleRpm: Float = 1350f,
    val revResponse: Float = 0.55f,
    val engineBrakeIntensity: Float = 0.50f,
    val revLimitFreqHz: Float = 17f,
    val combustionCrispness: Float = 0.65f,
    val exhaustFlow: Float = 0.42f,
    val toneThickness: Float = 0.60f,
    val exhaustFreqHz: Float = 118f,
    val exhaustResonance: Float = 0.58f,
    val exhaustOpenness: Float = 0.72f,
    val highRpmHowl: Float = 0.72f,
    val intakeRoar: Float = 0.55f,
    val exhaustBass: Float = 0.60f,
    val backfireEnabled: Boolean = true,
    val backfireFrequency: Float = 0.48f,
    val backfireIntensity: Float = 0.45f,
    val backfireTone: Float = 0.55f,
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

        // Inspired by the Suzuki GSX-R lineup acoustic progression (150 / 8R / 600 / 1000).
        val EXHAUST_PROFILES: List<ExhaustProfile> = listOf(
            ExhaustProfile("gsxr150", "GSX-R150") { cfg ->
                cfg.copy(
                    cylinders = 1,
                    crankPresetId = "c1_720",
                    idleRpm = 1600f,
                    redlineRpm = 11500f,
                    revResponse = 0.62f,
                    engineBrakeIntensity = 0.55f,
                    combustionCrispness = 0.72f,
                    exhaustFlow = 0.35f,
                    toneThickness = 0.58f,
                    exhaustFreqHz = 148f,
                    exhaustResonance = 0.42f,
                    exhaustOpenness = 0.70f,
                    highRpmHowl = 0.42f,
                    intakeRoar = 0.45f,
                    exhaustBass = 0.48f,
                    backfireEnabled = true,
                    backfireFrequency = 0.40f,
                    backfireIntensity = 0.35f,
                    backfireTone = 0.65f,
                    backfireMaxPops = 2,
                )
            },
            ExhaustProfile("gsx8r", "GSX-8R") { cfg ->
                cfg.copy(
                    cylinders = 2,
                    crankPresetId = "c2_270",
                    idleRpm = 1300f,
                    redlineRpm = 10000f,
                    revResponse = 0.58f,
                    engineBrakeIntensity = 0.58f,
                    combustionCrispness = 0.68f,
                    exhaustFlow = 0.38f,
                    toneThickness = 0.44f,
                    exhaustFreqHz = 96f,
                    exhaustResonance = 0.54f,
                    exhaustOpenness = 0.68f,
                    highRpmHowl = 0.52f,
                    intakeRoar = 0.50f,
                    exhaustBass = 0.78f,
                    backfireEnabled = true,
                    backfireFrequency = 0.52f,
                    backfireIntensity = 0.48f,
                    backfireTone = 0.42f,
                    backfireMaxPops = 3,
                )
            },
            ExhaustProfile("gsxr600", "GSX-R600") { cfg ->
                cfg.copy(
                    cylinders = 4,
                    crankPresetId = "c4_180",
                    idleRpm = 1350f,
                    redlineRpm = 15500f,
                    revResponse = 0.68f,
                    engineBrakeIntensity = 0.48f,
                    revLimitFreqHz = 18.5f,
                    combustionCrispness = 0.70f,
                    exhaustFlow = 0.42f,
                    toneThickness = 0.72f,
                    exhaustFreqHz = 136f,
                    exhaustResonance = 0.64f,
                    exhaustOpenness = 0.78f,
                    highRpmHowl = 0.88f,
                    intakeRoar = 0.62f,
                    exhaustBass = 0.42f,
                    backfireEnabled = true,
                    backfireFrequency = 0.45f,
                    backfireIntensity = 0.40f,
                    backfireTone = 0.68f,
                    backfireMaxPops = 3,
                )
            },
            ExhaustProfile("gsxr1000", "GSX-R1000") { cfg ->
                cfg.copy(
                    cylinders = 4,
                    crankPresetId = "c4_180",
                    idleRpm = 1250f,
                    redlineRpm = 14500f,
                    revResponse = 0.78f,
                    engineBrakeIntensity = 0.52f,
                    revLimitFreqHz = 17.5f,
                    combustionCrispness = 0.74f,
                    exhaustFlow = 0.46f,
                    toneThickness = 0.56f,
                    exhaustFreqHz = 104f,
                    exhaustResonance = 0.62f,
                    exhaustOpenness = 0.82f,
                    highRpmHowl = 0.80f,
                    intakeRoar = 0.68f,
                    exhaustBass = 0.76f,
                    backfireEnabled = true,
                    backfireFrequency = 0.55f,
                    backfireIntensity = 0.56f,
                    backfireTone = 0.50f,
                    backfireMaxPops = 4,
                )
            },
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
import androidx.compose.foundation.layout.height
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
        // Reserve fixed height so rev-limit/backfire pills never shift the Tachometer vertically.
        Row(
            modifier = Modifier.height(22.dp),
            horizontalArrangement = Arrangement.spacedBy(6.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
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

// Give generous room past redline so downshift mechanical over-rev is clearly visible on the dial.
private fun dynamicMaxRpm(redlineRpm: Float): Float {
    val raw = redlineRpm * 1.18f
    val step = 2000f
    return (ceil(raw / step) * step).coerceIn(8000f, 24000f)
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
        redlineRpm = 14500f,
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
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.runtime.withFrameNanos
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
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import kotlin.math.exp

private val ThrottleShape = RoundedCornerShape(14.dp)

// Return-spring time constant (~48 ms) gives a fast, smooth release (~180 ms to 0%).
private const val THROTTLE_RELEASE_TAU_SEC = 0.048f

@Composable
fun ThrottleZone(
    throttleProvider: () -> Float,
    onThrottleChange: (Float) -> Unit,
    modifier: Modifier = Modifier,
) {
    val callbackState = rememberUpdatedState(onThrottleChange)
    val throttleState = rememberUpdatedState(throttleProvider)
    val scope = rememberCoroutineScope()
    var releaseJob by remember { mutableStateOf<Job?>(null) }
    val shape = ThrottleShape

    Box(
        modifier = modifier
            .clip(shape)
            .background(DashboardPalette.Panel)
            .drawBehind {
                if (size.height <= 0f || size.width <= 0f) return@drawBehind
                val throttle = throttleState.value().coerceIn(0f, 1f)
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
                    releaseJob?.cancel()
                    releaseJob = null

                    val height = size.height.coerceAtLeast(1)
                    var lastValue = (1f - down.position.y / height).coerceIn(0f, 1f)
                    callbackState.value(lastValue)

                    try {
                        while (true) {
                            val event = awaitPointerEvent()
                            val pressedChanges = event.changes.filter { it.pressed }
                            if (pressedChanges.isEmpty()) break
                            val active = pressedChanges.last()
                            active.consume()
                            lastValue = (1f - active.position.y / height).coerceIn(0f, 1f)
                            callbackState.value(lastValue)
                        }
                    } finally {
                        val startValue = lastValue.coerceIn(0f, 1f)
                        if (startValue > 0.005f) {
                            releaseJob = scope.launch {
                                var current = startValue
                                var lastFrameNanos = withFrameNanos { it }
                                while (current > 0.005f) {
                                    val nowNanos = withFrameNanos { it }
                                    val dt = ((nowNanos - lastFrameNanos) / 1_000_000_000f)
                                        .coerceIn(0f, 0.05f)
                                    lastFrameNanos = nowNanos
                                    current *= exp(-dt / THROTTLE_RELEASE_TAU_SEC)
                                    if (current <= 0.005f) {
                                        current = 0f
                                    }
                                    callbackState.value(current)
                                }
                            }
                        } else {
                            callbackState.value(0f)
                        }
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
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.rememberScrollState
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

        // ---- 0. 車款排氣預設 ----
        item(key = "hdr_profiles") { GroupHeader("車款音色預設（GSX-R 系列參考）") }

        item(key = "profiles") {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .horizontalScroll(rememberScrollState()),
                horizontalArrangement = Arrangement.spacedBy(8.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                EngineConfig.EXHAUST_PROFILES.forEach { profile ->
                    val matches = profile.apply(config) == config
                    ToggleChip(
                        label = profile.label,
                        selected = matches,
                        onClick = { changeState.value(profile.apply) },
                    )
                }
            }
        }

        item(key = "div_0") { HorizontalDivider(color = DashboardPalette.PanelBorder) }

        // ---- 1. 引擎基礎 ----
        item(key = "hdr_base") { GroupHeader("引擎本體") }

        item(key = "cylinders") {
            TuningSection(title = "汽缸數（引擎本體）") {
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
            TuningSection(title = "曲軸（點火間隔角）") {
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
                title = "怠速馬達／節氣門止擋",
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
                title = "ECU 斷油轉速",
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
            TuningSection(title = "變速箱（起始檔位）") {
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
        item(key = "hdr_feel") { GroupHeader("傳動與操駕") }

        item(key = "rev_response") {
            NumericTuningSlider(
                title = "飛輪／曲軸慣性",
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
                title = "離合器／後輪檔煞",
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
                title = "ECU 點火線圈（斷油頻率）",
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
        item(key = "hdr_exhaust") { GroupHeader("進氣與排氣管路") }

        item(key = "howl") {
            NumericTuningSlider(
                title = "頭中段集合管（高轉嘶吼）",
                hint = "← 溫潤收斂 ｜ GSX-R 金屬咆哮 →",
                value = config.highRpmHowl * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(highRpmHowl = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "intake_roar") {
            NumericTuningSlider(
                title = "空濾盒／集氣箱（進氣吼聲）",
                hint = "← 內斂安靜 ｜ 大開油門集氣箱吼聲 →",
                value = config.intakeRoar * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(intakeRoar = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "exhaust_bass") {
            NumericTuningSlider(
                title = "尾段消音桶（低頻渾厚）",
                hint = "← 清亮 600cc ｜ 渾厚 1000cc →",
                value = config.exhaustBass * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(exhaustBass = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "crispness") {
            NumericTuningSlider(
                title = "燃燒室／火星塞（爆燃脆感）",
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
                title = "排氣中段（排氣氣流聲）",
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
                title = "尾段出口（明暗厚薄）",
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
                title = "頭段管徑（粗管低↔細管高）",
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
                title = "排氣管桶身（金屬共鳴）",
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
                title = "消音塞／排氣閥門（開放度）",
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
        item(key = "hdr_backfire") { GroupHeader("尾段回火系統") }

        item(key = "backfire_switch") {
            SwitchRow(
                title = if (config.backfireEnabled) "二次進氣／尾段回火（開啟）" else "二次進氣／尾段回火（關閉）",
                checked = config.backfireEnabled,
                onCheckedChange = { enabled ->
                    changeState.value { it.copy(backfireEnabled = enabled) }
                },
            )
        }

        if (config.backfireEnabled) {
            item(key = "bf_freq") {
                NumericTuningSlider(
                    title = "尾段回火（觸發頻率）",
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
                    title = "尾段回火（爆音強度）",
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
                    title = "尾段出口（回火音色）",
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
                    title = "排氣尾段（連發上限）",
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

@Preview(showBackground = true, backgroundColor = 0xFF121722, widthDp = 390, heightDp = 1380)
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
