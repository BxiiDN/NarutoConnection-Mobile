# Mesin native ARM64 (C++ / Vulkan): status

Jalur ini **tidak** menjalankan kode `NSUNSC.exe`. Mesin membaca file game asli milik pengguna langsung dari
`/storage/emulated/0/NSConnection` (SAF, tanpa salinan) dan merender dengan Vulkan. Tidak ada aset game di repo/APK.

Status jujur: **belum ada gameplay.** Yang selesai adalah lapisan aset dan renderer dasar; daftar di bawah
menyebut apa yang sudah terbukti dan bagaimana.

## Lapisan aset (`app/src/main/cpp/engine/asset`)

| Modul | Fungsi | Bukti (data asli pengguna, host x86-64, 9 Des 2026) |
|---|---|---|
| `nucc_cipher` | Dekripsi in-place entri CPK. Seed xorshift-128 dibaca dari `NSUNSC.exe` pengguna (pola instruksi callback `0x14136a140`), tidak disimpan di repo | Kunci ditemukan tepat di 1 lokasi (offset file `0x136958b` = VA `0x14136a18b`) |
| `vfs` | Mount semua `.cpk` di tempat; baca = dekripsi → CRILAYLA → data | 13 arsip, 34.871 file. `dataRegion.cpk`: **8.585/8.585** entri valid NUCC, ukuran = TOC |
| `xfbin` | Kontainer NUCC: tabel tipe/path/nama, chunk map, extra indices, halaman | `data/stage` 210/210, `data/spc` 6.362/6.362 terurai, 0 gagal |
| `ntp3` | Tekstur NUT (format, ukuran, mip) | 37.742 tekstur di 34.718 XFBIN; mip0 = rumus format untuk BC1/2/3, RGB565, RGBA8, BGRA8 (≥99,7%). Format 6 (160) dan 7 (124): 16 bit per texel, big-endian. Lebar field diukur dari data (laju flip per bit antar-texel bertetangga turun di setiap batas kanal): 6 = 1|5|5|5, 7 = 4|4|4|4. Kini didekode sebagai A1RGB5 dan RGBA4444; urutan R/B (6) dan nibble alfa (7) mengikuti konvensi RGB565 dan **belum** terverifikasi |
| `nud` | Mesh NDP3: polyset, poligon, verteks (tipe 0/1/3/6/7, tulang 0/0x10/0x20/0x40), strip→segitiga | **70.210/70.210** model terurai (stage 17.785, karakter 52.425), semua indeks < jumlah verteks. Stage: 0,09% verteks di luar bola batas. Karakter: tipe verteks 1 ternyata 32 byte (pos+pad, normal+pad); dengan tata letak yang benar 0 verteks skinned di luar bola batas dan 0 id tulang di luar rentang (sebelumnya 44% dan 19% akibat stride 4 byte terlalu pendek) |
| `skeleton` | `nuccChunkClump` (jumlah tulang, indeks induk, id coord relatif halaman) + `nuccChunkCoord` (posisi, rotasi Euler derajat, skala) → matriks dunia | **1.531/1.531** clump di 728 file model karakter (`*bod1.xfbin`), 126.959 tulang; setiap id menunjuk `nuccChunkCoord`, setiap induk sebelum anaknya. Urutan rotasi **ZYX** (Z diterapkan dulu: M = T·Rx·Ry·Rz·S), derajat: median jarak verteks skinned ke tulang berbobot terbesar 158 vs ≥320 untuk lima urutan lain dan 993 bila dianggap radian (seluruh 728 file, 1.531 clump, 13,5 juta verteks: ZYX 9,4 vs 22–91) |
| `texdecode` | BC1/2/3/4/5, RGB565, RGBA8, BGRA8 → RGBA8 di CPU (driver Qualcomm tidak punya BC) | Vektor uji buatan tangan (`tests/host/test_engine_asset.cpp`); BC1 native vs CPU identik di lavapipe |

Alat: `tools/nsctool` (`key`, `list`, `cat`, `verify`, `chunks`, `textures`, `models`) berjalan pada instalasi pengguna
dan tidak menulis apa pun ke folder game. Di perangkat, Scan menjalankan verifikasi sampel yang sama lewat
`NativeCore.engineVerifyAssets` (hasil di `reports/scan_latest.json` → `engineAssets`).

## Renderer Vulkan (`app/src/main/cpp/engine/render`)

- Fungsi Vulkan dimuat dari `vkGetInstanceProcAddr` driver terpilih: driver Qualcomm bawaan, atau Turnip lewat
  libadrenotools (kode pemuatan yang sama dengan uji driver build-5, `vkprobe::openDriver`).
- Target internal = viewport 16:10 × render scale, depth, lalu blit ke swapchain/offscreen dengan bingkai 16:10.
- Tekstur BC diunggah native bila `textureCompressionBC` ada; selain itu didekode CPU. Kualitas tekstur = jumlah
  mip teratas yang dibuang. Batas FPS 30/60 = FIFO + pembatas waktu frame. `VkPipelineCache` disimpan per driver.
