#!/usr/bin/env bash
# M8: kesesuaian Win32/UCRT terhadap Windows ASLI. PE uji milik proyek (m8_test.cpp) dijalankan:
#   1. di Windows (dari WSL, dengan KERNEL32/UCRT sungguhan) -> acuan,
#   2. sebagai kode hasil rekompilasi di host x86-64 dan (opsional, --device) di Pad 6 ARM64,
# lalu compare.py membandingkan: nilai eksak harus sama, matematika transenden dilaporkan dalam ULP.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; P="$HERE/.."
OUT="${OUT:-$P/../../build/native_poc/m8}"; ADB="${ADB:-adb}"; PY="${PYTHON:-python3}"
NDK_BIN="${NDK_BIN:-${ANDROID_HOME:-$HOME/Android/Sdk}/ndk/27.2.12479018/toolchains/llvm/prebuilt/linux-x86_64/bin}"
WINTMP="${WINTMP:-/mnt/c/Users/Public/nscm_m8}"
mkdir -p "$OUT"
T=--target=x86_64-pc-windows-msvc
clang++ $T -O1 -fno-builtin -fno-exceptions -fno-rtti -fms-extensions -mno-stack-arg-probe -c "$HERE/m8_test.cpp" -o "$OUT/m8_test.o"
LIBS=()
for d in "$HERE"/*.def; do n=$(basename "$d" .def); llvm-dlltool -m i386:x86-64 -d "$d" -l "$OUT/$n.lib"; LIBS+=("$OUT/$n.lib"); done
lld-link /nologo /entry:m8_entry /subsystem:console /nodefaultlib /base:0x140000000 /dynamicbase \
    /out:"$OUT/m8_test.exe" "$OUT/m8_test.o" "${LIBS[@]}"
# 1. Windows asli
if [[ -d /mnt/c ]] && command -v cmd.exe >/dev/null 2>&1 || [[ -x /mnt/c/Windows/System32/cmd.exe ]]; then
    mkdir -p "$WINTMP"; cp "$OUT/m8_test.exe" "$WINTMP/"
    (cd "$WINTMP" && ./m8_test.exe) | tr -d '\r' > "$OUT/windows.txt"
    echo "Windows asli: $(wc -l < "$OUT/windows.txt") baris"
fi
# 2. hasil rekompilasi
ROOTS=$("$PY" -c "import pefile,sys;p=pefile.PE(sys.argv[1]);print(' '.join(hex(p.OPTIONAL_HEADER.ImageBase+e.address) for e in p.DIRECTORY_ENTRY_EXPORT.symbols))" "$OUT/m8_test.exe")
"$PY" "$P/w32/gen_api.py" >/dev/null
CF=(-O2 -ffp-contract=off -fno-fast-math -w -I"$P" -I"$P/w32" -DRT_IDENTITY -DW32_MT -DRT_TSO)
SRC=("$HERE/m8_rec.c" "$P/recomp_rt.c" "$P/w32/w32_rec.c" "$P/w32/w32.c" "$P/w32/w32_mt.c" "$P"/w32/api_*.c "$OUT/m8_recomp.c")
# Penemuan akar saat build (seperti run_start.sh): tujuan dispatch tidak langsung yang belum dilift ditambahkan
# sebagai akar lalu dilift ulang. Tanpa interpreter/JIT.
EXTRA=""
for it in $(seq 1 30); do
    "$PY" "$P/x64recomp.py" --any-pe "$OUT/m8_test.exe" "$OUT/m8_recomp.c" $ROOTS $EXTRA | tail -1 > "$OUT/lift.txt"
    cc "${CF[@]}" -o "$OUT/m8_host" "${SRC[@]}" -lm -lpthread
    set +e; "$OUT/m8_host" "$OUT/m8_test.exe" > "$OUT/host.txt" 2> "$OUT/host.err"; rc=$?; set -e
    t=$(grep -oE "tujuan 0x[0-9a-f]+ \(alamat kode di .text" "$OUT/host.err" | head -1 | awk '{print $2}' || true)
    if [[ $rc -ne 0 && -n "$t" ]]; then EXTRA="$EXTRA $t"; continue; fi
    break
done
echo "lift: $(cat "$OUT/lift.txt"); akar tambahan:${EXTRA:- tidak ada}"
[[ $rc -eq 0 ]] || { echo "host: exit $rc"; tail -5 "$OUT/host.err"; }
echo "== host x86-64 vs Windows"; "$PY" "$HERE/compare.py" "$OUT/windows.txt" "$OUT/host.txt" || true
if [[ "${1:-}" == "--device" ]]; then
    "$NDK_BIN/aarch64-linux-android29-clang" "${CF[@]}" -march=armv8.2-a+rcpc -fPIE -pie -o "$OUT/m8_arm64" "${SRC[@]}" -lm
    "$ADB" push "$OUT/m8_arm64" /data/local/tmp/nscm_m8 >/dev/null
    "$ADB" push "$OUT/m8_test.exe" /data/local/tmp/nscm_m8_test.exe >/dev/null
    "$ADB" shell "chmod 755 /data/local/tmp/nscm_m8 && /data/local/tmp/nscm_m8 /data/local/tmp/nscm_m8_test.exe" | tr -d '\r' > "$OUT/device.txt"
    echo "== Pad 6 ARM64 vs Windows"; "$PY" "$HERE/compare.py" "$OUT/windows.txt" "$OUT/device.txt" || true
fi
