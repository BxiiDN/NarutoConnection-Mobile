#!/usr/bin/env bash
# Startup CRT NSUNSC.exe sampai WinMain, versi build terpecah untuk laptop RAM 8 GB (WSL ~5 GB).
#   run_start_split.sh NSUNSC.exe N
# - Lifter menulis OUT/start_recomp.c.partK.c (SPLIT fungsi per berkas).
# - Kompilasi paralel dibatasi JOBS (default: RAM_MB/1200), objek di-cache per isi berkas (sha1),
#   jadi iterasi penemuan akar hanya mengompilasi ulang bagian yang berubah.
# - Semua keluaran di build/ (di-gitignore): kode C hasil rekompilasi adalah turunan kode game.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; P="$HERE/.."
EXE="${1:?path NSUNSC.exe}"; N="${2:-0}"
OUT="${OUT:-$P/../../build/recomp/start}"; PY="${PYTHON:-python3}"
SPLIT="${SPLIT:-600}"
RAM_MB=$(awk '/MemAvailable/{print int($2/1024)}' /proc/meminfo)
JOBS="${JOBS:-$(( RAM_MB / 1200 > 0 ? RAM_MB / 1200 : 1 ))}"
mkdir -p "$OUT/objcache"
[[ -s "$OUT/cpu_sites.txt" ]] || llvm-objdump -d --no-show-raw-insn "$EXE" | grep -E $'\t(cpuid|xgetbv|rdtsc|rdtscp)\\s*$' | awk -F: '{print "0x"$1}' > "$OUT/cpu_sites.txt"
"$PY" "$HERE/crt_roots.py" "$EXE" "$N" > "$OUT/roots.txt"
touch "$OUT/found_roots.txt"
CF=(-O1 -ffp-contract=off -fno-fast-math -w -I"$P" -I"$P/w32" -I"$HERE" -I"$OUT")
"$PY" "$P/w32/gen_api.py" >/dev/null
cc "${CF[@]}" -DW32_REF -masm=intel -o "$OUT/start_ref" "$HERE/init_ref.c" "$P/w32/w32_ref.c" "$P/w32/w32.c" "$P/recomp_rt.c" "$P"/w32/api_*.c -lm -lpthread
cc "${CF[@]}" -c -o "$OUT/rt.o" "$P/recomp_rt.c"; cc "${CF[@]}" -c -o "$OUT/w32.o" "$P/w32/w32.c"
cc "${CF[@]}" -c -o "$OUT/w32_rec.o" "$P/w32/w32_rec.c"; cc "${CF[@]}" -c -o "$OUT/init_rec.o" "$HERE/init_rec.c"
export NSCM_XC_LIMIT="$N"
set +e
if [[ ! -s "$OUT/ref.txt" || "${REF_AGAIN:-0}" == 1 ]]; then
  /usr/bin/time -f "ref maxrss %M KB" "$OUT/start_ref" "$EXE" start "$OUT/cpu_sites.txt" > "$OUT/ref.txt" 2> "$OUT/ref.err"
  echo "referensi x86 asli: exit $?"; grep -v "^\[game" "$OUT/ref.err" | tail -3
fi
compile_part() {  # $1 = part .c ; cache by content hash (plus header hash)
  local c="$1" h; h=$( (sha1sum < "$c"; sha1sum < "$OUT/start_recomp.c.h"; sha1sum < "$RT_H") | sha1sum | cut -c1-40)
  local o="$OUT/objcache/$h.o"
  [[ -s "$o" ]] || cc "${CF[@]}" -O0 -c -o "$o.tmp" "$c" && mv -f "$o.tmp" "$o" 2>/dev/null
  echo "$o"
}
export RT_H="$P/recomp_rt.h"
export -f compile_part; export OUT; export CF_STR="${CF[*]}"
rc=1
for it in $(seq 1 "${MAX_ITER:-400}"); do
    cat "$OUT/roots.txt" "$OUT/found_roots.txt" > "$OUT/all_roots.txt"
    /usr/bin/time -f "lift maxrss %M KB, %e s" "$PY" "$P/x64recomp.py" --partial --no-tables --split "$SPLIT" --stop 0x1406110d0 \
        --roots-file "$OUT/all_roots.txt" "$EXE" "$OUT/start_recomp.c" > "$OUT/lift.log" 2> "$OUT/lift.time"
    tail -1 "$OUT/lift.log" > "$OUT/lift.txt"
    ls "$OUT"/start_recomp.c.part*.c > "$OUT/parts.txt"
    objs=$(CF="${CF[*]}" xargs -P "$JOBS" -I{} bash -c 'CF=($CF_STR); compile_part "$@"' _ {} < "$OUT/parts.txt")
    cc "${CF[@]}" -O0 -c -o "$OUT/start_recomp.o" "$OUT/start_recomp.c" || { echo "kompilasi utama gagal"; break; }
    cc -o "$OUT/start_rec" "$OUT/init_rec.o" "$OUT/w32_rec.o" "$OUT/w32.o" "$OUT/rt.o" "$OUT/start_recomp.o" $objs -lm || { echo "link gagal"; break; }
    "$OUT/start_rec" "$EXE" start > "$OUT/host.txt" 2> "$OUT/host.err"; rc=$?
    t=$(grep -oE "tujuan 0x[0-9a-f]+ \((awal fungsi game|fungsi game \(alamatnya|fungsi ekspor)" "$OUT/host.err" | head -1 | awk '{print $2}')
    echo "iterasi $it: $(cat "$OUT/lift.txt") | $(cat "$OUT/lift.time" | tail -1) | exit $rc ${t:+akar baru $t}" | tee -a "$OUT/progress.log"
    if [[ $rc -ne 0 && -n "$t" ]]; then
        if grep -q "^$t " "$OUT/found_roots.txt"; then echo "akar $t sudah ada tapi tetap gagal" >&2; break; fi
        echo "$t  # ditemukan iterasi $it" >> "$OUT/found_roots.txt"
        "$PY" "$HERE/expand_root.py" "$EXE" "$t" >> "$OUT/found_roots.txt"; continue
    fi
    break
done
echo "akar ditemukan saat build: $(wc -l < "$OUT/found_roots.txt")"
echo "rekompilasi host: exit $rc"; grep -v "^\[game" "$OUT/host.err" | tail -12
if [[ -s "$OUT/ref.txt" && -s "$OUT/host.txt" ]]; then
  if diff -q "$OUT/ref.txt" "$OUT/host.txt" >/dev/null; then echo "host: state IDENTIK"; else echo "host: state BERBEDA"; diff "$OUT/ref.txt" "$OUT/host.txt" | head -20; fi
else echo "host: tidak ada state untuk dibandingkan (trap sebelum titik pemeriksaan)"; fi
grep -E "^(STOP|PROGRESS|SUMMARY)" "$OUT/ref.txt" || true
