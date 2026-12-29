#!/bin/bash
# Builds Daydream completely: code, screens, both MPC generations, the strict check and the zips in dist/.
# Run it with the project inside the MPC Plugin SDK 1.2 (plugins/Daydream).
set -e; cd "$(dirname "$0")"; mkdir -p build
python3 ../../tools/build.py . --target native > build/native.log 2>&1 || { tail -40 build/native.log; exit 1; }   # writes build/params.json
node skin/art/render.js
python3 skin/build_skins.py
python3 ../../tools/build.py . > build/build.log 2>&1 || { tail -40 build/build.log; exit 1; }
python3 ../../tools/validate.py --strict "build/ECHOSCAPE - VST - Daydream" | grep -E "WARN|ERROR|errors"
python3 tools/make_zips.py
