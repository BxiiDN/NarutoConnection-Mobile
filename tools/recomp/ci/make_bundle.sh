#!/usr/bin/env bash
# CI bagian 1 (runner x86-64): bangun program uji Windows x86-64 milik proyek, jalankan byte ASLINYA sebagai acuan,
# rekompilasi statis ke C, jalankan hasilnya di x86-64, lalu kumpulkan bahan untuk run_bundle.sh di CPU ARM64.
# Tidak memakai file game. Butuh clang, lld, llvm-dlltool, python3 + capstone + pefile.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; P="$HERE/.."; M="$P/m1"; OUT="${1:?folder keluaran}"; PY="${PYTHON:-python3}"
mkdir -p "$OUT"
"$M/build_m1.sh" "$OUT"
ROOTS=$("$PY" -c "import pefile,sys;p=pefile.PE(sys.argv[1]);print(' '.join(hex(p.OPTIONAL_HEADER.ImageBase+e.address) for e in p.DIRECTORY_ENTRY_EXPORT.symbols))" "$OUT/m1_test.exe")
"$PY" "$P/x64recomp.py" --any-pe "$OUT/m1_test.exe" "$OUT/m1_recomp.c" $ROOTS
cc -O1 -ffp-contract=off -fno-fast-math -w -I"$P" -I"$M" -o "$OUT/m1_ref" "$M/m1_ref.c" "$P/recomp_rt.c"
"$OUT/m1_ref" "$OUT/m1_test.exe" > "$OUT/ref.txt"
"$HERE/run_bundle.sh" "$OUT"
