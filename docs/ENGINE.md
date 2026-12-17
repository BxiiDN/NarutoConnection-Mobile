# Mesin native ARM64 (C++ / Vulkan): status

Jalur ini **tidak** menjalankan kode `NSUNSC.exe`. Mesin membaca file game asli milik pengguna langsung dari
`/storage/emulated/0/NSConnection` (SAF, tanpa salinan) dan merender dengan Vulkan. Tidak ada aset game di repo/APK.

Status jujur: tidak ada gameplay game ini. Yang ada: lapisan aset terverifikasi, renderer Vulkan, runtime Android,
mode duel generik engine, dan penampil model/arena dari file game milik pengguna (belum diuji di Pad 6). Hasil Pad 6 pertama: lihat *Hasil perangkat*.

## Lapisan aset (`app/src/main/cpp/engine/asset`)

| Modul | Fungsi | Bukti (data asli pengguna, host x86-64, 9 Des 2026) |
|---|---|---|
| `nucc_cipher` | Dekripsi in-place entri CPK. Seed xorshift-128 dibaca dari `NSUNSC.exe` pengguna (pola instruksi callback `0x14136a140`), tidak disimpan di repo | Kunci ditemukan tepat di 1 lokasi (offset file `0x136958b` = VA `0x14136a18b`) |
| `vfs` | Mount semua `.cpk` di tempat; baca = dekripsi → CRILAYLA → data | 13 arsip, 34.871 file. `dataRegion.cpk`: **8.585/8.585** entri valid NUCC, ukuran = TOC |
| `xfbin` | Kontainer NUCC: tabel tipe/path/nama, chunk map, extra indices, halaman | `data/stage` 210/210, `data/spc` 6.362/6.362 terurai, 0 gagal |
| `ntp3` | Tekstur NUT (format, ukuran, mip) | 37.742 tekstur di 34.718 XFBIN; mip0 = rumus format untuk BC1/2/3, RGB565, RGBA8, BGRA8 (≥99,7%). Format 6 (160) dan 7 (124): 16 bit per texel, big-endian. Lebar field diukur dari data (laju flip per bit antar-texel bertetangga turun di setiap batas kanal): 6 = 1|5|5|5, 7 = 4|4|4|4. Statistik field atas 139 tekstur format 6 dan 113 format 7 (30,5 dan 7,1 juta texel): alfa = field yang berkorelasi lemah dengan field lain dan hampir selalu 0/maks. Format 6: bit 15 (korelasi 0,11, 2 nilai) → A1RGB5. Format 7: nibble 15–12 (korelasi 0,21 vs ~0,7; 91% bernilai 0 atau 15) → **ARGB4444** (sebelumnya salah didekode sebagai RGBA4444). Urutan R/B: 3 pasangan tekstur bernama sama dengan format terverifikasi cocok dengan R di bit atas; sampel kecil, belum pasti |
| `nud` | Mesh NDP3: polyset, poligon, verteks (tipe 0/1/3/6/7, tulang 0/0x10/0x20/0x40), strip→segitiga | **70.210/70.210** model terurai (stage 17.785, karakter 52.425), semua indeks < jumlah verteks. Stage: 0,09% verteks di luar bola batas. Karakter: tipe verteks 1 ternyata 32 byte (pos+pad, normal+pad); dengan tata letak yang benar 0 verteks skinned di luar bola batas dan 0 id tulang di luar rentang (sebelumnya 44% dan 19% akibat stride 4 byte terlalu pendek) |
| `skeleton` | `nuccChunkClump` (jumlah tulang, indeks induk, id coord relatif halaman) + `nuccChunkCoord` (posisi, rotasi Euler derajat, skala) → matriks dunia | **1.531/1.531** clump di 728 file model karakter (`*bod1.xfbin`), 126.959 tulang; setiap id menunjuk `nuccChunkCoord`, setiap induk sebelum anaknya. Urutan rotasi **ZYX** (Z diterapkan dulu: M = T·Rx·Ry·Rz·S), derajat: median jarak verteks skinned ke tulang berbobot terbesar 158 vs ≥320 untuk lima urutan lain dan 993 bila dianggap radian (seluruh 728 file, 1.531 clump, 13,5 juta verteks: ZYX 9,4 vs 22–91) |
| `texdecode` | BC1/2/3/4/5, RGB565, RGBA8, BGRA8 → RGBA8 di CPU (driver Qualcomm tidak punya BC) | Vektor uji buatan tangan (`tests/host/test_engine_asset.cpp`); BC1 native vs CPU identik di lavapipe |

