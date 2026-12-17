#!/usr/bin/env bash
# Survei dependensi setelah WinMain: jalankan NSUNSC.exe x86-64 asli (referensi, Linux x86-64) melewati WinMain
# sampai impor pertama yang belum ada atau titik henti jujur lainnya (mis. Steamworks). Tidak menjalankan
# hasil rekompilasi dan tidak memalsukan apa pun; hanya menunjukkan apa yang dibutuhkan berikutnya.
#   survey_winmain.sh NSUNSC.exe
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; P="$HERE/.."
EXE="${1:?path NSUNSC.exe}"
OUT="${OUT:-$P/../../build/recomp/start}"; mkdir -p "$OUT"
[[ -s "$OUT/cpu_sites.txt" ]] || llvm-objdump -d --no-show-raw-insn "$EXE" | grep -E $'\t(cpuid|xgetbv|rdtsc|rdtscp)\\s*$' | awk -F: '{print "0x"$1}' > "$OUT/cpu_sites.txt"
python3 "$P/w32/gen_api.py" >/dev/null || exit 2
CF=(-O1 -ffp-contract=off -fno-fast-math -w -I"$P" -I"$P/w32" -I"$HERE" -DW32_REF)
cc "${CF[@]}" -masm=intel -o "$OUT/survey_ref" "$HERE/init_ref.c" "$P/w32/w32_ref.c" "$P/w32/w32.c" "$P/recomp_rt.c" \
    "$P"/w32/api_*.c -lm || exit 2
NSCM_PAST_WINMAIN=1 "$OUT/survey_ref" "$EXE" start "$OUT/cpu_sites.txt" > "$OUT/survey.txt" 2> "$OUT/survey.err"
echo "exit $?"; grep -v "^\[game" "$OUT/survey.err" | grep -v "^slot IAT" | tail -${TAILN:-4}
