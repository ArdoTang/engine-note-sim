cmake_minimum_required(VERSION 3.22.1)
project("engine_synth")

find_package(oboe REQUIRED CONFIG)

set(CORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../core")

add_library(engine_synth SHARED
        jni_bridge.cpp
        OboePlayer.cpp
        "${CORE_DIR}/EngineSynth.cpp"
        "${CORE_DIR}/ExhaustDsp.cpp"
)

target_include_directories(engine_synth PRIVATE
        "${CORE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_compile_features(engine_synth PRIVATE cxx_std_17)
target_compile_options(engine_synth PRIVATE -fno-exceptions -fno-rtti)

target_link_libraries(engine_synth
        oboe::oboe
        log
)
