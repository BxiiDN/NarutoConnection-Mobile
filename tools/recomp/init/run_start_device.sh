#!/usr/bin/env bash
# Startup CRT NSUNSC.exe sampai WinMain di Pad 6 (ARM64), memakai C hasil rekompilasi dari run_start_split.sh.
#   run_start_device.sh N
#   MEM=identity  : memori guest dipetakan di alamat asli (RT_IDENTITY), akses langsung tanpa tabel halaman.
#   TARGET=host   : bangun dan jalankan di host x86-64 (untuk membandingkan mode memori tanpa perangkat).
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
CC_ARM="$NDK_BIN/aarch64-linux-android29-clang"; TARGET="${TARGET:-device}"; MEM="${MEM:-paged}"
[[ "$TARGET" == host ]] && CC_ARM="${CC:-cc}"
DEV_EXE="${DEV_EXE:-/storage/emulated/0/NSConnection/NSUNSC.exe}"
RAM_MB=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo)
JOBS="${JOBS:-$(( RAM_MB / 1500 > 0 ? RAM_MB / 1500 : 1 ))}"
[[ -s "$OUT/start_recomp.c" && -s "$OUT/ref.txt" ]] || { echo "jalankan run_start_split.sh dulu" >&2; exit 2; }
OPT="${OPT:--O0}"
CF=($OPT -ffp-contract=off -fno-fast-math -w -fPIE -I"$P" -I"$P/w32" -I"$HERE" -I"$OUT")
[[ "$MEM" == identity ]] && CF+=(-DRT_IDENTITY)
# MT=1: lapisan thread nyata (w32_mt.c), atomik nyata dan model memori TSO
EXTRA_SRC=()
if [[ "${MT:-0}" == 1 ]]; then CF+=(-DRT_TSO -DW32_MT); python3 "$P/w32/gen_api.py" >/dev/null; EXTRA_SRC=("$P/w32/w32_mt.c" "$P"/w32/api_*.c); MEM="${MEM}_mt"; [[ "$TARGET" == device ]] && CF+=(-march=armv8.2-a+rcpc); fi
OBJ="$OUT/objcache_${TARGET}_${MEM}"; mkdir -p "$OBJ"
export CC_ARM OUT OBJ CF_STR="${CF[*]}" RT_H="$P/recomp_rt.h"
compile_arm() {
  local c="$1" h; h=$( (sha1sum < "$c"; sha1sum < "$OUT/start_recomp.c.h"; sha1sum < "$RT_H"; echo "$CC_ARM $CF_STR") | sha1sum | cut -c1-40)
  local o="$OBJ/$h.o"
  if [[ ! -s "$o" ]]; then read -ra CF <<< "$CF_STR"; "$CC_ARM" "${CF[@]}" -c -o "$o.tmp" "$c" && mv -f "$o.tmp" "$o"; fi
  echo "$o"
}
export -f compile_arm
t0=$(date +%s)
objs=$(ls "$OUT"/start_recomp.c.part*.c | xargs -P "$JOBS" -I{} bash -c 'compile_arm "$@"' _ {})
for f in "$HERE/init_rec.c" "$P/w32/w32_rec.c" "$P/w32/w32.c" "$P/recomp_rt.c" "$OUT/start_recomp.c" "${EXTRA_SRC[@]}"; do
  "$CC_ARM" "${CF[@]}" -c -o "$OBJ/$(basename "$f").o" "$f"
done
BIN="$OUT/start_${TARGET}_${MEM}"
"$CC_ARM" -fPIE -pie -o "$BIN" "$OBJ"/{init_rec.c,w32_rec.c,w32.c,recomp_rt.c,start_recomp.c}.o $(for f in "${EXTRA_SRC[@]}"; do echo "$OBJ/$(basename "$f").o"; done) $objs -lm $( [[ "$TARGET" == host ]] && echo -lpthread)
echo "build $TARGET/$MEM: $(( $(date +%s) - t0 )) s, $(stat -c %s "$BIN") byte, $(echo "$objs" | wc -w) part"
if [[ "$TARGET" == host ]]; then
  t=$(date +%s%N); NSCM_XC_LIMIT=$N "$BIN" "${HOST_EXE:?HOST_EXE=path NSUNSC.exe}" start > "$OUT/dev_${TARGET}_${MEM}.txt" 2> "$OUT/run.err" && rc=0 || rc=$?
  echo "exit=$rc waktu=$(( ($(date +%s%N) - t) / 1000000 )) ms"; grep -v '^\[game' "$OUT/run.err" | tail -6
  cp "$OUT/dev_${TARGET}_${MEM}.txt" "$OUT/device.txt"
else
  "$ADB" push "$BIN" /data/local/tmp/nscm_start >/dev/null
  "$ADB" shell "chmod 755 /data/local/tmp/nscm_start; cd /data/local/tmp; t=\$(cut -d\" \" -f1 /proc/uptime); NSCM_XC_LIMIT=$N ./nscm_start $DEV_EXE start > nscm_start.txt 2> nscm_start.err; echo exit=\$? mulai=\$t selesai=\$(cut -d\" \" -f1 /proc/uptime); grep -v '^\[game' nscm_start.err | tail -6" | tr -d '\r'
  "$ADB" pull /data/local/tmp/nscm_start.txt "$OUT/device.txt" >/dev/null
fi
if diff -q "$OUT/ref.txt" "$OUT/device.txt" >/dev/null; then echo "$TARGET/$MEM: state IDENTIK dengan referensi x86 ($(grep -c . "$OUT/ref.txt") baris)";
else echo "$TARGET/$MEM: state BERBEDA"; diff "$OUT/ref.txt" "$OUT/device.txt" | head -20; fi
grep -E "^(STOP|PROGRESS|SUMMARY|DIGEST)" "$OUT/device.txt" || true
