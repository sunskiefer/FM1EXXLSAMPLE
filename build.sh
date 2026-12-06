#!/bin/sh
# FM1EXXLSAMPLE build: the MPC Sample program (aarch64, glibc 2.36 floor; the Sample 1.3.0.12 has 2.39) and the card.
#   ./build.sh                          -> build/fm1exxlsample
#   ./build.sh card ENGINES_DIR [COVERS_DIR]  -> build/card/ (autorun + FM1EXXLSAMPLE with the engines)
# Needs: pip install ziglang (and Pillow for the covers). The engines (.fm1x, aarch64) come from FM1EXXL's engines pack or its tools/make_engines.py.
set -e
cd "$(dirname "$0")"
mkdir -p build
python3 -m ziglang c++ -target aarch64-linux-gnu.2.36 -O2 -s -std=gnu++17 -fno-exceptions -fno-rtti -Wall \
    -Wno-unused-function -Isrc src/main.cc -o build/fm1exxlsample -ldl
echo "build/fm1exxlsample"
if [ "$1" = card ]; then
    rm -rf build/card
    if [ -n "$3" ]; then python3 tools/pack_card.py build/card --covers "$3" "$2"/*.fm1x
    else python3 tools/pack_card.py build/card "$2"/*.fm1x; fi
fi