Alat: `tools/nsctool` (`key`, `list`, `cat`, `verify`, `chunks`, `textures`, `models`) berjalan pada instalasi pengguna
dan tidak menulis apa pun ke folder game. Di perangkat, Scan menjalankan verifikasi sampel yang sama lewat
`NativeCore.engineVerifyAssets` (hasil di `reports/scan_latest.json` → `engineAssets`).

## Animasi `nuccChunkAnm` (`engine/asset/anm`)

Header: +8 jumlah entri, +10 loop, +12 clump, +14 objek lain, +16 jumlah daftar referensi kedua (u16, hampir selalu 0),
+18 jumlah pasangan coord (u16). Lalu: tabel clump, pasangan coord (8 B), referensi objek lain (u32), referensi kedua
(u32), entri (u16 clump, u16 coord, u16 tipe, u16 jumlah track; header track 8 B; data dipadatkan ke 4 B).

Tipe entri: 1 tulang (coord), 2 kamera (posisi fmt 6, rotasi fmt 17, FOV fmt 12; clump 0xFFFF = indeks objek lain),
4 parameter material (15–23 slot fmt 11/22/24), 5 lampu (warna fmt 20, intensitas fmt 22, arah fmt 17), 6 dan 8.
Format track: 5/6 vec3, 8 Euler, 10 kuaternion berkey, 11/12 float, 15 s16, 16 vec3 Q12, 17 kuaternion Q14,
20 RGB u8, 22 float per frame, 24 float per frame bertangga (offset UV sprite), 26 vec3 float per frame,
27 kuaternion Q14 per frame, 29 s16 per frame (opasitas, tentatif). Track kamera/lampu/material tersedia lewat
`anmToProperties` + `sampleProperty` (slerp untuk rotasi, tahan untuk bertangga).

Seluruh `data/spc` (1.712 file, 30.252 chunk; host, 9 Des 2026): **30.252 terurai lengkap, 0 parsial, 0 gagal**
(sebelumnya 16.757 lengkap, 13.335 parsial, 160 gagal). 86,6 juta key rotasi; 4.847 bukan satuan (dibuang saat
konversi). Format 27: 100% key kuaternion satuan. Format 26: besaran sebanding format posisi/skala yang sudah dikenal
(posisi rata-rata 827 vs 1.293 format 6). Format 21 (slot skala, 12 B/key, 7.397 track) **belum** terdekode: isinya
bukan float (maks tepat 2^19, ada nilai tak hingga), dilewati menurut ukurannya. 1.995.428 entri coord cocok nama
tulang skeleton karakternya.

## Batas proyek

Engine tidak menjalankan kode `NSUNSC.exe` dan tidak meniru logika permainannya. Sejak build ini engine **boleh
menampilkan** model dan arena dari file game milik pengguna sendiri (salinan resmi), lewat *Penampil file game*
di bawah. Tidak ada aset game di repo atau APK. Sistem pertarungan tetap sistem genre generik, bukan tiruan game ini.

## Penampil file game (`engine/asset/game_model`, `engine/runtime/game_viewer`)

Grafis → *Buka penampil file game* membuka runtime engine dalam mode 2. Aktivitas mendaftar folder NSConnection
lewat SAF, membuka `NSUNSC.exe` dan semua `.cpk` hanya-baca, lalu `nativeMountGame` me-mount arsip di tempat
(fd di-dup, tanpa salinan). Daftar: karakter = `…spc/…bod1.xfbin`, arena = `…stage/….xfbin`.

Per file: baca (dekripsi → CRILAYLA) → XFBIN → `buildGameModel`:
- semua mesh NDP3 di `nuccChunkModel`; skeleton = clump pertama di halaman yang sama (urutan ZYX, terverifikasi);
- polyset kaku (single-bind) dipindah dengan matriks dunia tulangnya; verteks skinned dipakai apa adanya
  (ruang model, pose bind; terverifikasi: 0 verteks skinned di luar bola batas);