- Shader GLSL dikompilasi `glslc` NDK saat build.

**Uji mandiri** (`selftest.cpp`, konten prosedural saja): letterbox 16:10, uji depth, render scale nyata, BC1 native
vs CPU, mip skip, pacing FPS, cache pipeline. Hasil lavapipe (host): LULUS. Di perangkat: Grafis → *Uji renderer*,
dijalankan di proses `:gpuprobe`. **Belum dijalankan di Pad 6** (perangkat tidak terhubung saat sesi build-6).

Pengaturan launcher yang benar-benar dipakai renderer: render scale, batas FPS, kualitas tekstur, rasio 16:10,
cache shader. Opsi lain (AA, bayangan, bloom, dst.) tetap terkunci.

## Belum ada (urutan kerja berikutnya)

1. Skinning: id tulang verteks = indeks langsung tulang clump; verteks di ruang model (pose bind).
   Selesai di engine (`engine/anim`): pose bind dari skeleton (Euler ZYX → kuaternion), matriks invers bind,
   track keyframe TRS (lerp / slerp / step, loop), palet skin (world × invers bind). Renderer: atribut tulang/bobot
   per verteks, palet tulang di storage buffer (8.192 matriks per frame), skinning di vertex shader. Diuji dengan
   batang dua tulang prosedural (self-test renderer, lavapipe). Belum: decoding track `nuccChunkAnm` ke `Clip`.
2. `nuccChunkAnm` (`engine/asset/anm`): header, tabel clump, pasangan coord (induk, anak), lalu entri
   (u16 clump, u16 coord, u16 tipe, u16 jumlah track) dengan header track (indeks, format, jumlah key, ukuran) dan
   data per track yang dipadatkan ke 4 byte. Slot: 0 posisi, 1 rotasi, 2 skala, 3 opasitas. Format terdekode:
   5/6 vec3 (konstan/berkey), 8 Euler derajat, 10 kuaternion berkey, 11/12 float, 15 s16 per frame,
   16 vec3 Q12 per frame, 17 kuaternion Q14 per frame. Entri non-coord (kamera/lampu/material) belum dipahami:
   chunk berhenti di sana dan hanya entri coord sebelumnya yang dipakai (ditandai parsial).
   Seluruh `data/spc` (1.712 file): 30.092/30.252 chunk terurai (16.757 lengkap, 13.335 parsial), 160 gagal;
   55,4 juta key rotasi, 0,002% bukan kuaternion satuan (dibuang saat konversi); 1,6 juta entri coord cocok nama
   tulang skeleton karakternya. `anmToClip` mengubahnya ke `Clip` engine (30 FPS).
2. Pengikatan material → tekstur (`nuccChunkMaterial`), format NUT 6/7, urutan byte RGB565 (baru ukuran yang terverifikasi).
3. Penampil arena di perangkat (SurfaceView + swapchain) setelah poin 1–2 terverifikasi.
4. Animasi `nuccChunkAnm`, kamera, collision (`nuccChunkModelHit`), lalu logika pertarungan, chakra, ninjutsu,
   audio (ADX2/HCA), input.

Logika pertarungan asli ada di kode `NSUNSC.exe`; mesin native harus mengimplementasikannya ulang. Itu
pekerjaan terbesar dan belum dimulai.

## Runtime Android (`engine/runtime`, proses `:engine`)

Dibuka dari Grafis → "Jalankan runtime engine (adegan uji)", dengan driver terpilih (sistem atau Turnip lewat
libadrenotools) dan pengaturan grafis peluncur. Adegannya konten uji prosedural (lantai kotak-kotak, balok, figur
kolom dua tulang); tidak memuat aset game.

| Modul | Isi | Uji |
|---|---|---|
| `android_runtime` | thread render pada `ANativeWindow`, siklus surface (buat/ubah ukuran/hancur), pause/resume, JNI | build CI; perangkat belum |
| `diagnostics` | FPS, frame time rata-rata/p99/maks, CPU % proses, RSS, RAM sistem, zona termal, GPU busy/clock kgsl | host (pohon /proc & /sys palsu) |
| `thermal` | governor per jenis sensor (CPU 82/92, GPU 78/88, skin 42/46, baterai 41/44 °C) + Android Thermal API (status ≥ MODERATE/SEVERE, headroom ≥ 0,80/0,95); naik seketika, turun setelah histeresis dan 10 s | host |
| `jobs` | pool worker (maks 4, menyisakan inti untuk render+audio) + cache aset LRU (20% RAM, 256 MiB–1,5 GiB) | host (ASan/UBSan) |
| `audio` | mixer float stereo 48 kHz (voice, loop, gain, clamp) + stream AAudio low-latency | mixer host; AAudio perangkat belum |
| `input` | sentuhan (drag, pinch), sumbu & tombol gamepad, snapshot per frame | host |
| `collision` | bola vs AABB dan bidang tanah, push-out iteratif | host |

Overlay diagnostik diperbarui 2×/detik; nilai terburuk ditulis ke `reports/runtime_latest.json` saat keluar.
