#!/usr/bin/env bash
# CI bagian 2 (dijalankan di x86-64 DAN di runner ARM64 asli): kompilasi C hasil rekompilasi untuk CPU ini,
# jalankan, dan bandingkan baris demi baris dengan acuan x86-64 asli (ref.txt).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; P="$HERE/.."; M="$P/m1"; B="${1:?folder bundel dari make_bundle.sh}"
ARCH="$(uname -m)"
cc -O1 -ffp-contract=off -fno-fast-math -w -I"$P" -I"$M" -o "$B/m1_rec_$ARCH" "$M/m1_rec.c" "$P/recomp_rt.c" "$B/m1_recomp.c" -lm
"$B/m1_rec_$ARCH" "$B/m1_test.exe" > "$B/out_$ARCH.txt"
diff "$B/ref.txt" "$B/out_$ARCH.txt"
echo "$ARCH: identik dengan x86-64 asli"
# Kontrol negatif: lompatan ke tengah fungsi harus berhenti dengan TRAP, bukan jalan terus.
if "$B/m1_rec_$ARCH" "$B/m1_test.exe" --bad 2> "$B/bad_$ARCH.txt"; then echo "GAGAL: target tidak sah tidak dihentikan"; exit 1; fi
grep -q "BUKAN awal fungsi" "$B/bad_$ARCH.txt"
echo "$ARCH: kontrol negatif benar (TRAP)"
tail -1 "$B/ref.txt"
