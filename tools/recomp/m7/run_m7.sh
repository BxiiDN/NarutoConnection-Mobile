#!/usr/bin/env bash
# M7: sistem file Win32 untuk kode hasil rekompilasi. PE uji milik proyek (m7_test.cpp + m7_tls.c), dibangun
# dengan clang x86_64-pc-windows-msvc + lld-link, dilift, lalu dijalankan di host dan (opsional) Pad 6.
#   run_m7.sh [--device]      VARIANT=normal|noatomic|notso (kontrol negatif)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; P="$HERE/.."
OUT="${OUT:-$P/../../build/native_poc/m7}"; ADB="${ADB:-adb}"; PY="${PYTHON:-python3}"
NDK_BIN="${NDK_BIN:-${ANDROID_HOME:-$HOME/Android/Sdk}/ndk/27.2.12479018/toolchains/llvm/prebuilt/linux-x86_64/bin}"
VARIANT="${VARIANT:-normal}"
mkdir -p "$OUT"
T=--target=x86_64-pc-windows-msvc
clang++ $T -O2 -mgeneral-regs-only -fno-exceptions -fno-rtti -fno-builtin -fms-extensions -c "$HERE/m7_test.cpp" -o "$OUT/m7_test.o"
llvm-dlltool -m i386:x86-64 -d "$HERE/kernel32.def" -l "$OUT/kernel32.lib"
lld-link /nologo /entry:m7_entry /subsystem:console /nodefaultlib /base:0x140000000 /dynamicbase \
    /out:"$OUT/m7_test.exe" "$OUT/m7_test.o" "$OUT/kernel32.lib"
ROOTS=$("$PY" -c "import pefile,sys;p=pefile.PE(sys.argv[1]);print(' '.join(hex(p.OPTIONAL_HEADER.ImageBase+e.address) for e in p.DIRECTORY_ENTRY_EXPORT.symbols))" "$OUT/m7_test.exe")
"$PY" "$P/x64recomp.py" --any-pe "$OUT/m7_test.exe" "$OUT/m7_recomp.c" $ROOTS | tail -1
python3 "$P/w32/gen_api.py" >/dev/null
CF=(-O2 -ffp-contract=off -fno-fast-math -w -I"$P" -I"$P/w32" -DRT_IDENTITY -DW32_MT)
case "$VARIANT" in
  normal) CF+=(-DRT_TSO);;
  noatomic) CF+=(-DRT_TSO -DRT_ATOMIC_OFF);;
  notso) ;;
esac
SRC=("$HERE/m7_rec.c" "$P/recomp_rt.c" "$P/w32/w32_rec.c" "$P/w32/w32.c" "$P/w32/w32_mt.c" "$P"/w32/api_*.c "$OUT/m7_recomp.c")
cc "${CF[@]}" -o "$OUT/m7_host_$VARIANT" "${SRC[@]}" -lm -lpthread
"$NDK_BIN/aarch64-linux-android29-clang" "${CF[@]}" -march=armv8.2-a+rcpc -fPIE -pie -o "$OUT/m7_arm74_$VARIANT" "${SRC[@]}" -lm
echo "== host x86-64 ($VARIANT)"; "$OUT/m7_host_$VARIANT" "$OUT/m7_test.exe" "$OUT/root" "$OUT/save" || true
if [[ "${1:-}" == "--device" ]]; then
    "$ADB" push "$OUT/m7_arm74_$VARIANT" /data/local/tmp/nscm_m7 >/dev/null
    "$ADB" push "$OUT/m7_test.exe" /data/local/tmp/nscm_m7_test.exe >/dev/null
    echo "== Pad 6 ARM64 ($VARIANT)"
    "$ADB" shell "chmod 755 /data/local/tmp/nscm_m7 && /data/local/tmp/nscm_m7 /data/local/tmp/nscm_m7_test.exe /data/local/tmp/nscm_m7_root /data/local/tmp/nscm_m7_save; echo exit=\$?" | tr -d '\r'
fi
