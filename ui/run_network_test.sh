#!/bin/bash
# Launcher script for network test UI
# Usage: ./run_network_test.sh

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
VENV_DIR="$SCRIPT_DIR/env"
BUILD_DIR="$PROJECT_ROOT/build"

# Check if virtual environment exists
if [ ! -d "$VENV_DIR" ]; then
    echo "Creating virtual environment..."
    python3 -m venv "$VENV_DIR"
    "$VENV_DIR/bin/pip" install PyQt6
fi

# Check if dcc_core is built
if [ ! -f "$BUILD_DIR/dcc_core"*.so ]; then
    echo "Building dcc_core..."
    cd "$PROJECT_ROOT"
    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build -- -j$(nproc)
fi

# Run the network test UI
echo "Starting Network Monitor Test UI..."
cd "$SCRIPT_DIR"
export PYTHONPATH="$BUILD_DIR:$PYTHONPATH"
exec "$VENV_DIR/bin/python" network_test.py