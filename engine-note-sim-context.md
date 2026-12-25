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
    masterEarTilt_.reset();
    masterEarTiltDb_ = -3.8f;
    masterEarTilt_.setHighShelf(1200.0f, masterEarTiltDb_, 0.70f, sr);

    throttleSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.020f * sr)), 0.0f, 1.0f);
    gainSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.020f * sr)), 0.0f, 1.0f);
    paramSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.018f * sr)), 0.0f, 1.0f);

    sparkGateSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0025f * sr)), 0.005f, 1.0f);
    combustMixCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0220f * sr)), 0.001f, 1.0f);
    motoringMixCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0250f * sr)), 0.001f, 1.0f);
    popSigSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0020f * sr)), 0.01f, 1.0f);
    ignitionAttackCoef_ = clampf(1.0f - std::exp(-1.0f / (0.00018f * sr)), 0.05f, 1.0f);

    crackHpCoef_ = onePoleHpAlpha(140.0f, sr);
    crackLpCoef_ = onePoleLpCoef(1550.0f, sr);
    flowHpCoef_ = onePoleHpAlpha(180.0f, sr);
    flowLpCoef_ = onePoleLpCoef(1800.0f, sr);
    intakeHpCoef_ = onePoleHpAlpha(220.0f, sr);
    intakeLpCoef_ = onePoleLpCoef(2400.0f, sr);
    clunkEnvDecay_ = std::exp(-1.0f / (0.036f * sr));
    clunkNoiseDecay_ = std::exp(-1.0f / (0.012f * sr));
    clunkHpCoef_ = onePoleHpAlpha(420.0f, sr);
    clunkLpCoef_ = onePoleLpCoef(1400.0f, sr);

    blockLpCoef_ = onePoleLpCoef(215.0f, sr);
    motoringLpCoef_ = onePoleLpCoef(780.0f, sr);

    popEnvDecay_ = std::exp(-1.0f / (0.024f * sr));
    popCrackDecay_ = std::exp(-1.0f / (0.0055f * sr));

    // Overrun / lift-off acoustic time constants (smooth DFCO entry & gentle recovery near idle).
    dfcoAttackCoef_ = clampf(1.0f - std::exp(-1.0f / (0.090f * sr)), 0.0001f, 1.0f);
    dfcoReleaseCoef_ = clampf(1.0f - std::exp(-1.0f / (0.140f * sr)), 0.0001f, 1.0f);
    liftThudDecay_ = std::exp(-1.0f / (0.038f * sr));
    liftThudPuffDecay_ = std::exp(-1.0f / (0.022f * sr));
    liftLoadMemoryDecay_ = std::exp(-1.0f / (0.42f * sr));
    liftPuffHpCoef_ = onePoleHpAlpha(110.0f, sr);
    liftPuffLpCoef_ = onePoleLpCoef(440.0f, sr);
    vacHpCoef_ = onePoleHpAlpha(120.0f, sr);
    vacLpCoef_ = onePoleLpCoef(420.0f, sr);
    vacPulseSmoothCoef_ = clampf(1.0f - std::exp(-kTwoPi * 16.0f / sr), 0.0001f, 1.0f);

    localIdleRpm_ = clampf(cfgIdleRpm_.load(std::memory_order_relaxed), 900.0f, 2500.0f);
    localDefaultGear_ = clampi(cfgDefaultGear_.load(std::memory_order_relaxed), 0, kNumGears);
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
    masterMakeupGain_ = 1.55f;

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
    clutchCutTimer_ = 0.0f;
    clutchCutDuration_ = 0.050f;
    shiftDipGain_ = 1.0f;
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
    intakeHelmholtz_.reset();
    intakeFormant_.reset();
    intakeThrottlePrev_ = -1.0f;
    intakeRpmPrev_ = -1.0f;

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

    dfcoActive_ = false;
    dfcoDelayTimer_ = 0.0f;
    dfcoMix_ = 0.0f;
    prevRenderThrottle_ = 0.0f;
    liftLoadMemory_ = 0.0f;
    liftOffLatched_ = false;
    liftThudEnv_ = 0.0f;
    liftThudPhase_ = 0.0f;
    liftThudFreqHz_ = 86.0f;
    liftThudCooldown_ = 0.0f;
    liftThudPuffEnv_ = 0.0f;
    liftPuffHpPrevIn_ = 0.0f;
    liftPuffHpState_ = 0.0f;
    liftPuffLpState_ = 0.0f;
    vacHpPrevIn_ = 0.0f;
    vacHpState_ = 0.0f;
    vacLpState_ = 0.0f;
    vacLp2State_ = 0.0f;
    vacPulseSmooth_ = 0.0f;
    canisterPhase_ = 0.0f;
    canisterEnv_ = 0.0f;
    canisterFreqHz_ = 112.0f;
    canisterGritLp_ = 0.0f;
    canisterPunchPhase_ = 0.0f;
    canisterPunchEnv_ = 0.0f;
    canisterPunchFreqHz_ = 240.0f;
    clunkEnv_ = 0.0f;
    clunkPhase_ = 0.0f;
    clunkFreqHz_ = 155.0f;
    clunkNoiseEnv_ = 0.0f;
    clunkHpPrevIn_ = 0.0f;
    clunkHpState_ = 0.0f;
    clunkLpState_ = 0.0f;
    clunkGain_ = 1.0f;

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
    localDefaultGear_ = clampi(cfgDefaultGear_.load(std::memory_order_relaxed), 0, kNumGears);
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
    // DFCO (deceleration fuel cut-off) with hysteresis: cut fuel above fast-idle,
    // restore before idle so the engine does not stumble and auto-blips stay audible.
    if (!dfcoActive_) {
        if (ignitionEnabled && effThrottle < 0.04f && rpm_ > idleRpm + 620.0f) {
            dfcoDelayTimer_ += dt;
            if (dfcoDelayTimer_ >= 0.18f) {
                dfcoActive_ = true;
            }
        } else {
            dfcoDelayTimer_ = 0.0f;
        }
    } else if (!ignitionEnabled || effThrottle > 0.07f || rpm_ <= idleRpm + 320.0f) {
        dfcoActive_ = false;
        dfcoDelayTimer_ = 0.0f;
    }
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
            shiftBlendTimer_ = (gear_ >= 4) ? 0.072f : (gear_ == 3 ? 0.088f : 0.105f);
            lastShiftWasDownshift_ = true;
        } else {
            autoBlipTimer_ = 0.0f;
            const float upBlendDur = (gear_ >= 5) ? 0.055f : (gear_ == 4 ? 0.068f : (gear_ == 3 ? 0.080f : 0.095f));
            const float upTargetDur = (gear_ >= 5) ? 0.050f : (gear_ == 4 ? 0.064f : (gear_ == 3 ? 0.075f : 0.090f));
            if (ignitionEnabled && effThrottle < 0.18f && rpm_ <= idleRpm + 260.0f) {
                upshiftDipTimer_ = 0.10f + 0.02f * static_cast<float>(gear_ - 1);
                upshiftRecoveryTarget_ = idleRpm;
                upshiftRecoveryRate_ =
                        clampf(2200.0f - 250.0f * static_cast<float>(gear_ - 1), 800.0f, 2200.0f);
                shiftTargetRpm_ = std::max(
                        idleRpm * 0.72f,
                        rpm_ * (0.76f + 0.12f * clampf(stepFactor, 0.55f, 0.90f)));
                shiftTargetTimer_ = std::min(0.075f, upTargetDur);
            } else {
                const float ratioTarget = std::max(
                        idleRpm * 0.85f,
                        std::min(rpm_ * stepFactor, std::max(projectedCoupledRpm, rpm_ * stepFactor)));
                shiftTargetRpm_ = clampf(ratioTarget, idleRpm * 0.85f, safetyMaxRpm * 0.95f);
                shiftTargetTimer_ = upTargetDur;
                upshiftDipTimer_ = 0.0f;
            }
            shiftBlendTimer_ = upBlendDur;
            lastShiftWasDownshift_ = false;
        }
        clutchLocked_ = false;
        prevGear_ = gear_;
    } else if (gear_ != prevGear_) {
        // Trigger mechanical shift clunk on N -> 1 (strongest) or gear -> N (light fork click).
        const float bassWeight = 0.72f + 0.50f * smoothedExhaustBass_;
        const float cylWeight = (localCylinders_ <= 2) ? 1.15f : 1.0f;
        if (prevGear_ == 0 && gear_ == 1) {
            clunkEnv_ = 1.0f;
            clunkNoiseEnv_ = 0.95f;
            clunkFreqHz_ = 185.0f;
            clunkPhase_ = 0.0f;
            clunkGain_ = 0.92f * bassWeight * cylWeight;
            clutchCutDuration_ = 0.055f;
            clutchCutTimer_ = clutchCutDuration_;
            // Slight idle tug when engaging 1st from Neutral.
            shiftTargetRpm_ = std::max(idleRpm * 0.88f, rpm_ * 0.84f);
            shiftTargetTimer_ = 0.085f;
        } else if (gear_ == 0) {
            clunkEnv_ = 0.25f;
            clunkNoiseEnv_ = 0.42f;
            clunkFreqHz_ = 215.0f;
            clunkPhase_ = 0.0f;
            clunkGain_ = 0.36f;
            clutchCutDuration_ = 0.040f;
            clutchCutTimer_ = clutchCutDuration_;
            shiftTargetTimer_ = 0.0f;
        } else {
            clunkEnv_ = 0.55f;
            clunkNoiseEnv_ = 0.65f;
            clunkFreqHz_ = 175.0f;
            clunkPhase_ = 0.0f;
            clunkGain_ = 0.58f * bassWeight * cylWeight;
            clutchCutDuration_ = 0.048f;
            clutchCutTimer_ = clutchCutDuration_;
            shiftTargetTimer_ = 0.0f;
        }
        prevGear_ = gear_;
        clutchLocked_ = false;
    }

    // Trigger shift clunk for engaged gear-to-gear shifts (shorter cut & softer in 4th-6th).
    const float expectedBlendDur = lastShiftWasDownshift_
            ? ((gear_ >= 4) ? 0.072f : (gear_ == 3 ? 0.088f : 0.105f))
            : ((gear_ >= 5) ? 0.055f : (gear_ == 4 ? 0.068f : (gear_ == 3 ? 0.080f : 0.095f)));
    if (shiftBlendTimer_ >= expectedBlendDur - 0.001f && clutchCutTimer_ <= 0.001f) {
        const float bassWeight = 0.72f + 0.45f * smoothedExhaustBass_;
        const float isLowShift = (gear_ <= 2) ? 0.68f : ((gear_ <= 4) ? 0.44f : 0.30f);
        clunkEnv_ = isLowShift;
        clunkNoiseEnv_ = isLowShift * 0.80f;
        clunkFreqHz_ = 135.0f + 15.0f * (lastShiftWasDownshift_ ? 1.0f : 0.0f);
        clunkPhase_ = 0.0f;
        clunkGain_ = (0.48f + 0.14f * (lastShiftWasDownshift_ ? 1.0f : 0.0f)) * bassWeight;
        if (lastShiftWasDownshift_) {
            clutchCutDuration_ = (gear_ >= 4) ? 0.028f : (gear_ == 3 ? 0.036f : 0.046f);
        } else {
            clutchCutDuration_ = (gear_ >= 5) ? 0.025f : (gear_ == 4 ? 0.034f : (gear_ == 3 ? 0.040f : 0.048f));
        }
        clutchCutTimer_ = clutchCutDuration_;
    }

    if (clutchCutTimer_ > 0.0f) clutchCutTimer_ = std::max(0.0f, clutchCutTimer_ - dt);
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
    const bool clutchCutActive = (clutchCutTimer_ > 0.0f);
    if (ignitionEnabled && !clutchCutActive && (!revLimitActive_ || revLimitGateOpen_)) {
        torque = torqueFactor(rpm_) * 128.0f * effThrottle * revScale;
        if (rpm_ < idleRpm + 180.0f) {
            torque += std::max(0.0f, idleRpm - rpm_) * 0.07f + 4.5f;
        }
    }
    const float friction = 5.5f + 0.0018f * rpm_;
    const bool gearEngaged = (gear_ >= 1 && gear_ <= kNumGears);

    if (!gearEngaged) {
        clutchLocked_ = false;
        const float inertia = (localCylinders_ <= 2) ? 0.032f : 0.022f;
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
            if (speedMps_ > 0.35f && coupledRpm > idleRpm * 0.65f) {
                // Keep engine spinning with rear wheel via engine braking when ignition is cut in gear.
                clutchLocked_ = true;
                rpm_ += (coupledRpm - rpm_) * std::min(1.0f, 18.0f * dt);
            } else {
                clutchLocked_ = false;
                rpm_ = rpm_ - (2200.0f + 900.0f * smoothedEngineBrake_) * dt;
            }
        } else if (clutchCutTimer_ > 0.0f) {
            // Brief clutch-pull gap: engine unloads slightly before engaging the next gear.
            rpm_ = std::max(idleRpm, rpm_ - (650.0f + 450.0f * smoothedEngineBrake_) * dt);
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
                const float maxDelta = 6500.0f * dt;
                const float diff = (coupledRpm - rpm_) * std::min(1.0f, 20.0f * dt);
                rpm_ += clampf(diff, -maxDelta, maxDelta);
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
                if (nextRpm < coupledRpm) {
                    const float maxBumpJump = 5500.0f * dt;
                    nextRpm = std::min(coupledRpm, nextRpm + maxBumpJump);
                }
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

        const float rawT = clampf(smoothedThrottle_, 0.0f, 1.0f);
        const float shapedT = std::pow(rawT, 1.6f);
        const float effThrottle = clampf(std::max(shapedT, autoBlipEnv), 0.0f, 1.0f);
        const float rpmNormClamped = clampf(rpm_ / 18000.0f, 0.0f, 1.0f);

        const float dfcoTarget = dfcoActive_ ? 1.0f : 0.0f;
        const float dfcoCoef = (dfcoTarget > dfcoMix_) ? dfcoAttackCoef_ : dfcoReleaseCoef_;
        dfcoMix_ += dfcoCoef * (dfcoTarget - dfcoMix_);
        if (!(dfcoMix_ == dfcoMix_)) dfcoMix_ = 0.0f;
        dfcoMix_ = clampf(dfcoMix_, 0.0f, 1.0f);

        if (controlCounter_ <= 0) {
            controlCounter_ = kControlTickSamples;
            const bool ignitionEnabled =
                    localCfgIgnition_ && ctlIgnitionEnabled_.load(std::memory_order_relaxed);
            gear_ = clampi(ctlGear_.load(std::memory_order_relaxed), 0, kNumGears);
            updatePhysics(effThrottle, ignitionEnabled);

            // Dynamic psychoacoustic tilt: deepen shelf above 4,500 RPM to suppress 1.5-3.8 kHz masking.
            const float highMaskRamp = clampf((rpm_ - 4500.0f) / 6500.0f, 0.0f, 1.0f);
            const float targetTiltDb = -3.8f - 3.8f * highMaskRamp;
            if (std::fabs(targetTiltDb - masterEarTiltDb_) > 0.15f) {
                masterEarTiltDb_ = targetTiltDb;
                masterEarTilt_.setHighShelf(1200.0f, masterEarTiltDb_, 0.70f, sr);
            }

            exhaust_.setParams(localExhaustFreqHz_, localExhaustResonance_,
                               localExhaustOpenness_, localCylinders_,
                               smoothedHighRpmHowl_, smoothedExhaustBass_,
                               rpmNormClamped, smoothedToneThickness_, effThrottle,
                               dfcoMix_, rpm_);

            // Update airbox Helmholtz & runner formant resonators when RPM or throttle changes.
            if (std::fabs(effThrottle - intakeThrottlePrev_) > 0.015f ||
                std::fabs(rpm_ - intakeRpmPrev_) > 120.0f) {
                intakeThrottlePrev_ = effThrottle;
                intakeRpmPrev_ = rpm_;
                const float cylFactor = (localCylinders_ == 1) ? 0.88f :
                                        (localCylinders_ == 2) ? 0.96f :
                                        (localCylinders_ <= 4) ? 1.08f : 1.18f;
                const float helmHz = clampf((115.0f + 78.0f * rpmNormClamped) * cylFactor,
                                            95.0f, 260.0f);
                const float helmGainDb = 5.5f + 7.5f * effThrottle;
                intakeHelmholtz_.setPeaking(helmHz, 3.0f, helmGainDb, sr);

                const float formantHz = clampf(390.0f + 340.0f * effThrottle + 120.0f * rpmNormClamped,
                                               360.0f, 880.0f);
                const float formantGainDb = 2.0f + 6.0f * effThrottle;
                intakeFormant_.setPeaking(formantHz, 1.9f, formantGainDb, sr);
            }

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

        // Lift-off detection & air-column rebound thud (zero allocation, smooth envelope).
        if (liftThudCooldown_ > 0.0f) liftThudCooldown_ = std::max(0.0f, liftThudCooldown_ - dt);
        liftLoadMemory_ = std::max(smoothedThrottle_, liftLoadMemory_ * liftLoadMemoryDecay_);
        if (!(liftLoadMemory_ == liftLoadMemory_)) liftLoadMemory_ = 0.0f;
        if (smoothedThrottle_ > 0.12f) liftOffLatched_ = false;
        if (!liftOffLatched_ && prevRenderThrottle_ > 0.045f && smoothedThrottle_ <= 0.045f &&
            ignitionEnabled && rpm_ > localIdleRpm_ + 550.0f && liftLoadMemory_ > 0.12f &&
            liftThudCooldown_ <= 0.0f) {
            const float load = clampf(liftLoadMemory_, 0.0f, 1.0f);
            const float rev = clampf((rpm_ - localIdleRpm_) / 7000.0f, 0.25f, 1.0f);
            const float strength = load * rev;
            liftThudEnv_ = std::max(liftThudEnv_, 0.16f + 0.24f * strength);
            liftThudPuffEnv_ = std::max(liftThudPuffEnv_, 0.14f + 0.20f * strength);
            liftThudFreqHz_ =
                    clampf(localExhaustFreqHz_ * 0.76f * (0.88f + 0.12f * rpmNormClamped), 58.0f, 108.0f);
            liftThudPhase_ = 0.0f;
            liftThudCooldown_ = 0.30f;
            liftOffLatched_ = true;
        }
        prevRenderThrottle_ = smoothedThrottle_;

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
                                  (static_cast<double>(kCycleDeg) * 0.5) * static_cast<double>(dt);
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
        float perCylIntake = 0.0f;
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
                cylJitter_[i] = 0.80f + 0.40f * (static_cast<float>(nextLcg() & 0xFFu) / 255.0f);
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
                // Frequency-guarded harmonic shimmer (prevents shrill 3kHz whistle on 5-6 cyl high RPM).
                const float cylHowlGain = (localCylinders_ == 1) ? 0.12f :
                                          (localCylinders_ <= 3) ? 0.24f :
                                          (localCylinders_ == 4) ? 0.22f :
                                          (localCylinders_ == 5) ? 0.16f : 0.13f;
                const float shimmerHz = (rpm_ / 60.0f) * (360.0f / pulseWindowDeg) * 3.0f;
                const float shimmerFade = clampf((1500.0f - shimmerHz) / 600.0f, 0.0f, 1.0f);
                const float howlAmt = smoothedHighRpmHowl_ * rpmNormClamped * cylHowlGain * shimmerFade * 0.60f;
                const float shimmer = std::sin(kTwoPi * u * 3.0f) * envWin * howlAmt;
                perCylCombust += (rawTbl * envWin + shimmer) * cylGain;

                // Air compression/vent pumping pulse (alive even when ignition is OFF!).
                // Pressure-puff shape avoids a dominant pitch-tracked sine during DFCO.
                perCylMotoring += (envWin * envWin * 0.62f + envWin * 0.26f +
                                   std::sin(u * kTwoPi) * envWin * 0.12f) *
                                  cylAsym_[i & 7];
            }

            // Intake valve opening pulse (360 deg offset from combustion in 4-stroke cycle).
            const float inDeg = wrap720(relDeg - 360.0f);
            constexpr float kIntakeWinDeg = 180.0f;
            if (inDeg < kIntakeWinDeg) {
                const float iu = inDeg / kIntakeWinDeg;
                const float inWin = std::sin(iu * kPi);
                // Smooth asymmetric suction pulse + subtle 2nd harmonic runner bark.
                perCylIntake += (inWin * inWin * 0.72f +
                                 std::sin(kTwoPi * iu * 2.0f) * inWin * 0.16f) *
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
                                   ? (68.0f + 26.0f * rpmNormClamped)
                                   : (82.0f + 38.0f * rpmNormClamped);

            // Trigger deterministic canister low-end boom pulse (replaces windy white noise).
            if (localCylinders_ <= 2 || canisterEnv_ < 0.28f) {
                canisterPhase_ = 0.0f;
            }
            canisterEnv_ = std::min(canisterEnv_ + 0.68f * f * ampJitter, 1.20f);
            canisterFreqHz_ = clampf(localExhaustFreqHz_ * (0.95f + 0.28f * rpmNormClamped), 92.0f, 168.0f);
            canisterPunchPhase_ = 0.0f;
            canisterPunchEnv_ = std::min(canisterPunchEnv_ + 0.85f * f * ampJitter, 1.35f);
            canisterPunchFreqHz_ = clampf(195.0f + 290.0f * rpmNormClamped, 195.0f, 485.0f);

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

        // Physics-based airbox intake roar:
        // Deterministic intake-valve pulse excites Helmholtz cavity + runner formant;
        // broadband throttle turbulence stays a subtle edge rather than white-noise rush.
        const float intakeRaw = nextNoise();
        intakeHpState_ = intakeHpCoef_ * (intakeHpState_ + intakeRaw - intakeHpPrevIn_);
        intakeHpPrevIn_ = intakeRaw;
        intakeLpState_ += intakeLpCoef_ * (intakeHpState_ - intakeLpState_);
        if (!(intakeLpState_ == intakeLpState_)) intakeLpState_ = 0.0f;
        const float intakePulseSrc = perCylIntake * cylNorm * 0.85f;
        const float noiseEdgeGain = 0.12f + 0.14f * (1.0f - effThrottle);
        const float intakeExc = intakePulseSrc +
                                intakeLpState_ * noiseEdgeGain * (0.30f + 0.70f * flowPulseEnv_);
        float intakeRes = intakeHelmholtz_.process(intakeExc);
        intakeRes = intakeFormant_.process(intakeRes);
        const float intakeThrottleCurve = effThrottle * 0.62f + effThrottle * effThrottle * 0.38f;
        // High-RPM closed-throttle overrun still draws strong vacuum pulses through the airbox.
        const float overrunIntakeLift = dfcoMix_ * (0.28f * rpmNormClamped);
        const float intakeAmp =
                smoothedIntakeRoar_ * (0.22f + 0.78f * intakeThrottleCurve + overrunIntakeLift) *
                (0.45f + 0.35f * rpmNormClamped) * (0.40f + 0.60f * combustMix_);
        const float intakeSig = fastTanh(intakeRes * 1.15f) * intakeAmp;

        // 1st-order crank reciprocating vibration (retained on 1-cyl too!) & 0.5-order rumble.
        const float crankFreq = rpm_ / 60.0f;
        crankSinePhase_ += crankFreq * dt;
        if (crankSinePhase_ >= 1.0f) crankSinePhase_ -= std::floor(crankSinePhase_);
        const float crankSine = std::sin(kTwoPi * crankSinePhase_);

        subOctavePhase_ += (crankFreq * 0.5f) * dt;
        if (subOctavePhase_ >= 1.0f) subOctavePhase_ -= std::floor(subOctavePhase_);
        const float subSine = std::sin(kTwoPi * subOctavePhase_);

        const float mechOrderAmt = (localCylinders_ == 1) ? 0.14f :
                                   (localCylinders_ == 2) ? 0.11f : 0.08f;
        const float mechOrderWave = (crankSine * 0.65f + subSine * 0.35f) * mechOrderAmt;

        // High-vacuum intake-manifold airflow turbulence (broadband, low modulation depth).
        const float vacRaw = nextNoise();
        vacHpState_ = vacHpCoef_ * (vacHpState_ + vacRaw - vacHpPrevIn_);
        vacHpPrevIn_ = vacRaw;
        vacLpState_ += vacLpCoef_ * (vacHpState_ - vacLpState_);
        if (!(vacLpState_ == vacLpState_)) vacLpState_ = 0.0f;
        vacLp2State_ += vacLpCoef_ * (vacLpState_ - vacLp2State_);
        if (!(vacLp2State_ == vacLp2State_)) vacLp2State_ = 0.0f;
        vacPulseSmooth_ += vacPulseSmoothCoef_ * (flowPulseEnv_ - vacPulseSmooth_);
        if (!(vacPulseSmooth_ == vacPulseSmooth_)) vacPulseSmooth_ = 0.0f;
        // Tamed low-mid vacuum air pumping (eliminates loud wind-noise rush after full lift-off).
        const float vacMod = 0.55f + 0.45f * clampf(vacPulseSmooth_, 0.0f, 1.2f);
        const float vacTurbulence = vacLp2State_ * dfcoMix_ *
                                    (0.32f + 0.25f * smoothedIntakeRoar_) *
                                    (0.35f + 0.65f * rpmNormClamped) * 0.18f * vacMod;

        const float loadScale = 0.62f + 0.38f * effThrottle;
        const float driveGain = 1.05f + 0.65f * effThrottle;
        const float rpmGain = 0.85f + 0.15f * rpmNormClamped;
        // Retain lively exhaust blowdown & combustion grain during DFCO overrun.
        const float fuelScale = 1.0f - 0.42f * dfcoMix_;
        const float crackDfcoScale = 1.0f - 0.45f * dfcoMix_;

        // Active combustion excitation (per-cylinder voice sum dominates!).
        float combustExcitation = 0.0f;
        if (combustMix_ > 0.0005f) {
            const float pulseDrive = fastTanh(ignitionSmooth_ * driveGain) * 0.52f;
            const float cylVoiceSig = perCylCombust * cylNorm * 0.96f;
            const float thumpAmt = (localCylinders_ == 1) ? 0.58f :
                                   (localCylinders_ == 2) ? 0.46f : 0.30f;
            combustExcitation = ((cylVoiceSig + pulseDrive + thumpWave * thumpAmt +
                                  crackSig * crackDfcoScale + mechOrderWave) *
                                         loadScale * rpmGain * sparkGateSmooth_ +
                                 flowSig * 0.80f * crackDfcoScale) *
                                combustMix_ * fuelScale;
        }

        // Motoring / ignition-off / DFCO pumping sound (keeps breathing as RPM coasts down!).
        float motoringExcitation = 0.0f;
        if (motoringMix_ > 0.0005f) {
            const float motorRpmScale = clampf((rpm_ - 60.0f) / 4500.0f, 0.0f, 1.0f);
            // Audible muffled pumping when ignition is off; DFCO keeps rhythmic pumping alive.
            const float rawMotor = perCylMotoring * cylNorm * 0.92f +
                                   mechOrderWave * 0.18f * (1.0f - 0.45f * dfcoMix_);
            motoringLpState_ += motoringLpCoef_ * (rawMotor - motoringLpState_);
            if (!(motoringLpState_ == motoringLpState_)) motoringLpState_ = 0.0f;
            const float offBoost = (1.0f - combustMix_) * 1.05f +
                                   0.18f * (1.0f - dfcoMix_) + 0.38f * dfcoMix_;
            motoringExcitation = motoringLpState_ * offBoost * (0.30f + 0.70f * motorRpmScale) *
                                 motoringMix_;
        }

        // Lift-off transient: damped air-column rebound + short broadband puff.
        liftThudPhase_ += liftThudFreqHz_ * dt;
        if (liftThudPhase_ >= 1.0f) liftThudPhase_ -= std::floor(liftThudPhase_);
        const float thudWave =
                (std::sin(kTwoPi * liftThudPhase_) +
                 0.16f * std::sin(2.0f * kTwoPi * liftThudPhase_)) * liftThudEnv_;
        liftThudEnv_ *= liftThudDecay_;

        const float liftPuffRaw = nextNoise();
        liftPuffHpState_ = liftPuffHpCoef_ * (liftPuffHpState_ + liftPuffRaw - liftPuffHpPrevIn_);
        liftPuffHpPrevIn_ = liftPuffRaw;
        liftPuffLpState_ += liftPuffLpCoef_ * (liftPuffHpState_ - liftPuffLpState_);
        if (!(liftPuffLpState_ == liftPuffLpState_)) liftPuffLpState_ = 0.0f;
        const float liftPuffWave = liftPuffLpState_ * liftThudPuffEnv_;
        liftThudPuffEnv_ *= liftThudPuffDecay_;

        const float liftThudDrive = thudWave * 0.14f + liftPuffWave * 0.38f;
        const float cleanExcitation =
                preExhaustDc_.process(combustExcitation + motoringExcitation + liftThudDrive +
                                      vacTurbulence * 0.65f);

        // Gentle AM combustion turbulence (kept low to eliminate multi-cyl fizz).
        const float turbRaw = nextNoise() * flowPulseEnv_ * (0.35f + 0.65f * effThrottle);
        turbLpState_ += 0.14f * (turbRaw - turbLpState_);
        if (!(turbLpState_ == turbLpState_)) turbLpState_ = 0.0f;
        const float amCombustNoise =
                turbLpState_ * (0.04f + 0.06f * smoothedCombustionCrispness_) *
                combustMix_ * sparkGateSmooth_ * crackDfcoScale;

        // Engine-block structural rumble bypass (~215 Hz LP, alive on motoring too).
        const float blockSrc = perCylCombust * cylNorm * 0.48f * combustMix_ * fuelScale +
                               motoringLpState_ * 0.42f * (1.0f - 0.35f * dfcoMix_) +
                               crankSine * 0.16f * (1.0f - 0.45f * dfcoMix_);
        blockLpState_ += blockLpCoef_ * (blockSrc - blockLpState_);
        if (!(blockLpState_ == blockLpState_)) blockLpState_ = 0.0f;
        const float blockRumble = blockLpState_ * (0.20f + 0.22f * smoothedExhaustBass_) *
                                  (0.48f + 0.52f * loadScale) *
                                  (1.0f + 0.55f * rpmNormClamped) * motoringMix_;

        // ---- Deterministic straight-through canister boom (zero wind noise floor) ----
        const float canisterTau = clampf(firingInterval * (localCylinders_ <= 2 ? 0.32f : 0.45f),
                                         0.0020f, 0.0110f);
        canisterEnv_ *= std::exp(-dt / canisterTau);
        canisterPhase_ += canisterFreqHz_ * dt;
        if (canisterPhase_ >= 1.0f) canisterPhase_ -= std::floor(canisterPhase_);
        const float cp = kTwoPi * canisterPhase_;
        const float canisterTone = (0.64f * std::sin(cp) +
                                    0.28f * std::sin(2.0f * cp) +
                                    0.12f * std::sin(3.0f * cp)) * canisterEnv_;
        // Very subtle AM-gated exhaust grit (never broadband rushing wind).
        canisterGritLp_ += 0.12f * (nextNoise() * flowPulseEnv_ - canisterGritLp_);
        if (!(canisterGritLp_ == canisterGritLp_)) canisterGritLp_ = 0.0f;
        const float boomDfcoFloor = 1.0f - 0.42f * dfcoMix_;
        const float boomRpmScale = 0.85f + 0.65f * rpmNormClamped;
        const float boomGain = (0.28f + 0.44f * smoothedExhaustBass_) *
                               (0.62f + 0.38f * effThrottle) * boomDfcoFloor *
                               boomRpmScale * (0.35f + 0.65f * combustMix_);
        // 180-550 Hz short combustion impact punch cuts through high-RPM masking above 5,000 RPM.
        const float punchTau = clampf(firingInterval * 0.24f, 0.0012f, 0.0045f);
        canisterPunchEnv_ *= std::exp(-dt / punchTau);
        canisterPunchPhase_ += canisterPunchFreqHz_ * dt;
        if (canisterPunchPhase_ >= 1.0f) canisterPunchPhase_ -= std::floor(canisterPunchPhase_);
        const float punchWave = std::sin(kTwoPi * canisterPunchPhase_) * canisterPunchEnv_;
        const float punchBoost = 0.35f + 0.65f * clampf((rpm_ - 3500.0f) / 6500.0f, 0.0f, 1.0f);
        const float canisterPunch = punchWave * punchBoost * (0.28f + 0.32f * smoothedExhaustBass_) *
                                    (0.55f + 0.45f * effThrottle) * combustMix_ * boomDfcoFloor;

        const float canisterBoom =
                warmExhaustShape(canisterTone + canisterGritLp_ * 0.08f, 0.30f) * boomGain;

        // ---- Smooth clutch-cut dip during gear shift gap (~10 ms ramp, no hard click) ----
        const float shiftDipTarget = (clutchCutTimer_ > 0.0f) ? 0.48f : 1.0f;
        shiftDipGain_ += (shiftDipTarget - shiftDipGain_) * std::min(1.0f, 100.0f * dt);

        // ---- Exhaust DSP ----
        const float wet = exhaust_.process(cleanExcitation + amCombustNoise, valveOpen);
        const float openScale = 0.62f + 0.48f * localExhaustOpenness_;
        const float popDuck = 1.0f - 0.26f * clampf(popEnv_, 0.0f, 1.0f);
        // Route airbox intake, canister boom & mid-bass punch directly to preMaster.
        float preMaster = ((wet * exhaust_.wetMix() + cleanExcitation * exhaust_.dryMix()) * openScale +
                           blockRumble + intakeSig * 0.44f + canisterBoom * 0.44f +
                           canisterPunch * 0.36f) *
                          shiftDipGain_ * popDuck +
                          thudWave * 0.04f + liftPuffWave * 0.05f + vacTurbulence * 0.10f;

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
        // ---- Dog-ring gearbox engagement clunk ("pah/thunk"), bypasses exhaust DSP ----
        float clunkSig = 0.0f;
        if (clunkEnv_ > 0.001f || clunkNoiseEnv_ > 0.001f) {
            clunkFreqHz_ += (95.0f - clunkFreqHz_) * (dt * 42.0f);
            clunkPhase_ += clunkFreqHz_ * dt;
            if (clunkPhase_ >= 1.0f) clunkPhase_ -= std::floor(clunkPhase_);
            const float clunkBody = std::sin(kTwoPi * clunkPhase_) * clunkEnv_;
            const float cRaw = nextNoise();
            clunkHpState_ = clunkHpCoef_ * (clunkHpState_ + cRaw - clunkHpPrevIn_);
            clunkHpPrevIn_ = cRaw;
            clunkLpState_ += clunkLpCoef_ * (clunkHpState_ - clunkLpState_);
            if (!(clunkLpState_ == clunkLpState_)) clunkLpState_ = 0.0f;
            const float clunkSnap = clunkLpState_ * clunkNoiseEnv_ * 0.72f;
            clunkSig = fastTanh((clunkBody * 0.95f + clunkSnap) * 1.20f) * 0.22f * clunkGain_;
            clunkEnv_ *= clunkEnvDecay_;
            clunkNoiseEnv_ *= clunkNoiseDecay_;
        }

        // Mix gearbox clunk BEFORE masterEarTilt_ so it sits inside the same acoustic body.
        const float tilted = masterEarTilt_.process(preMaster + clunkSig);
        const float dcBlocked = masterDc_.process(tilted);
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
    Biquad masterEarTilt_;
    float masterEarTiltDb_ = -3.8f;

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
    float clutchCutTimer_ = 0.0f;
    float clutchCutDuration_ = 0.050f;
    float shiftDipGain_ = 1.0f;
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
    Biquad intakeHelmholtz_;
    Biquad intakeFormant_;
    float intakeThrottlePrev_ = -1.0f;
    float intakeRpmPrev_ = -1.0f;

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

    // DFCO / overrun acoustics (audio-thread only).
    bool dfcoActive_ = false;
    float dfcoDelayTimer_ = 0.0f;
    float dfcoMix_ = 0.0f;
    float dfcoAttackCoef_ = 0.002f;
    float dfcoReleaseCoef_ = 0.0007f;
    float prevRenderThrottle_ = 0.0f;
    float liftLoadMemory_ = 0.0f;
    float liftLoadMemoryDecay_ = 0.99995f;
    bool liftOffLatched_ = false;
    float liftThudEnv_ = 0.0f;
    float liftThudPhase_ = 0.0f;
    float liftThudFreqHz_ = 86.0f;
    float liftThudDecay_ = 0.9998f;
    float liftThudCooldown_ = 0.0f;
    float liftThudPuffEnv_ = 0.0f;
    float liftThudPuffDecay_ = 0.9994f;
    float liftPuffHpPrevIn_ = 0.0f;
    float liftPuffHpState_ = 0.0f;
    float liftPuffHpCoef_ = 0.97f;
    float liftPuffLpState_ = 0.0f;
    float liftPuffLpCoef_ = 0.08f;
    float vacHpPrevIn_ = 0.0f;
    float vacHpState_ = 0.0f;
    float vacHpCoef_ = 0.97f;
    float vacLpState_ = 0.0f;
    float vacLp2State_ = 0.0f;
    float vacLpCoef_ = 0.13f;
    float vacPulseSmooth_ = 0.0f;
    float vacPulseSmoothCoef_ = 0.002f;

    // Straight-through absorptive canister boom (deterministic firing-pulse resonator, zero wind floor).
    float canisterPhase_ = 0.0f;
    float canisterEnv_ = 0.0f;
    float canisterFreqHz_ = 112.0f;
    float canisterGritLp_ = 0.0f;
    float canisterPunchPhase_ = 0.0f;
    float canisterPunchEnv_ = 0.0f;
    float canisterPunchFreqHz_ = 240.0f;

    // Gearbox dog-ring engagement clunk ("pah/thunk", strongest on N->1).
    float clunkEnv_ = 0.0f;
    float clunkEnvDecay_ = 0.9990f;
    float clunkPhase_ = 0.0f;
    float clunkFreqHz_ = 155.0f;
    float clunkNoiseEnv_ = 0.0f;
    float clunkNoiseDecay_ = 0.995f;
    float clunkHpPrevIn_ = 0.0f;
    float clunkHpState_ = 0.0f;
    float clunkHpCoef_ = 0.85f;
    float clunkLpState_ = 0.0f;
    float clunkLpCoef_ = 0.34f;
    float clunkGain_ = 1.0f;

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
        combs_[c].delaySamples = static_cast<float>(kMinDelaySamples);
    }

    headerEq_.reset();
    bodyShelf_.reset();
    chestPeak_.reset();
    howlPeak_.reset();
    tiltShelf_.reset();
    pipeLp_.reset();

    smoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.018f * static_cast<float>(sampleRate_))), 0.0f, 1.0f);

    currentEffectiveFreq_ = -1.0f;
    trackedFreq_ = -1.0f;
    overrun_ = 0.0f;
    lastTubeSum_ = 0.0f;
    updated_ = false;

    setParams(118.0f, 0.58f, 0.72f, 4, 0.72f, 0.60f, 0.0f, 0.60f, 0.0f, 0.0f);
}