- tekstur: hash pertama material NUD (material + 0x20, tata letak NUD publik) dicocokkan dengan hash `GIDX` di
  header NUT pada file yang sama. **Belum terverifikasi pada data game ini.** Bagian tanpa kecocokan digambar
  abu-abu, tidak dipasangi tekstur tebakan. Overlay menampilkan jumlah bagian bertekstur dan contoh hash material /
  GIDX supaya hasilnya bisa dinilai di perangkat; `nsctool viewcheck` menghitung hal yang sama di PC.
- bagian digabung per tekstur (satu buffer per grup) agar jumlah alokasi GPU kecil pada arena besar.

Kamera: geser = orbit, cubit = zoom, stik = orbit; tombol *Karakter / Arena / Sebelumnya / Berikutnya*
(gamepad: A berikutnya, B sebelumnya, X ganti kategori). Belum ada: animasi, warna verteks, mode blend material,
posisi objek arena dari coord selain single-bind, file tekstur bersama di XFBIN lain.

Uji host: `testGameModel` (hash GIDX dari header NUT, polyset kaku ditempatkan oleh tulang, material di luar mesh
diabaikan, hash tak dikenal → tanpa tekstur). **Belum dijalankan di Pad 6 dan belum dibandingkan dengan file asli.**

## Renderer Vulkan (`app/src/main/cpp/engine/render`)

- Fungsi Vulkan dimuat dari `vkGetInstanceProcAddr` driver terpilih: driver Qualcomm bawaan, atau Turnip lewat
  libadrenotools (kode pemuatan yang sama dengan uji driver build-5, `vkprobe::openDriver`).
- Target internal = viewport 16:10 × render scale, depth, lalu blit ke swapchain/offscreen dengan bingkai 16:10.
- Tekstur BC diunggah native bila `textureCompressionBC` ada; selain itu didekode CPU. Kualitas tekstur = jumlah
  mip teratas yang dibuang. Batas FPS 30/60 = FIFO + pembatas waktu frame. `VkPipelineCache` disimpan per driver.
- Shader GLSL dikompilasi `glslc` NDK saat build.

### Material, cahaya, bayangan, efek (`drawScene`)

| Fitur | Implementasi | Uji lavapipe (`selftest.cpp`, piksel 0–255) |
|---|---|---|
| Material | `Material`: kilap, specular, emissive, mode blend (opaque, alpha test, alpha blend, additive), unlit, cast/receive shadow; push constant 112 B (batas jaminan 128 B) | blend benar; urutan transparan B 128 > G 64 |
| Cahaya | matahari Blinn-Phong + ambien hemisfer + 4 lampu titik (atenuasi halus) + kabut exp2 | lampu dekat 242, jauh 0 |
| Bayangan | shadow map D16 ortografis, di-snap ke texel (tanpa kedip saat kamera bergerak), PCF 1×1 / 3×3 / 5×5, depth bias | di bawah balok 51, terbuka 183, bayangan mati 189 |
| Partikel | CPU (`runtime/particles`): emitter, burst, gravitasi, drag, ukuran/warna sepanjang umur, quad menghadap kamera; pipeline additive dan blend | R 235, G 117 |
| Bloom | bright pass (downsample 2 atau 4) → blur H → blur V | 0 → 55 |
| Tonemap | HDR R16G16B16A16F → eksposur, ACES, vinyet | abu-abu 157 |
| AA | FXAA (luma di alpha) | piksel tepi 0 → 308 |

Preset (`renderPreset`): 0 rendah (skala 0,6, 30 FPS, shadow 1024 tanpa PCF, bloom ¼), 1 sedang (0,75, 60 FPS,
2048 PCF 3×3, bloom ¼), 2 tinggi (1,0, 60 FPS, 2048 PCF 5×5, bloom ½). Pada 2880×1800 skala 0,75 = 2160×1350 internal.
CI menjalankan uji ini juga di bawah Khronos validation layer; error validasi menggagalkan job.

