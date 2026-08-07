# WebAssembly Component Model Demo

A modern CMake-based template demonstrating bidirectional communication between a **C++20 host application** and a **freestanding C11 WebAssembly component** using the WebAssembly Component Model.

This project wraps the Wasmtime C API defensively without exceptions, using explicit `Status`/`Result`-oriented error propagation. It compiles and operates under a zero-Python restriction, utilizing native CMake build rules and shell scripts.

## Project Structure

```
/
├── CMakeLists.txt      # Target-based CMake build configuration
├── bootstrap.sh        # Automates cargo tools installation and Wasmtime C-API downloading
├── README.md           # This project description
├── wit/
│   └── worker.wit      # WIT interface contract defining imports & exports
├── host/
│   └── main.cpp        # C++20 host runtime implementing WasmProcessor
└── guest/
    ├── worker.c        # C11 guest implementation
    └── stdlib.h        # Freestanding mock header for guest compilation
```

---

## Technical Specifications

- **Host Environment:** C++20 (utilizing `std::format`, `std::filesystem`, and stateless lambdas). Exception-free design with Google C++ style guides and RAII.
- **Guest Component:** C11 (freestanding target `wasm32-unknown-unknown` without a C++ runtime, compiled with `-nostdlib`).
- **Communication Contract (WIT):**
  - Package: `demo:worker@1.0.0`
  - **Import:** `report-progress(step: u32)` (provided by the host, called by the guest).
  - **Export:** `do-work(total-steps: u32)` (provided by the guest, called by the host).

---

## Prerequisites

Ensure the following tools are installed on your host system:
- CMake (version 3.20+)
- GCC / G++ (supporting C++20)
- Clang / LLVM (supporting `wasm32-unknown-unknown` compilation, e.g., `clang-19`)
- Rust and Cargo (used to install WebAssembly tools)
- `curl` and `tar` (for downloading the Wasmtime runtime)

---

## Getting Started

### 1. Bootstrap the Project
Run the bootstrap script to automatically install the cargo utilities (`wit-bindgen-cli` and `wasm-tools`) and download the Wasmtime C-API library:

```bash
./bootstrap.sh
```

This will download Wasmtime v47.0.3 and place it inside the `thirdparty/wasmtime` directory.

### 2. Build the Project
Configure and compile the project using CMake:

```bash
# Create and configure the build directory
cmake -S . -B build

# Build the host executable and the guest WASM component
cmake --build build
```

This automates the following steps:
1. Translates `wit/worker.wit` into C11 bindings using `wit-bindgen c`.
2. Compiles `guest/worker.c` to WebAssembly objects using clang.
3. Links the objects into a core WASM module with `wasm-ld` (`-nostdlib --no-entry`).
4. Adapts the core WASM module into a WebAssembly Component (`worker.wasm`) using `wasm-tools component new`.
5. Compiles `host/main.cpp` using C++20 and links it against `libwasmtime`.
6. Copies `worker.wasm` next to the `host_app` binary.

### 3. Run the Demo
Run the host application from the `build` directory:

```bash
cd build
./host_app
```

**Expected Output:**
```
Initializing WasmProcessor and loading component 'worker.wasm'...
Starting work (5 steps)...
[Host] progress reported: step 1
[Host] progress reported: step 2
[Host] progress reported: step 3
[Host] progress reported: step 4
[Host] progress reported: step 5
Work completed successfully!
```