void ExhaustDsp::setParams(float freqHz, float resonance, float openness, int cylinders,
                           float howl, float bass, float rpmNorm,
                           float thickness, float throttle, float overrun,
                           float rpm) noexcept {
    const float f = clampf(freqHz, 55.0f, 200.0f);
    const float r = clampf(resonance, 0.0f, 1.0f);
    const float o = clampf(openness, 0.0f, 1.0f);
    const float h = clampf(howl, 0.0f, 1.0f);
    const float b = clampf(bass, 0.0f, 1.0f);
    const float rn = clampf(rpmNorm, 0.0f, 1.0f);
    const float th = clampf(thickness, 0.0f, 1.0f);
    const float tr = clampf(throttle, 0.0f, 1.0f);
    const float ov = clampf(overrun, 0.0f, 1.0f);
    const int cyl = clampi(cylinders, 1, 6);
    const float sr = static_cast<float>(sampleRate_);
    overrun_ = ov;

    // Dynamic exhaust-gas temperature compensation (c ~ 331.3 * sqrt(1 + T/273.15)):
    // ~300C idle/coast (~480 m/s) -> ~580C WOT high RPM (~575 m/s), ~+18% resonance shift.
    // On overrun, converge the shift toward the base pipe frequency instead of chasing falling RPM.
    const float tempShift = 1.0f + 0.18f * clampf(0.55f * rn + 0.45f * tr, 0.0f, 1.0f) *
                                           (1.0f - 0.78f * ov);
    const float effFreq = clampf(f * tempShift, 55.0f, 260.0f);

    // Keep feedback & howl restrained on higher cylinder counts to prevent harsh piercing hiss.
    float cylFbScale = 0.70f;
    float cylWetScale = 0.76f;
    float cylDryBoost = 0.0f;
    float cylHowlScale = 0.78f;
    if (cyl == 1) {
        cylFbScale = 0.28f;
        cylWetScale = 0.44f;
        cylDryBoost = 0.40f;
        cylHowlScale = 0.52f;
    } else if (cyl == 2) {
        cylFbScale = 0.48f;
        cylWetScale = 0.60f;
        cylDryBoost = 0.28f;
        cylHowlScale = 0.70f;
    } else if (cyl == 3) {
        cylFbScale = 0.60f;
        cylWetScale = 0.72f;
        cylDryBoost = 0.20f;
        cylHowlScale = 0.80f;
    } else if (cyl == 5) {
        cylFbScale = 0.58f;
        cylWetScale = 0.74f;
        cylDryBoost = 0.16f;
        cylHowlScale = 0.60f;
    } else if (cyl >= 6) {
        cylFbScale = 0.54f;
        cylWetScale = 0.72f;
        cylDryBoost = 0.16f;
        cylHowlScale = 0.50f;
    } else {
        cylDryBoost = 0.18f;
    }

    const float baseFb = 0.05f + r * 0.78f;
    targetFreq_ = effFreq;
    targetFeedback_ = clampf(baseFb * cylFbScale * (1.0f - 0.22f * ov), 0.0f, kMaxFeedback);

    // Waveguide loop damping: openness opens the tube; overrun automatically converges brightness.
    const float loopSrc = clampf(o * 0.96f + rn * 0.04f, 0.0f, 1.0f);
    const float loopLpHz = 420.0f * std::pow(5400.0f / 420.0f, loopSrc * (1.0f - 0.58f * ov));
    targetDampCoef_ = std::max(onePoleCoef(loopLpHz, sr), 0.015f);

    targetGain_ = (0.68f + o * 0.74f) * (1.0f - 0.14f * ov);
    targetWetMix_ = clampf((0.24f + r * 0.64f) * cylWetScale * (1.0f - 0.18f * ov), 0.10f, 0.84f);
    targetDryMix_ = clampf((0.78f - r * 0.28f) + cylDryBoost * 0.28f + 0.10f * ov, 0.28f, 0.94f);

    // 1. Header primary pipe resonance peaking EQ (stronger & clearly tied to effFreq).
    headerEq_.setPeaking(effFreq * 2.0f, 2.0f, (3.0f + r * 6.5f) * (1.0f - 0.35f * ov), sr);

    // 2. Low-mid body Low-Shelf: stays anchored at high RPM instead of thinning out.
    const float shelfDb = -1.5f + b * 12.5f + rn * 4.5f - 1.0f * ov;
    bodyShelf_.setLowShelf(clampf(effFreq * 1.90f, 180.0f, 340.0f), shelfDb + 1.5f, 0.78f, sr);

    // 3. Dynamic firing-fundamental chest roar peaking EQ (220..680 Hz body support).
    const float firingHz = (rpm > 100.0f) ? (rpm * static_cast<float>(cyl) / 120.0f)
                                          : (effFreq * 1.5f);
    const float chestFreq = clampf(firingHz * 0.95f, 220.0f, 680.0f);
    const float chestDb = (3.5f + b * 5.2f + 3.2f * rn) * (1.0f - 0.20f * ov);
    chestPeak_.setPeaking(chestFreq, 1.05f, chestDb, sr);

    // 4. Warm straight-through roar peaking EQ (absorptive packing tames harsh >1.5kHz fizz).
    const float howlFreq = 850.0f + 550.0f * rn;
    const float howlDb = (h * cylHowlScale) * (0.3f + 1.0f * rn) *
                         (1.0f - 0.65f * ov);
    howlPeak_.setPeaking(howlFreq, 1.05f, howlDb, sr);

    // 5. High-shelf brightness tilt for toneThickness (tamed top boost, smooth overrun dark tilt).
    const float tiltDb = (-10.5f + th * 9.5f - 3.5f * rn) * (1.0f - 0.45f * ov) - 2.5f * ov;
    tiltShelf_.setHighShelf(1400.0f, tiltDb, 0.75f, sr);

    // 6. 2nd-order openness Low-Pass: cap 5-6 cyl high-RPM brightness; stabilize floor on overrun.
    const float maxPipeHz = (cyl >= 6) ? 2600.0f : (cyl == 5 ? 2800.0f : 3200.0f);
    const float pipeSrc = clampf(o * 0.95f + rn * 0.05f, 0.0f, 1.0f);
    const float activePipeLpHz = 520.0f * std::pow(maxPipeHz / 520.0f, pipeSrc);
    const float overrunPipeLpHz = 1650.0f + 850.0f * o;
    const float pipeLpHz = activePipeLpHz * (1.0f - ov) + overrunPipeLpHz * ov;
    pipeLp_.setLowPass(pipeLpHz, 0.70f, sr);

    if (!updated_) {
        feedback_ = targetFeedback_;
        dampCoef_ = targetDampCoef_;
        gain_ = targetGain_;
        dryMix_ = targetDryMix_;
        wetMix_ = targetWetMix_;
        updated_ = true;
    }

    if (trackedFreq_ < 0.0f || currentEffectiveFreq_ < 0.0f) {
        trackedFreq_ = effFreq;
        currentEffectiveFreq_ = effFreq;
        applyDelayLengths(effFreq);
    } else {
        float tracked = effFreq;
        if (ov > 0.01f) {
            // Slew-limit resonance tracking during overrun so delay lengths do not chase falling RPM.
            const float maxStep = 0.012f + 0.10f * (1.0f - ov);
            tracked = trackedFreq_ + clampf(effFreq - trackedFreq_, -maxStep, maxStep);
        }
        trackedFreq_ = tracked;
        if (std::fabs(trackedFreq_ - currentEffectiveFreq_) > 0.35f) {
            currentEffectiveFreq_ = trackedFreq_;
            applyDelayLengths(currentEffectiveFreq_);
        }
    }
}