**Uji mandiri** (`selftest.cpp`, konten prosedural saja): letterbox 16:10, uji depth, render scale nyata, BC1 native
vs CPU, mip skip, pacing FPS, cache pipeline, fitur di tabel atas. Hasil lavapipe (host): LULUS, 0 error validasi.
Di perangkat: Grafis → *Uji renderer*. Pad 6 (driver Qualcomm bawaan, 10 Des 2026): **LULUS**.

## Hasil perangkat (Xiaomi Pad 6, Android 17, Adreno 650, driver Qualcomm bawaan, 10 Des 2026)

Dijalankan lewat adb (input sintetis `input tap/swipe`), bukan dengan tangan. Turnip belum diuji.

| Uji | Hasil |
|---|---|
| Uji renderer (Grafis) | LULUS; 60 FPS cap, tanpa batas 2572 FPS pada target uji kecil, cache pipeline 64 KB |
| Runtime engine | 2880×1763, internal 2115×1322 (skala 0,75), **59,6 FPS**, p99 frame 34–40 ms, termal L0 selama ±5 menit |
| Cek komponen runtime | **17/21**. Belum: overlay mod, aset pengguna (butuh file pengguna), block, skill (bergantung situasi duel) |

Bug yang hanya muncul di perangkat dan sudah diperbaiki:
- **Adegan terputar 90°.** Panel Pad 6 aslinya potret (1800×2880); aplikasi landscape menerima
  `currentTransform = ROTATE_90` (0x2). Swapchain meneruskannya sebagai `preTransform` padahal keluaran hanya di-blit
  (tidak bisa memutar). Sekarang memakai IDENTITY bila didukung (kompositor yang memutar); transform dicatat di log.
- **Tombol sentuh singkat hilang.** `input tap` (dan ketukan cepat) bisa turun-naik di dalam satu frame, sehingga
  Mode tidak pernah berganti. Tombol yang ditekan sejak snapshot terakhir kini di-latch satu frame.
- **Isi bar HP/energi tak terlihat.** Isi digeser ke `up × right`, yang menjauhi kamera, jadi tertutup latar hitam.
- **Rintangan menutupi duel.** Rintangan yang memotong garis kamera → petarung kini digambar transparan.

Pengaturan launcher yang dipakai renderer: render scale, batas FPS, kualitas tekstur, rasio 16:10, bayangan (mati /
rendah / sedang / tinggi), FXAA, bloom, kepadatan efek, cache shader. Motion blur dan anisotropi tetap terkunci.

## Pertarungan generik (`engine/game/combat`)

Sistem duel 3D generik dengan konten engine sendiri (arketipe Striker dan Brawler, figur prosedural). Tidak meniru
karakter, jurus, angka, atau arena game mana pun.

- Gerak, dash, lompat dengan gravitasi, tahan (chip 10%, hanya dari depan), isi energi, regen energi.
- Combo berantai (tekan serang saat recovery), skala damage −10% per hit (minimum 50%), hitstun, knockback, launcher.
- Hitbox bola di depan penyerang terhadap kapsul vertikal lawan; skill proyektil (biaya energi); serangan area.
- KO, waktu habis (HP persen terbanyak menang), batas arena melingkar, rintangan AABB, pemisahan badan.
- AI 3 tingkat (waktu reaksi, peluang tahan, hukuman saat lawan recovery, ragu-ragu di tingkat rendah).
- Kamera duel: tegak lurus garis kedua petarung, tidak berpindah sisi saat mereka bertukar posisi, jarak menyesuaikan.

Uji host `tests/host/test_game.cpp` (ASan/UBSan): damage dan block, combo 4 hit dengan skala, proyektil, isi energi,
serangan area, KO, waktu habis, batas arena dan rintangan, determinisme, AI sulit vs mudah 20/20 menang, kamera
membingkai kedua petarung.

## Aset terbuka, save, mod

- `asset/open_formats`: OBJ (fan, indeks negatif, normal dihitung), WAV (PCM 16/24/32, float, extensible; resample
  ke 48 kHz stereo), TGA (tipe 2/10, 24/32 bpp).
- `asset/asset_manager`: path relatif saja (menolak absolut, `..`, `.`, backslash), overlay mod lebih dulu, cache LRU,
  dekode bersama (`weak_ptr`), permintaan async lewat pool worker + `poll()`.
