#!/bin/sh
# FM1EXXLSAMPLE build: the MPC Sample program (aarch64, glibc 2.36 floor; the Sample 1.3.0.12 has 2.39) and the card.
#   ./build.sh                          -> build/smplfm1
#   ./build.sh card ENGINES_DIR [COVERS_DIR]  -> build/card/ (autorun + SMPLFM1 with the engines)
# Needs: pip install ziglang. The engines (.fm1x, aarch64) come from FM1EXXL's engines pack or its tools/make_engines.py.
set -e
cd "$(dirname "$0")"
mkdir -p build
python3 -m ziglang c++ -target aarch64-linux-gnu.2.36 -O2 -s -std=gnu++17 -fno-exceptions -fno-rtti -Wall \
    -Wno-unused-function -Isrc src/main.cc -o build/smplfm1 -ldl
echo "build/smplfm1"
if [ "$1" = card ]; then
    rm -rf build/card
    python3 tools/pack_card.py build/card "$2"/*.fm1x
    if [ -n "$3" ]; then mkdir -p build/card/SMPLFM1/covers && cp "$3"/*.txt build/card/SMPLFM1/covers/; fi
fi
