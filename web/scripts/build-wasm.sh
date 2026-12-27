#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WEB_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
ROOT_DIR="$(cd "${WEB_DIR}/.." && pwd)"
CORE_DIR="${ROOT_DIR}/core"
OUT_DIR="${WEB_DIR}/public/wasm"

if ! command -v emcc >/dev/null 2>&1; then
  echo "Error: emcc not found. Please install/activate Emscripten SDK (emsdk) first." >&2
  echo "  https://emscripten.org/docs/getting_started/downloads.html" >&2
  exit 1
fi

mkdir -p "${OUT_DIR}"

# Single-threaded standalone Wasm module for AudioWorklet (no SharedArrayBuffer / COOP / COEP required).
# Emits engine_synth.wasm only (loaded directly via WebAssembly.instantiate inside AudioWorkletProcessor).
emcc \
  "${WEB_DIR}/wasm/wasm_bridge.cpp" \
  "${CORE_DIR}/EngineSynth.cpp" \
  "${CORE_DIR}/ExhaustDsp.cpp" \
  -I"${CORE_DIR}" \
  -std=c++17 \
  -O3 \
  -fno-exceptions \
  -fno-rtti \
  -sSTANDALONE_WASM=1 \
  --no-entry \
  -sFILESYSTEM=0 \
  -sINITIAL_MEMORY=8388608 \
  -sALLOW_MEMORY_GROWTH=0 \
  -sEXPORTED_FUNCTIONS='["_wasm_telemetry_size","_wasm_max_ignition_angles","_wasm_alloc","_wasm_free","_wasm_create","_wasm_destroy","_wasm_prepare","_wasm_set_config","_wasm_set_controls","_wasm_render","_wasm_read_telemetry"]' \
  -o "${OUT_DIR}/engine_synth.wasm"

echo "Built ${OUT_DIR}/engine_synth.wasm"
