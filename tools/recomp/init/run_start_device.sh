#!/usr/bin/env bash
# Startup CRT NSUNSC.exe sampai WinMain di Pad 6 (ARM64), memakai C hasil rekompilasi dari run_start_split.sh.
#   run_start_device.sh N
# - Jalankan run_start_split.sh dulu (host): menghasilkan OUT/start_recomp.c(.partK.c) dan OUT/ref.txt.
# - Setiap part dikompilasi silang dengan NDK clang (aarch64-linux-android29), objek di-cache per isi (sha1),
#   paralel dibatasi JOBS (default: RAM_MB/1500) agar WSL 4-5 GB tidak kehabisan memori.
# - Biner didorong ke /data/local/tmp dan membaca NSUNSC.exe milik pengguna dari /storage/emulated/0/NSConnection.
# - Keluaran tetap di build/ (di-gitignore); kode hasil rekompilasi tidak di-commit dan tidak masuk APK.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; P="$HERE/.."
N="${1:-0}"
OUT="${OUT:-$P/../../build/recomp/start}"; ADB="${ADB:-adb}"
NDK_BIN="${NDK_BIN:-${ANDROID_HOME:-$HOME/Android/Sdk}/ndk/27.2.12479018/toolchains/llvm/prebuilt/linux-x86_64/bin}"
CC_ARM="$NDK_BIN/aarch64-linux-android29-clang"
DEV_EXE="${DEV_EXE:-/storage/emulated/0/NSConnection/NSUNSC.exe}"
RAM_MB=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo)
JOBS="${JOBS:-$(( RAM_MB / 1500 > 0 ? RAM_MB / 1500 : 1 ))}"
[[ -s "$OUT/start_recomp.c" && -s "$OUT/ref.txt" ]] || { echo "jalankan run_start_split.sh dulu" >&2; exit 2; }
mkdir -p "$OUT/objcache_arm64"
CF=(-O0 -ffp-contract=off -fno-fast-math -w -fPIE -I"$P" -I"$P/w32" -I"$HERE" -I"$OUT")
export CC_ARM OUT CF_STR="${CF[*]}" RT_H="$P/recomp_rt.h"
compile_arm() {
  local c="$1" h; h=$( (sha1sum < "$c"; sha1sum < "$OUT/start_recomp.c.h"; sha1sum < "$RT_H") | sha1sum | cut -c1-40)
  local o="$OUT/objcache_arm64/$h.o"
  if [[ ! -s "$o" ]]; then read -ra CF <<< "$CF_STR"; "$CC_ARM" "${CF[@]}" -c -o "$o.tmp" "$c" && mv -f "$o.tmp" "$o"; fi
  echo "$o"
}
export -f compile_arm
t0=$(date +%s)
objs=$(ls "$OUT"/start_recomp.c.part*.c | xargs -P "$JOBS" -I{} bash -c 'compile_arm "$@"' _ {})
for f in "$HERE/init_rec.c" "$P/w32/w32_rec.c" "$P/w32/w32.c" "$P/recomp_rt.c" "$OUT/start_recomp.c"; do
  "$CC_ARM" "${CF[@]}" -c -o "$OUT/objcache_arm64/$(basename "$f").o" "$f"
done
"$CC_ARM" -fPIE -pie -o "$OUT/start_arm64" "$OUT"/objcache_arm64/{init_rec.c,w32_rec.c,w32.c,recomp_rt.c,start_recomp.c}.o $objs -lm
echo "build ARM64: $(( $(date +%s) - t0 )) s, $(stat -c %s "$OUT/start_arm64") byte, $(echo "$objs" | wc -w) part"
"$ADB" push "$OUT/start_arm64" /data/local/tmp/nscm_start >/dev/null
"$ADB" shell "chmod 755 /data/local/tmp/nscm_start; cd /data/local/tmp; t=\$(date +%s); NSCM_XC_LIMIT=$N ./nscm_start $DEV_EXE start > nscm_start.txt 2> nscm_start.err; echo exit=\$? waktu=\$(( \$(date +%s) - t )) s; grep -v '^\[game' nscm_start.err | tail -6" | tr -d '\r'
"$ADB" pull /data/local/tmp/nscm_start.txt "$OUT/device.txt" >/dev/null
if diff -q "$OUT/ref.txt" "$OUT/device.txt" >/dev/null; then echo "Pad 6 ARM64: state IDENTIK dengan referensi x86 ($(grep -c . "$OUT/ref.txt") baris)";
else echo "Pad 6 ARM64: state BERBEDA"; diff "$OUT/ref.txt" "$OUT/device.txt" | head -20; fi
grep -E "^(STOP|PROGRESS|SUMMARY|DIGEST)" "$OUT/device.txt" || true
