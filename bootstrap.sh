#!/usr/bin/env bash
set -euo pipefail

# 1. Install cargo dependencies
echo "Installing wit-bindgen-cli..."
cargo install --locked wit-bindgen-cli --version 0.36.0

echo "Installing wasm-tools..."
cargo install --locked wasm-tools --version 1.220.0

# 2. Download and unpack Wasmtime C-API (v47.0.3)
echo "Downloading Wasmtime C-API (v47.0.3)..."
mkdir -p thirdparty
curl -L https://github.com/bytecodealliance/wasmtime/releases/download/v47.0.3/wasmtime-v47.0.3-x86_64-linux-c-api.tar.xz -o thirdparty/wasmtime-c-api.tar.xz

echo "Extracting Wasmtime C-API..."
tar -xf thirdparty/wasmtime-c-api.tar.xz -C thirdparty
rm -rf thirdparty/wasmtime
mv thirdparty/wasmtime-v47.0.3-x86_64-linux-c-api thirdparty/wasmtime
rm thirdparty/wasmtime-c-api.tar.xz

echo "Bootstrapping completed successfully!"
