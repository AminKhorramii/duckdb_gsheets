#!/bin/bash
set -e

echo "🔧 Building duckdb_gsheets for WASM/Emscripten"
echo ""

# Activate Emscripten SDK
echo "📦 Activating Emscripten SDK..."
source /Users/developer/Documents/code/emsdk/emsdk_env.sh

# Create WASM build directory
echo "📁 Creating WASM build directory..."
mkdir -p build/wasm
cd build/wasm

# Configure with Emscripten
echo "⚙️  Configuring with emcmake..."
emcmake cmake ../.. \
  -DDUCKDB_EXTENSION_NAMES="gsheets" \
  -DDUCKDB_WASM=1 \
  -DCMAKE_BUILD_TYPE=Release \
  -GNinja

# Build
echo "🔨 Building with Ninja..."
ninja

# Verify output
echo ""
echo "✅ Build complete!"
echo ""
echo "📦 Output:"
ls -lh extension/gsheets/*.wasm 2>/dev/null || echo "⚠️  WASM file not found!"
echo ""
echo "📍 Extension location:"
echo "   $(pwd)/extension/gsheets/gsheets.duckdb_extension.wasm"
