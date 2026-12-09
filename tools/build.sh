#!/usr/bin/env bash
# Reproducible local build (Linux/macOS/WSL). Starts with ONE native job for 8 GB RAM machines.
# Usage: tools/build.sh [jobs]
set -euo pipefail
JOBS="${1:-1}"
cd "$(dirname "$0")/.."
git submodule update --init --recursive
python3 tests/host/make_fixtures.py build/fx
cmake -S tests/host -B build/host -DCMAKE_BUILD_TYPE=Debug && cmake --build build/host -j 1 && build/host/test_nscore build/fx
( while true; do echo "$(date +%T) RAM_used_MB=$(free -m | awk 'NR==2{print $3}') disk_free_MB=$(df -m . | awk 'NR==2{print $4}')"; sleep 10; done ) > build/resources.log &
MON=$!
trap 'kill $MON 2>/dev/null || true' EXIT
gradle --no-daemon assembleRelease -Pnsc.ndkJobs="$JOBS"
echo "APK: app/build/outputs/apk/release/app-release.apk"
sort -t= -k2 -n build/resources.log | tail -1
