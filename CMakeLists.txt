cmake_minimum_required(VERSION 3.20)
project(WasmSample CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find Clang and wasm-tools / wit-bindgen
find_program(CLANG_COMPILER NAMES clang-19 clang)
if(NOT CLANG_COMPILER)
    message(FATAL_ERROR "clang compiler (or clang-19) not found")
endif()

find_program(WIT_BINDGEN NAMES wit-bindgen PATHS "~/.cargo/bin" "$ENV{HOME}/.cargo/bin")
if(NOT WIT_BINDGEN)
    message(FATAL_ERROR "wit-bindgen not found")
endif()

find_program(WASM_TOOLS NAMES wasm-tools PATHS "~/.cargo/bin" "$ENV{HOME}/.cargo/bin")
if(NOT WASM_TOOLS)
    message(FATAL_ERROR "wasm-tools not found")
endif()

message(STATUS "Using clang: ${CLANG_COMPILER}")
message(STATUS "Using wit-bindgen: ${WIT_BINDGEN}")
message(STATUS "Using wasm-tools: ${WASM_TOOLS}")

# Define directories
set(GUEST_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/guest)
set(GUEST_GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/guest_generated)
set(GUEST_OUTPUT_WASM ${CMAKE_CURRENT_BINARY_DIR}/worker.wasm)

# 1. Wit-bindgen code generation
add_custom_command(
    OUTPUT 
        ${GUEST_GEN_DIR}/worker.h
        ${GUEST_GEN_DIR}/worker.c
        ${GUEST_GEN_DIR}/worker_component_type.o
    COMMAND ${CMAKE_COMMAND} -E make_directory ${GUEST_GEN_DIR}
    COMMAND ${WIT_BINDGEN} c --out-dir ${GUEST_GEN_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/wit/worker.wit
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/wit/worker.wit
    COMMENT "Generating Guest C11 bindings from WIT contract"
)

# 2. Compile Guest code
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/worker.o
    COMMAND ${CLANG_COMPILER} --target=wasm32-unknown-unknown -O3 -nostdlib -I${GUEST_SRC_DIR} -I${GUEST_GEN_DIR} -c -o ${CMAKE_CURRENT_BINARY_DIR}/worker.o ${GUEST_SRC_DIR}/worker.c
    DEPENDS ${GUEST_SRC_DIR}/worker.c ${GUEST_GEN_DIR}/worker.h ${GUEST_SRC_DIR}/stdlib.h
    COMMENT "Compiling Guest worker.c to WebAssembly object"
)

add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/wit_worker.o
    COMMAND ${CLANG_COMPILER} --target=wasm32-unknown-unknown -O3 -nostdlib -I${GUEST_SRC_DIR} -I${GUEST_GEN_DIR} -c -o ${CMAKE_CURRENT_BINARY_DIR}/wit_worker.o ${GUEST_GEN_DIR}/worker.c
    DEPENDS ${GUEST_GEN_DIR}/worker.c ${GUEST_GEN_DIR}/worker.h ${GUEST_SRC_DIR}/stdlib.h
    COMMENT "Compiling WIT-generated C code to WebAssembly object"
)

# 3. Link Guest Core WASM module
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/worker.core.wasm
    COMMAND ${CLANG_COMPILER} --target=wasm32-unknown-unknown -nostdlib -Wl,--no-entry -o ${CMAKE_CURRENT_BINARY_DIR}/worker.core.wasm ${CMAKE_CURRENT_BINARY_DIR}/worker.o ${CMAKE_CURRENT_BINARY_DIR}/wit_worker.o ${GUEST_GEN_DIR}/worker_component_type.o
    DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/worker.o ${CMAKE_CURRENT_BINARY_DIR}/wit_worker.o ${GUEST_GEN_DIR}/worker_component_type.o
    COMMENT "Linking Guest WebAssembly Core module"
)

# 4. Create Guest Component WASM
add_custom_command(
    OUTPUT ${GUEST_OUTPUT_WASM}
    COMMAND ${WASM_TOOLS} component new ${CMAKE_CURRENT_BINARY_DIR}/worker.core.wasm -o ${GUEST_OUTPUT_WASM}
    DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/worker.core.wasm
    COMMENT "Creating Guest WebAssembly Component"
)

# Define custom target for guest wasm compilation
add_custom_target(guest_wasm DEPENDS ${GUEST_OUTPUT_WASM})

# 5. Host Application
add_executable(host_app host/main.cpp)
add_dependencies(host_app guest_wasm)

# Link against Wasmtime C API
set(WASMTIME_DIR ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/wasmtime)
target_include_directories(host_app PRIVATE ${WASMTIME_DIR}/include)
target_link_directories(host_app PRIVATE ${WASMTIME_DIR}/lib)

# Link wasmtime library
target_link_libraries(host_app PRIVATE wasmtime pthread dl rt)

# Configure RPATH for local execution so it finds libwasmtime.so
set_target_properties(host_app PROPERTIES
    BUILD_RPATH "${WASMTIME_DIR}/lib"
    INSTALL_RPATH "${WASMTIME_DIR}/lib"
)

# Copy worker.wasm to the output directory of the host application
add_custom_command(
    TARGET host_app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy ${GUEST_OUTPUT_WASM} $<TARGET_FILE_DIR:host_app>/worker.wasm
    COMMENT "Copying worker.wasm to host application output directory"
)
