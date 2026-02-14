#!/bin/bash

echo "🌐 Setting up local WASM extension hosting"
echo ""

# Create directory structure matching DuckDB extension repository format
# DuckDB expects: /{version}/{platform}/extension_name.duckdb_extension.wasm
WASM_DIR="/tmp/wasm-ext"
VERSION="v1.3.2"
PLATFORM="wasm_eh"

echo "📁 Creating directory structure..."
mkdir -p "${WASM_DIR}/${VERSION}/${PLATFORM}"

# Copy WASM extension
WASM_FILE="build/wasm/extension/gsheets/gsheets.duckdb_extension.wasm"

if [ ! -f "$WASM_FILE" ]; then
    echo "❌ WASM extension not found at: $WASM_FILE"
    echo "   Run ./build_wasm.sh first!"
    exit 1
fi

echo "📦 Copying extension..."
cp "$WASM_FILE" "${WASM_DIR}/${VERSION}/${PLATFORM}/"

echo "✅ Extension copied to: ${WASM_DIR}/${VERSION}/${PLATFORM}/gsheets.duckdb_extension.wasm"
echo ""
echo "🚀 Starting HTTP server on http://localhost:9090"
echo "   Directory structure:"
echo "   ${WASM_DIR}/"
echo "   └── ${VERSION}/"
echo "       └── ${PLATFORM}/"
echo "           └── gsheets.duckdb_extension.wasm"
echo ""
echo "📝 Test in shell.duckdb.org with:"
echo ""
echo "   INSTALL gsheets FROM 'http://localhost:9090';"
echo "   LOAD gsheets;"
echo "   CREATE SECRET (TYPE gsheet, PROVIDER access_token, TOKEN 'ya29...');"
echo "   SELECT * FROM read_gsheet('https://docs.google.com/spreadsheets/d/YOUR_SHEET_ID');"
echo ""
echo "Press Ctrl+C to stop the server"
echo ""

# Start Python HTTP server with CORS headers
python3 - <<'EOF'
from http.server import HTTPServer, SimpleHTTPRequestHandler
import os

os.chdir('/tmp/wasm-ext')

class CORSHandler(SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header('Access-Control-Allow-Origin', '*')
        self.send_header('Access-Control-Allow-Methods', 'GET, POST, OPTIONS')
        self.send_header('Access-Control-Allow-Headers', 'Content-Type')
        self.send_header('Cross-Origin-Opener-Policy', 'same-origin')
        self.send_header('Cross-Origin-Embedder-Policy', 'require-corp')
        self.send_header('Cache-Control', 'no-cache')
        super().end_headers()

    def do_OPTIONS(self):
        self.send_response(200)
        self.end_headers()

print('Starting server at http://localhost:9090')
HTTPServer(('localhost', 9090), CORSHandler).serve_forever()
EOF
