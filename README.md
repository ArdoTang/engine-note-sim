# engine-note-sim 專案狀態與 Android／Web 共生架構

> 更新日期：2026-12-27（完成 Android App & Web PWA 共生初版與 Web 多點觸控操作優化）  
> 適用程式庫：`com.example.engine_note_sim`（`minSdk = 35`、`compileSdk = 37`、`targetSdk = 37`、AGP `9.5.3`、Gradle `9.6.0`、Kotlin `2.2.10`、Oboe `1.11.2`、C++17）  
> 共用 DSP 核心：`core/`（純 C++17、零 Android／Oboe 依賴、無例外、無 RTTI、零動態配置）  
> 參數契約：Android JNI（`NativeAudioBridge.nativeSetConfig`）與 Web Wasm（`wasm_set_config`）皆維持 **23 個參數** 1:1 對齊。

---

## 1. 共生專案目錄結構（Single Source of Truth）

```text
engine-note-sim/
├── core/                         # 共用純 C++17 DSP 核心（Android + Web Wasm 唯一編譯來源）
│   ├── EngineSynth.cpp
│   ├── EngineSynth.h
│   ├── ExhaustDsp.cpp
│   └── ExhaustDsp.h
├── app/                          # Android App（Jetpack Compose + Oboe + JNI）
│   ├── src/main/cpp/
│   │   ├── CMakeLists.txt        # 直接編譯 ../../../../core/{EngineSynth,ExhaustDsp}.cpp
│   │   ├── jni_bridge.cpp
│   │   ├── OboePlayer.cpp
│   │   └── OboePlayer.h
│   └── src/main/java/com/example/engine_note_sim/
│       ├── audio/                # NativeAudioBridge, TelemetryBuffer
│       ├── model/                # EngineConfig (23 參數與曲軸預設)
│       ├── ui/dashboard/         # Tachometer, Oscilloscope, ShiftLights, ThrottleZone, TuningSheet
│       ├── EngineViewModel.kt
│       └── MainActivity.kt
├── web/                          # Web PWA 共生版（Standalone Wasm + AudioWorklet + Vite + TS）
│   ├── wasm/
│   │   └── wasm_bridge.cpp       # C-ABI 匯出（23 參數對齊 JNI）
│   ├── scripts/
│   │   └── build-wasm.sh         # Emscripten 編譯腳本 → public/wasm/engine_synth.wasm
│   ├── public/
│   │   └── engine-worklet.js     # 單執行緒 Wasm AudioWorkletProcessor（免 SharedArrayBuffer）
│   ├── src/
│   │   ├── main.ts               # 儀表板主流程、Pointer 事件與 requestAnimationFrame 迴圈
│   │   ├── style.css             # 深色儀表樣式（支援 safe-area 與 touch-action: none）
│   │   ├── types/engine.ts       # EngineConfig / CrankPreset（對應 EngineConfig.kt）
│   │   ├── audio/EngineAudioClient.ts
│   │   └── ui/                   # palette, tachometer, oscilloscope, shiftLights, throttleZone, tuningDrawer
│   ├── index.html
│   ├── package.json
│   ├── tsconfig.json
│   └── vite.config.ts            # base: '/engine-note-sim/' + vite-plugin-pwa
├── .github/workflows/
│   └── deploy-web.yml            # GitHub Actions 自動編譯 Wasm 並部署 GitHub Pages（Weblize 分支）
└── README.md
```

---

## 2. 目前功能與平台完成度

### 2.1 Android App & 共用 C++17 核心

