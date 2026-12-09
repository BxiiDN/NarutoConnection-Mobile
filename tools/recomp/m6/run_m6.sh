#!/usr/bin/env bash
# M6: multi-thread nyata untuk kode hasil rekompilasi. PE uji milik proyek (m6_test.cpp + m6_tls.c), dibangun
# dengan clang x86_64-pc-windows-msvc + lld-link, dilift, lalu dijalankan di host dan (opsional) Pad 6.
#   run_m6.sh [--device]      VARIANT=normal|noatomic|notso (kontrol negatif)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; P="$HERE/.."
OUT="${OUT:-$P/../../build/native_poc/m6}"; ADB="${ADB:-adb}"; PY="${PYTHON:-python3}"
NDK_BIN="${NDK_BIN:-${ANDROID_HOME:-$HOME/Android/Sdk}/ndk/27.2.12479018/toolchains/llvm/prebuilt/linux-x86_64/bin}"
VARIANT="${VARIANT:-normal}"
mkdir -p "$OUT"
T=--target=x86_64-pc-windows-msvc
clang++ $T -O2 -mgeneral-regs-only -fno-exceptions -fno-rtti -fno-builtin -fms-extensions -c "$HERE/m6_test.cpp" -o "$OUT/m6_test.o"
clang $T -O2 -fms-extensions -c "$HERE/m6_tls.c" -o "$OUT/m6_tls.o"
llvm-dlltool -m i386:x86-64 -d "$HERE/kernel32.def" -l "$OUT/kernel32.lib"
llvm-dlltool -m i386:x86-64 -d "$HERE/crt.def" -l "$OUT/crt.lib"
lld-link /nologo /entry:m6_entry /subsystem:console /nodefaultlib /base:0x140000000 /dynamicbase \
    /out:"$OUT/m6_test.exe" "$OUT/m6_test.o" "$OUT/m6_tls.o" "$OUT/kernel32.lib" "$OUT/crt.lib"
ROOTS=$("$PY" -c "import pefile,sys;p=pefile.PE(sys.argv[1]);print(' '.join(hex(p.OPTIONAL_HEADER.ImageBase+e.address) for e in p.DIRECTORY_ENTRY_EXPORT.symbols))" "$OUT/m6_test.exe")
"$PY" "$P/x64recomp.py" --any-pe "$OUT/m6_test.exe" "$OUT/m6_recomp.c" $ROOTS | tail -1
python3 "$P/w32/gen_api.py" >/dev/null
CF=(-O2 -ffp-contract=off -fno-fast-math -w -I"$P" -I"$P/w32" -DRT_IDENTITY -DW32_MT)
case "$VARIANT" in
  normal) CF+=(-DRT_TSO);;
  noatomic) CF+=(-DRT_TSO -DRT_ATOMIC_OFF);;
  notso) ;;
esac
SRC=("$HERE/m6_rec.c" "$P/recomp_rt.c" "$P/w32/w32_rec.c" "$P/w32/w32.c" "$P/w32/w32_mt.c" "$P"/w32/api_*.c "$OUT/m6_recomp.c")
cc "${CF[@]}" -o "$OUT/m6_host_$VARIANT" "${SRC[@]}" -lm -lpthread
"$NDK_BIN/aarch64-linux-android29-clang" "${CF[@]}" -march=armv8.2-a+rcpc -fPIE -pie -o "$OUT/m6_arm64_$VARIANT" "${SRC[@]}" -lm
echo "== host x86-64 ($VARIANT)"; "$OUT/m6_host_$VARIANT" "$OUT/m6_test.exe" || true
if [[ "${1:-}" == "--device" ]]; then
    "$ADB" push "$OUT/m6_arm64_$VARIANT" /data/local/tmp/nscm_m6 >/dev/null
    "$ADB" push "$OUT/m6_test.exe" /data/local/tmp/nscm_m6_test.exe >/dev/null
    echo "== Pad 6 ARM64 ($VARIANT)"
    "$ADB" shell "chmod 755 /data/local/tmp/nscm_m6 && /data/local/tmp/nscm_m6 /data/local/tmp/nscm_m6_test.exe; echo exit=\$?" | tr -d '\r'
fi
