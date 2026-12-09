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
| `ntp3` | Tekstur NUT (format, ukuran, mip) | 37.742 tekstur di 34.718 XFBIN; mip0 = rumus format untuk BC1/2/3, RGB565, RGBA8, BGRA8 (≥99,7%). Format 6 (160) dan 7 (124) terbukti **16 bit per texel** dari ukuran; tata letak kanal (5551/4444/565) belum dapat dibuktikan tanpa referensi, jadi renderer masih menolaknya |
| `nud` | Mesh NDP3: polyset, poligon, verteks (tipe 0/1/3/6/7, tulang 0/0x10/0x20/0x40), strip→segitiga | **70.210/70.210** model terurai (stage 17.785, karakter 52.425), semua indeks < jumlah verteks. Stage: 0,09% verteks di luar bola batas. Karakter: 28% di luar bola karena posisi relatif tulang (butuh skeleton) |
| `skeleton` | `nuccChunkClump` (jumlah tulang, indeks induk, id coord relatif halaman) + `nuccChunkCoord` (posisi, rotasi Euler derajat, skala) → matriks dunia | **1.531/1.531** clump di 728 file model karakter (`*bod1.xfbin`), 126.959 tulang; setiap id menunjuk `nuccChunkCoord`, setiap induk sebelum anaknya. Urutan rotasi Euler **belum** terbukti (model `bod1` tidak punya mesh single-bind untuk mengujinya) |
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

1. Skinning: id tulang verteks NUD paling cocok sebagai indeks langsung ke tulang clump. Pada 41 file model,
   median jarak verteks ke posisi tulang berbobot terbesar 111 unit, sedangkan kontrol (indeks digeser +7 / dibalik)
   ~1.400 unit. Belum tuntas: 19% id melewati jumlah tulang clump, dan urutan rotasi Euler belum terbukti.
2. Pengikatan material → tekstur (`nuccChunkMaterial`), format NUT 6/7, urutan byte RGB565 (baru ukuran yang terverifikasi).
3. Penampil arena di perangkat (SurfaceView + swapchain) setelah poin 1–2 terverifikasi.
4. Animasi `nuccChunkAnm`, kamera, collision (`nuccChunkModelHit`), lalu logika pertarungan, chakra, ninjutsu,
   audio (ADX2/HCA), input.

Logika pertarungan asli ada di kode `NSUNSC.exe`; mesin native harus mengimplementasikannya ulang. Itu
pekerjaan terbesar dan belum dimulai.