| 模組 | 狀態 | 關鍵實作摘要 |
|---|---|---|
| **共用 DSP 核心抽離（`core/`）** | 已完成 | 將 `EngineSynth.{h,cpp}` 與 `ExhaustDsp.{h,cpp}` 抽離至根目錄 `core/`；Android `CMakeLists.txt` 直接引用 `../../../../core` 進行編譯。 |
| **四行程曲軸與點火時序** | 已完成 | 修正角速度為 `(rpm/60) * (kCycleDeg * 0.5) * dt`（`360°/圈`），精確支援 `1`–`6` 缸與非等間隔點火（如 `270°` 雙缸、`T-plane` 三缸、`c4_cross` 十字曲軸 `0-270-450-540`）。 |
| **直通改裝管聲學與心理聲學** | 已完成 | 確定性鎖相 `canisterBoom` ＋ `195–485 Hz` `canisterPunch` ＋ 四管分數延遲互耦波導（動態排氣溫度聲速補償）；動態 `masterEarTilt_`（`1,200 Hz`, `-3.8 dB → -7.6 dB`）抑制高轉刺耳頻段。 |
| **怠速連貫性與餘韻** | 已完成 | 放寬低轉衰減上限：`thumpTau`（`28 ms`）、`canisterTau`（`36 ms`）、`flowTau`（`40 ms`）、`slowTau`（`14 ms`），保留單／雙缸低轉脈動顆粒感。 |
| **變速箱 `N-1-2-3-4-5-6` 與換檔頓挫** | 已完成 | `MIN_GEAR = 0`（`0` 顯示 `"N"`）；升檔離合器切離依檔位遞減，`clunkSig` 混入 `preMaster`（`420–1,400 Hz`）呈現入檔犬齒金屬聲。 |
| **空檔拉轉、油門曲線、熄火保護** | 已完成 | 油門採 `std::pow(rawT, 1.6f)` 非線性曲線；入檔熄火維持 `clutchLocked_ = true` 減速；DFCO 斷油 `180 ms` 延遲與回火 UI 狀態鎖存。 |
| **Android 儀表板與音訊焦點** | 已完成 | Compose `Canvas` 繪圖快取、固定高度狀態列、`ThrottleZone` 多點觸控平滑回彈（`48 ms`），並支援 `AudioFocus` 與耳機拔除自動靜音（`ACTION_AUDIO_BECOMING_NOISY`）。 |

### 2.2 Web PWA 共生初版（`web/`）

| 模組 | 狀態 | 關鍵實作摘要 |
|---|---|---|
| **Wasm C-ABI 橋接（`wasm_bridge.cpp`）** | 已完成（待 `emcc` 編譯） | 透過 `wasm_create` / `wasm_set_config`（23 參數）/ `wasm_set_controls` / `wasm_render` / `wasm_read_telemetry` 直接封裝 `core/EngineSynth`。 |
| **單執行緒 `AudioWorklet`（`engine-worklet.js`）** | 已完成 | 直接以 `WebAssembly.instantiate` 載入 standalone `engine_synth.wasm`，避開 GitHub Pages 不支援 `COOP`/`COEP` 導致 `SharedArrayBuffer` 無法使用的限制；以 Transferable `Float32Array`（520 floats）約 `60 Hz` 回傳遙測。 |
| **音訊生命週期（`EngineAudioClient.ts`）** | 已完成 | 需點擊「啟動引擎」解鎖 `AudioContext`（相容 iOS Safari 限制）；監聽 `visibilitychange` 於背景自動暫停／恢復。 |
| **多點觸控與零延遲操作（`main.ts`, `throttleZone.ts`, `style.css`）** | 已完成 | 移除 `setPointerCapture` 並改以 `window` 追蹤指標移動與放開，避免行動瀏覽器在按住油門時鎖死其他 `<button>`；升／降檔與點火按鈕改採 `touchstart` + `pointerdown` 雙軌去重（`80 ms` 防連觸）即時觸發，全域套用 `touch-action: none`（保留 `.drawer-body` `pan-y` 捲動）。 |
| **儀表板與 23 參數調校面板** | 已完成 | 離屏 `<canvas>` 快取轉速錶靜態層、512 點即時波形示波器、7 顆換檔燈、完整 23 參數調校抽屜。 |
| **PWA 與 GitHub Pages CI/CD** | 已完成 | `vite.config.ts` 設定 `base: '/engine-note-sim/'` 與 `vite-plugin-pwa`；`.github/workflows/deploy-web.yml` 監聽 `Weblize` 分支自動編譯 Wasm 與部署。 |

> **註記**：`web/public/wasm/engine_synth.wasm` 由編譯腳本動態產生，未直接提交至版控。本機開發時請先執行 `npm run build:wasm`，或推送至 `Weblize` 分支由 GitHub Actions 自動建置部署。

---

## 3. 本機建置與驗證指令

### 3.1 Android App
以 Android Studio 開啟專案根目錄並執行 Sync / Run，或透過 Gradle 建置（需本機具備 Android SDK / NDK `30.0.16248370` 與 CMake `4.4.5`）。