void ExhaustDsp::applyDelayLengths(float effFreqHz) noexcept {
    if (bufSize_ <= 0) return;
    const float sr = static_cast<float>(sampleRate_);
    const float baseDelay = sr / std::max(effFreqHz, 20.0f);
    const int32_t maxDelay = bufSize_ - 2;
    static constexpr float kTubeRatios[kNumCombs] = {1.0f, 1.37f, 1.79f, 2.23f};
    for (int c = 0; c < kNumCombs; ++c) {
        float d = baseDelay * kTubeRatios[c];
        d = clampf(d, static_cast<float>(kMinDelaySamples), static_cast<float>(maxDelay));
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
    const float ventGain = (0.84f + 0.32f * vOpen) * (1.0f - 0.10f * overrun_);
    const float dc = clampf(dampCoef_, 0.001f, 1.0f);
    const float g = clampf(gain_, 0.0f, 1.8f);

    // Richer warm even-harmonic saturation adds high-RPM body & missing-fundamental weight.
    const float inputDrive = (0.86f + 0.14f * clampf(targetFreq_ / 220.0f, 0.0f, 1.0f)) *
                             (1.0f - 0.18f * overrun_);
    const float inputBias = 0.28f * (1.0f - 0.20f * overrun_);
    const float input = warmExhaustShape(in * inputDrive, inputBias);
    static constexpr float kTubeWeights[kNumCombs] = {0.42f, 0.25f, 0.19f, 0.14f};
    const float crossCoupling = 0.025f * lastTubeSum_;
    float sum = 0.0f;

    for (int c = 0; c < kNumCombs; ++c) {
        Comb& comb = combs_[c];
        float readPos = static_cast<float>(comb.writeIdx) - comb.delaySamples;
        while (readPos < 0.0f) readPos += static_cast<float>(bufSize_);
        while (readPos >= static_cast<float>(bufSize_)) readPos -= static_cast<float>(bufSize_);
        const int32_t idx0 = static_cast<int32_t>(readPos);
        const int32_t idx1 = (idx0 + 1 >= bufSize_) ? 0 : (idx0 + 1);
        const float frac = readPos - static_cast<float>(idx0);

        const float d0 = comb.buffer[static_cast<size_t>(idx0)];
        const float d1 = comb.buffer[static_cast<size_t>(idx1)];
        const float delayed = d0 + (d1 - d0) * frac;
        comb.lpState += dc * (delayed - comb.lpState);
        if (!(comb.lpState == comb.lpState)) comb.lpState = 0.0f;

        const float writeVal = fastTanh(input * 0.56f + fb * comb.lpState + crossCoupling);
        comb.buffer[static_cast<size_t>(comb.writeIdx)] = writeVal;
        comb.writeIdx = (comb.writeIdx + 1 >= bufSize_) ? 0 : (comb.writeIdx + 1);

        sum += delayed * kTubeWeights[c];
    }
    if (!(sum == sum)) sum = 0.0f;
    lastTubeSum_ = sum;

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
    trackedFreq_ = -1.0f;
    overrun_ = 0.0f;
    lastTubeSum_ = 0.0f;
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
                   float thickness = 0.60f, float throttle = 0.0f,
                   float overrun = 0.0f, float rpm = 0.0f) noexcept;

    float process(float in, float valveOpen = 0.0f) noexcept;

    void reset() noexcept;

    float dryMix() const noexcept { return dryMix_; }
    float wetMix() const noexcept { return wetMix_; }

private:
    struct Comb {
        std::vector<float> buffer;
        int32_t writeIdx = 0;
        float delaySamples = 1.0f;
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
    float trackedFreq_ = -1.0f;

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
    float overrun_ = 0.0f;
    float lastTubeSum_ = 0.0f;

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
        const val MIN_GEAR = 0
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

        // ---- 引擎基礎 ----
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
                        label = if (gear == 0) "N" else gear.toString(),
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
                hint = "← 溫潤收斂 ｜ 金屬咆哮 →",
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
````markdown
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
````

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
