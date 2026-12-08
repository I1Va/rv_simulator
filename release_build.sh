#!/bin/bash

cmake -S . -B build -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=OFF
BUILD_JOBS=8
cmake --build build -j "$BUILD_JOBS"
# ./build/rv_simulator

# ./build.sh && ./build/rv_simulator -s 1 -i examples/initial_state -f examples/final_state examples/sum.elf
