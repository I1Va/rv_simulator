# RISC-V RV32 Simulator

`rv_simulator` runs statically linked 32-bit RISC-V ELF programs. It executes RV32I, M, and Zbb instructions and uses native C++ `float` for F. Zicsr provides access to the floating-point CSRs. The floating-point implementation uses the host's exception flags and supports nearest-even, toward zero, down, and up rounding.

## Build and run a program

Build the interpreter with CMake 3.20 or newer and a C++20 compiler with `std::format` support.

```bash
git clone https://github.com/I1Va/rv_simulator.git
cd rv_simulator
cmake -S . -B build -DBUILD_TESTS=OFF
cmake --build build --target rv_simulator -j
```

Run the bundled ELF from the repository root.

```bash
./build/rv_simulator examples/hello.elf
```

This prints `Hello World!` and exits with status `0`. To run your own program, use `./build/rv_simulator <elf> [args...]`. Arguments after the ELF path are passed to the guest. The interpreter connects guest reads and writes to stdin and stdout and returns the guest's exit status to the shell.

## Debug a program

Put simulator options before the ELF path.

```bash
./build/rv_simulator --trace -s 10 examples/sum.elf
./build/rv_simulator --interactive examples/sum.elf
```

| Option | Behavior |
| --- | --- |
| `-s, --steps <n>` | Execute at most `n` instructions. |
| `--trace` | Print instruction addresses, decoded instructions, and register state to stderr. |
| `--interactive` | Open the debugger prompt. |
| `--disable-logs` | Suppress simulator logs, including in interactive mode. |
| `-i, --init_state <path>` | Load an initial state file. A leading `@` keeps the ELF entry point as the initial PC. |
| `-f, --final_state <path>` | Save the final PC and the 32 integer registers, one hex value per line. |
| `-h, --help` | Show command-line help. |

At the interactive prompt, type `h` for help, `s [n]` to step, `r` to print registers, `m <addr>` to inspect memory, `p <addr>` to set the PC, or `q` to quit.

For example, load the bundled register state, execute three instructions, and save the result.

```bash
./build/rv_simulator -s 3 -i examples/initial_state \
  -f /tmp/rv-final-state examples/sum.elf
```

To rebuild the bundled sum ELF with the RISC-V GCC toolchain, run the following command.

```bash
riscv64-unknown-elf-gcc -march=rv32i -mabi=ilp32 -nostdlib \
  -o examples/sum.elf examples/sum.s
```

## Run the simulator tests

The test build requires GoogleTest and Python 3.

```bash
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build -j
ctest --test-dir build/tests --output-on-failure
```

## Use the LLVM Snippy plugin

The CMake build can also produce `build/snippy-plugin/libSnippyRV32.so`.

```bash
cmake --build build --target SnippyRV32 -j
```

The example YAML refers to the plugin by name. Add the build directory to the dynamic library search path and use `--object-type=exec` to generate a linked ELF.

```bash
LD_LIBRARY_PATH="$PWD/build/snippy-plugin${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  llvm-snippy examples/snippy/snippy_rv32_plugin.yaml \
  --object-type=exec -Wno-error=non-reproducible-execution
```

The plugin writes one trace line per retired instruction to stdout. Set `SNIPPY_RV32_TRACE=0` to suppress the plugin trace. Snippy's own execution log can be redirected with `--trace-log=<file>`.