- `asset/vfs_overlay`: membaca `prepared/vfs_overlay.json` (format `nsc-vfs-overlay` v1 dari Mods); pencarian
  case-insensitive.
- `runtime/savestate`: kunci=nilai + CRC32, tulis atomik (tmp, fsync, rename), cadangan `.bak` dipakai bila file
  utama rusak.

Folder aset pengguna: `NSConnection/engine_assets`. Isinya hanya file milik pengguna sendiri; APK tidak memuat aset.

## Runtime Android (`engine/runtime`, proses `:engine`)

Dibuka dari Grafis → "Jalankan runtime engine", dengan driver terpilih (sistem atau Turnip lewat libadrenotools),
pengaturan grafis peluncur, dan pilihan di panel *Runtime engine* (mode awal jelajah/duel, arketipe pemain dan
lawan, tingkat AI). Mode jelajah: lantai, balok, figur dua tulang beranimasi, panel kaca transparan, lampu emisif,
api partikel dengan lampu titik berkedip, hingga 3 OBJ milik pengguna. Mode duel: sistem pertarungan di atas,
bar HP/energi billboard, percikan hit, jejak proyektil, aura isi energi, lampu titik pada proyektil. Tombol Mode
(atau Select di gamepad) berganti mode. Tidak memuat aset game.

Kontrol sentuh (`PadView`): stik virtual kiri; tombol Serang, Lompat, Skill, Dash, Tahan, Isi, Spesial; sentuhan di
luar kontrol = drag/pinch kamera. Gamepad: A serang, B lompat, X skill, Y isi, L1 tahan, R1 dash, Start spesial,
Select mode, stik kiri/D-pad gerak, stik kanan & trigger kamera.

Save: posisi kamera/figur, mode, menang/kalah ditulis saat pause, tiap 30 s, setelah tiap ronde, dan saat keluar
(`saves/_engine/runtime_state.txt`). Overlay mod dimuat ke asset manager saat start. Governor termal level 1:
30 FPS, PCF mati, bloom ¼; level 2: juga skala ×0,75, shadow 1024, bloom mati, partikel ½.

**Uji interaktif**: overlay menampilkan daftar cek 21 komponen (frame, bayangan, bloom, FXAA, partikel, transparan,
animasi, kamera, sentuh, gamepad, audio, save dimuat/ditulis, overlay mod, aset pengguna, hit, block, skill,
spesial, KO, API termal) yang menyala hanya saat komponen benar-benar teramati berjalan. Hasil terakhir tampil di
panel Grafis dari `reports/runtime_latest.json`.

| Modul | Isi | Uji |
|---|---|---|
| `android_runtime` | thread render pada `ANativeWindow`, siklus surface (buat/ubah ukuran/hancur), pause/resume, JNI | build CI; perangkat belum |
| `diagnostics` | FPS, frame time rata-rata/p99/maks, CPU % proses, RSS, RAM sistem, zona termal, GPU busy/clock kgsl | host (pohon /proc & /sys palsu) |
| `thermal` | governor per jenis sensor (CPU 82/92, GPU 78/88, skin 42/46, baterai 41/44 °C) + Android Thermal API (status ≥ MODERATE/SEVERE, headroom ≥ 0,80/0,95); naik seketika, turun setelah histeresis dan 10 s | host |
| `jobs` | pool worker (maks 4, menyisakan inti untuk render+audio) + cache aset LRU (20% RAM, 256 MiB–1,5 GiB) | host (ASan/UBSan) |
| `audio` | mixer float stereo 48 kHz (voice, loop, gain, clamp) + stream AAudio low-latency | mixer host; AAudio perangkat belum |
| `input` | sentuhan (drag, pinch), sumbu & tombol gamepad, snapshot per frame | host |
| `collision` | bola vs AABB dan bidang tanah, push-out iteratif | host |
| `particles` | emitter CPU, 16.384 quad maks | host (ASan/UBSan) |
| `savestate` | save atomik + CRC + cadangan | host |

Overlay diagnostik diperbarui 2×/detik; nilai terburuk ditulis ke `reports/runtime_latest.json` saat keluar.
