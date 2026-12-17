#!/usr/bin/env bash
# gradle for CI: repeats the run only when a Maven server refused a download (HTTP 429/5xx). Real failures stop at once.
# Usage: tools/ci_gradle.sh <log file> <gradle arguments...>
set -uo pipefail
LOG="$1"; shift
for try in 1 2 3 4 5; do
    gradle --no-daemon --stacktrace "$@" 2>&1 | tee "$LOG" && exit 0
    grep -qE "Too Many Requests|status code 429|response code: (429|50[0-9])|status code 50[0-9]|Failed to fetch maven artifact" "$LOG" || exit 1
    [ "$try" = 5 ] && exit 1
    echo "Server Maven menolak unduhan; coba lagi dalam $((try * 40)) detik ($try/4)"; sleep $((try * 40))
done