### 3.2 Web PWA（需 Node.js 20+ 與 Emscripten SDK `3.1.74`）
```bash
# 1. 安裝前端相依套件
cd web
npm install

# 2. 使用 Emscripten 將共用 core/ 編譯為 standalone Wasm
#    輸出：web/public/wasm/engine_synth.wasm
npm run build:wasm

# 3. 本機啟動開發伺服器
npm run dev

# 4. 正式建置（含 TypeScript 型別檢查與 PWA Service Worker）
npm run build
```

---

## 4. 下一步建議（Roadmap）

1. **補齊 Web PWA 圖示檔案**：目前 `web/index.html` 與 `web/vite.config.ts` 已設定 `icons/icon.svg`，但 `web/public/icons/` 尚未建立實體檔案；建議補上 `icon.svg` 及 `192×192`、`512×512` PNG 圖示，確保離線快取與 iOS「加入主畫面」正常顯示。
2. **清理 `app/src/main/cpp/` 重複原始碼**：`app/src/main/cpp/` 內仍留有舊版 `EngineSynth.{h,cpp}` 與 `ExhaustDsp.{h,cpp}`（雖然 `CMakeLists.txt` 已指向根目錄 `core/`），建議移除避免日後誤改不同步。
3. **實機 Wasm 音訊驗證**：於桌面 Chrome、Android Chrome 與 iOS Safari 實測 `AudioWorklet` 延遲、高轉速爆音狀況與背景切換恢復。
4. **跨平台參數 Preset 匯出／匯入**：在 Android 與 Web 共用 JSON 格式的引擎設定檔（對應 23 個參數），支援一鍵分享調校。
5. **鍵盤／手把快捷操作（Web 桌面端）**：新增桌面端空白鍵／方向鍵控制油門與換檔，提升桌機瀏覽器操作體驗。

---

## 5. 演進紀錄摘要

- **2026-12-27（修復按住油門時無法換檔／點火）**：移除 `ThrottleZoneControl` 的 `setPointerCapture` 改由 `window` 追蹤指標（解決 Chrome／Android WebView 捕獲狀態吞掉第二指按鈕事件的問題）；按鈕改用 `touchstart` + `pointerdown` 雙軌去重觸發，並於全域加入 `touch-action: none` 與 `overscroll-behavior: none`。
- **2026-12-27（Web 操作優化）**：將 Web 端點火與升／降檔按鈕改為 `pointerdown` 觸發消除延遲；重構 `ThrottleZoneControl` 支援多點觸控（`Map` 追蹤多指）以免換檔時中斷油門。
- **2026-12-27（共生初版）**：抽離共用純 C++17 核心至 `core/`；更新 Android `CMakeLists.txt` 引用共用核心；建立 `web/` PWA 初版（`wasm_bridge.cpp`、`build-wasm.sh`、`engine-worklet.js`、Vite + TypeScript 儀表板與 23 參數調校面板）；新增 `.github/workflows/deploy-web.yml`。
- 修正曲軸角速度 `kCycleDeg → kCycleDeg * 0.5`（解決四行程誤變二行程 2 倍速 BUG）；放寬怠速 `thumpTau` / `canisterTau` / `flowTau` / `slowTau` 上限。
- `clunkSig` 融入 `preMaster`、`shiftDipGain_` 平滑化；空檔慣量下調；油門改 `pow(t, 1.6)`；修復熄火靜音與重啟轉速瞬移；五六檔離合器間隔縮短至 `25 ms`；動態 `masterEarTilt_` 與 `canisterPunch`；`localDefaultGear_` 下限修正為 `0`。
- `canisterBoom` 改為確定性鎖相共振器以消除風噪、收斂 `vacTurbulence`；開放空檔 `MIN_GEAR = 0` 與離合器間隙；新增齒輪犬齒入檔「啪」聲；整合多解析度與 Adaptive APP 圖示。
- 導入人耳心理聲學（ISO 226 / A-weighting）`masterEarTilt_` 校準，將轟鳴集中於手機喇叭可聽的 `180–420 Hz`。
- 修正高轉速低頻衰減與高頻暴增比例失衡（改善 `+14.4 dB` 傾斜）；Per-Cylinder Voice 迴圈、雙源進氣共振器（Helmholtz + Formant）、平滑 DFCO 過渡與高轉哨音防護。
