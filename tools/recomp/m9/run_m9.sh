#!/usr/bin/env bash
# M9: penanganan exception x64 (C++ FH4/FH3, SEH, setjmp/longjmp, API unwind, EH multi-thread) terhadap Windows ASLI.
#   1. m9_test.exe dikompilasi MSVC (cl.exe, /EHsc /O2 /GS; satu unit /d2FH4- untuk FH3) lalu dijalankan di Windows -> acuan,
#   2. PE yang sama dilift x64recomp.py dan dijalankan di host x86-64 dan (--device) Pad 6 ARM64,
#   3. urutan kejadian dibandingkan baris demi baris (diff), harus identik.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; P="$HERE/.."
OUT="${OUT:-$P/../../build/native_poc/m9}"; ADB="${ADB:-adb}"; PY="${PYTHON:-python3}"
NDK_BIN="${NDK_BIN:-${ANDROID_HOME:-$HOME/Android/Sdk}/ndk/27.2.12479018/toolchains/llvm/prebuilt/linux-x86_64/bin}"
WINTMP="${WINTMP:-/mnt/c/Users/Public/nscm_m9}"
VCVARS="${VCVARS:-C:\\Program Files (x86)\\Microsoft Visual Studio\\2022\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat}"
mkdir -p "$OUT" "$WINTMP"
# 1. build MSVC + jalankan di Windows asli
cp "$HERE"/m9.h "$HERE"/m9_types.h "$HERE"/m9_test.cpp "$HERE"/m9_fh3.cpp "$HERE"/m9_c.c "$WINTMP/"
WIN=$(wslpath -w "$WINTMP")
cat > "$WINTMP/build.bat" <<BAT
@echo off
call "$VCVARS" >nul || exit /b 1
cd /d $WIN
cl /nologo /c /O2 /EHs /GS /MD /W3 m9_test.cpp || exit /b 1
cl /nologo /c /O2 /EHsc /GS /MD /W3 /d2FH4- m9_fh3.cpp || exit /b 1
cl /nologo /c /O2 /GS /MD /W3 m9_c.c || exit /b 1
link /nologo /subsystem:console /out:m9_test.exe m9_test.obj m9_fh3.obj m9_c.obj kernel32.lib vcruntime.lib ucrt.lib || exit /b 1
m9_test.exe > windows.txt
BAT
(cd "$WINTMP" && cmd.exe /c build.bat) 2>&1 | tr -d '\r' | grep -v "^m9_" || true
[[ -s "$WINTMP/windows.txt" ]] || { echo "build/jalan di Windows gagal"; exit 1; }
cp "$WINTMP/m9_test.exe" "$OUT/"; tr -d '\r' < "$WINTMP/windows.txt" > "$OUT/windows.txt"
echo "Windows asli: $(wc -l < "$OUT/windows.txt") kejadian"
# 2. hasil rekompilasi
ROOTS=$("$PY" -c "import pefile,sys;p=pefile.PE(sys.argv[1]);print(' '.join(hex(p.OPTIONAL_HEADER.ImageBase+e.address) for e in p.DIRECTORY_ENTRY_EXPORT.symbols))" "$OUT/m9_test.exe")
"$PY" "$P/w32/gen_api.py" >/dev/null
CF=(-O2 -ffp-contract=off -fno-fast-math -w -I"$P" -I"$P/w32" -DRT_IDENTITY -DW32_MT -DRT_TSO)
SRC=("$P/m8/m8_rec.c" "$P/recomp_rt.c" "$P/w32/w32_rec.c" "$P/w32/w32.c" "$P/w32/w32_mt.c" "$P"/w32/api_*.c "$OUT/m9_recomp.c")
EXTRA=""
for it in $(seq 1 30); do
    "$PY" "$P/x64recomp.py" --any-pe "$OUT/m9_test.exe" "$OUT/m9_recomp.c" $ROOTS $EXTRA | tail -1 > "$OUT/lift.txt"
    cc "${CF[@]}" -o "$OUT/m9_host" "${SRC[@]}" -lm -lpthread
    set +e; "$OUT/m9_host" "$OUT/m9_test.exe" > "$OUT/host.txt" 2> "$OUT/host.err"; rc=$?; set -e
    t=$(grep -oE "tujuan 0x[0-9a-f]+ \(alamat kode di .text" "$OUT/host.err" | head -1 | awk '{print $2}' || true)
    if [[ $rc -ne 0 && -n "$t" ]]; then EXTRA="$EXTRA $t"; continue; fi
    break
done
echo "lift: $(cat "$OUT/lift.txt"); akar tambahan:${EXTRA:- tidak ada}"
[[ $rc -eq 0 ]] || { echo "host: exit $rc"; tail -5 "$OUT/host.err"; }
cmp_out() { if diff -q "$OUT/windows.txt" "$1" >/dev/null; then echo "IDENTIK ($(wc -l < "$1") kejadian)"; else echo "BERBEDA:"; diff "$OUT/windows.txt" "$1" | head -20; fi; }
echo -n "== host x86-64 vs Windows: "; cmp_out "$OUT/host.txt"
if [[ "${1:-}" == "--device" ]]; then
    "$NDK_BIN/aarch64-linux-android29-clang" "${CF[@]}" -march=armv8.2-a+rcpc -fPIE -pie -o "$OUT/m9_arm64" "${SRC[@]}" -lm
    "$ADB" push "$OUT/m9_arm64" /data/local/tmp/nscm_m9 >/dev/null
    "$ADB" push "$OUT/m9_test.exe" /data/local/tmp/nscm_m9_test.exe >/dev/null
    "$ADB" shell "chmod 755 /data/local/tmp/nscm_m9 && /data/local/tmp/nscm_m9 /data/local/tmp/nscm_m9_test.exe" | tr -d '\r' > "$OUT/device.txt"
    echo -n "== Pad 6 ARM64 vs Windows: "; cmp_out "$OUT/device.txt"
fi
