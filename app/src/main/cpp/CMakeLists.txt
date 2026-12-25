cmake_minimum_required(VERSION 3.22.1)
project("engine_synth")

find_package(oboe REQUIRED CONFIG)

add_library(engine_synth SHARED
        jni_bridge.cpp
)

target_link_libraries(engine_synth
        oboe::oboe
        log
)