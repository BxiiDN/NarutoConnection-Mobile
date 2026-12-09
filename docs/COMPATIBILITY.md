# Laporan Kompatibilitas — NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS (PC) → Android ARM64

Target: Xiaomi Pad 6 (pipa) · Snapdragon 870 · Adreno 650 · RAM 8 GB · penyimpanan 256 GB
Tanggal audit: Desember 2026 · Status ringkas: **game belum dapat dijalankan di Android. Launcher, auditor ARM64, dan alat pendukung sudah dibangun.**

## 1. Kesimpulan

| Pertanyaan | Jawaban |
|---|---|
| Apakah EXE bisa langsung dikonversi menjadi APK? | **Tidak.** `NSUNSC.exe` berisi instruksi x86-64 untuk Windows, memanggil Direct3D 11/12, DXGI, XInput, DirectSound/XAudio, dan Steamworks. |
| Ada source port / dekompilasi / rekompilasi publik? | **Tidak ditemukan.** Yang ada hanyalah alat modding Windows (lihat §4). |
| Apakah rekompilasi statis layak *sekarang*? | **Belum.** Tidak ada rekompiler statis x86-64 PE → ARM64 yang matang; selain itu seluruh lapisan Win32 + Direct3D harus diganti dengan implementasi native, dan pembungkus DRM Steam (bila ada, terdeteksi lewat section `.bind`) tidak akan dibuka oleh proyek ini. |
| Jalur eksekusi ARM64 melalui komponen game nyata yang sudah terbukti | **Data game** (arsip CPK, CRILAYLA, XFBIN/NUCC) dibaca oleh kode C++ native ARM64 di `libnscore.so`. **Kode game**: hanya fungsi terpilih (RNG/hash Nucc, dekripsi + CRILAYLA CPK) yang sudah direkompilasi statis dan terbukti identik di Pad 6, di repositori terpisah; tidak dipaketkan ke APK. Jalur ke gameplay terhenti di gerbang Steam (§1a). |
| Apakah game dinyatakan siap? | **Tidak.** Launcher mewajibkan modul `libnsc_game.so` (ARM64) yang cocok dengan hash EXE; modul itu belum ada, jadi status selalu *BELUM SIAP*. |

## 1a. Gerbang Steam di WinMain (temuan 9 Des 2026, disassembly NSUNSC.exe SHA-256 `cecf0405…b20d1e`)

`WinMain` (`0x1406110d0`) memanggil `SteamAPI_RestartAppIfNecessary(1020790)` lalu `SteamAPI_Init()`. Bila
`SteamAPI_Init` gagal, game menampilkan `MessageBoxW("Could not initialize Steam.", "SYSTEM ERROR")` dan keluar
dengan nilai 0. `nnMain` (`0x140ae3ba0`), yang menjalankan `Memory::Initialize`, `Framework::Initialize`,
`ccApplication::Initialize`, dan loop scene, **hanya** dipanggil setelah `SteamAPI_Init` berhasil.

Akibatnya:
- Di Android tidak ada klien Steam, jadi `SteamAPI_Init` yang jujur selalu gagal dan kode game berhenti sebelum grafis,
  audio, atau gameplay.
- Mengganti `steam_api64` dengan implementasi yang melaporkan sukses tanpa Steam berarti melewati pemeriksaan lisensi.
  Itu **di luar batas proyek** (tanpa melewati DRM), jadi jalur rekompilasi statis kode game tidak dapat mencapai menu
  utama tanpa keputusan lisensi dari pemegang hak.
- Bukti rekompilasi yang ada (RNG/hash Nucc, pipeline CPK, startup CRT sampai initializer ke-2000; lihat
  repositori `Naruto-Storm-Connectios-Mobile`, `tools/native_poc`) tetap berlaku untuk kode **sebelum** WinMain dan
  untuk subsistem yang dipanggil terpisah. Kode C hasil rekompilasi adalah turunan kode game, jadi tidak dipaketkan
  ke APK publik; modul seperti itu hanya boleh dibangun di mesin pengguna dari salinan miliknya.
- Jalur yang tersisa tanpa melewati DRM: reimplementasi engine native yang hanya membaca aset asli (§7 poin 3).

## 2a. Hasil scan nyata dari Pad 6 (9 Des 2026, launcher 0.1.4)

Perangkat: Xiaomi 23043RP34C (pipa), SM8250, Android 17 (API 37), HyperOS OS4.0.0.37. Kode audit berjalan sebagai **arm64-v8a** (`aarch64: true`).

| Temuan | Nilai |
|---|---|
| Isi folder | 1.450 file, 901 folder, 32,4 GB |
| `NSUNSC.exe` | PE32+ **x86-64**, 38,1 MB, FileVersion 1.0.0.0, link 2026-09-02, SHA-256 `cecf0405…b20d1e` |
| Section | `.text` 24,3 MB (entropi 6,46 — kode biasa), `.rdata`, `.data`, `.pdata`, `.msvcjmc`, `_RDATA`, `.rsrc`, `.reloc` |
| Pembungkus DRM | **Tidak ada tanda** (tanpa `.bind`, entropi kode normal) |
| API | `d3d11.dll` (D3D11CreateDevice), `D3DCOMPILER_47` (D3DCompile/D3DReflect), XInput 9.1.0, DirectInput 8, WinMM; penanda XAudio2 ada di string (dimuat dinamis) |
| Lain | Steamworks (12 fungsi), Winsock/WinINet + pola libcurl statis, OpenMP (VCOMP140), MSVC runtime 140, 1 TLS callback |
| Middleware | penanda CRIWARE ×28, CRI File System ×6, NUCC/xfbin ×868, DXBC ×988 |
| Struktur data | `data/launch`, `data/sim`, `data/disc` (bukan `data_win32`) |
| Arsip CPK | **13/13 valid, 45.717 entri** dibaca kode ARM64: movie2 (56 USM, 11,2 GB), data1 (8.514), data3 (11.374), data2 (4.110), platform1/2, dataRegion, soundRegion, sound, adx2/adx2Region1/2 (AWB), movie1 |
| Isi entri | USM (CRID) ✔, AWB (AFS2) ✔; sampel `.xfbin` **tidak bertanda NUCC maupun CRILAYLA** → kemungkinan besar terenkripsi per file (cocok dengan catatan NSC-Toolbox "support for encrypted files in CPK") |
| File shader lepas | `.cso/.csox/.fxo/.fxx/.ags/.sb/.nvn` masing-masing 45 file |
| File yang kurang | `steam_api64.dll` (diimpor EXE; folder hanya berisi `steam_api.dll`) |

Arti untuk port:
- Hambatan DRM **tidak terlihat** pada EXE ini; disassembly statis secara teknis mungkin.
- Hambatan yang tersisa tetap besar: rekompiler x86-64 PE → ARM64 belum ada dan harus dibuat; Direct3D 11, XInput/DirectInput, XAudio2, Winsock, Steamworks harus diimplementasikan ulang secara native; aset XFBIN terenkripsi sehingga renderer apa pun butuh cara membuka isinya.

## 2. Audit file game

Audit dijalankan **di perangkat** oleh launcher (Folder Game → Scan) karena file game ada di tablet pengguna, bukan di repositori. Data yang dikumpulkan per scan (`reports/scan_latest.json`):

| Komponen | Yang diperiksa | Cara |
|---|---|---|
| Executable | arsitektur (`Machine`), PE32/PE32+, subsystem, versi (VS_VERSIONINFO + StringFileInfo), section + entropi, impor DLL (+delay-load), TLS callback, Authenticode, SHA-256 | `nscore/pe.cpp` (native ARM64) |
| Engine/middleware | penanda string: CRI ADX2/Sofdec/File System, CRIWARE, NUCC/xfbin, nus3bank, Havok, Bink, Wwise, FMOD, PhysX, DXBC, `vs_5_0/ps_5_0/cs_5_0`, D3D11/12, XInput, XAudio2, Media Foundation, SteamAPI | `scanMarkers` (512 MiB pertama) |
| API grafis | impor `d3d11.dll`, `d3d12.dll`, `dxgi.dll`, `d3dcompiler_47.dll` | impor PE |
| Shader | DXBC / string shader model | penanda string; shader D3D tidak dapat dipakai langsung di Vulkan |
| Audio | `nus3bank`, BNSF, ACB/AWB, HCA/ADX | magic per entri CPK |
| Video | USM (CRID) | magic per entri CPK |
| Threading | impor kernel32 (thread/sync) tercatat di daftar impor | impor PE |
| Format aset | `data_win32/*.cpk` → entri `.xfbin` (NUCC, CyberConnect2), terkompresi CRILAYLA | `nscore/cpk.cpp`, `assets.cpp` |
| Layanan platform | Steamworks (`steam_api64.dll`), jaringan Winsock/WinHTTP | impor PE + file DLL |
| File yang kurang | `NSUNSC.exe`, `data_win32/`, `steam_api64.dll` | daftar inti; daftar referensi resmi lengkap belum tersedia |

Fakta dari sumber publik:
- Steam App ID **1020790**; DirectX 11 (DirectX 12 opsional, perlu Windows 10 1809+ dan VRAM 4 GB); 64-bit wajib.
- Executable **`NSUNSC.exe`**, data di **`data_win32`** berupa arsip **CPK**; aset karakter berformat **XFBIN**; audio **nus3bank/BNSF** (berdasarkan kode NSC-ModManager).
- Save PC (Steam): `<Steam>\userdata\<id>\1020790\remote\`.
- Komunitas modding memakai **ModdingAPI** yang disuntikkan lewat proxy `d3dcompiler_47.dll` → kode Windows, tidak dapat berjalan di Android.

## 3. Hambatan spesifik (per komponen)

1. **CPU** — `NSUNSC.exe` adalah x86-64. Larangan proyek (tanpa emulator, interpreter, JIT, Box64/FEX/Wine/Winlator/QEMU/VM/streaming) menyisakan satu jalur: rekompilasi statis sebelum runtime. Belum ada alat yang matang untuk PE x86-64 sebesar ini (C++ dengan vtable, indirect call/jump table, SEH/unwind `.pdata`, kode SIMD SSE/AVX).
2. **DRM** — bila section `.bind` terdeteksi, kode asli terenkripsi oleh stub Steam sampai dijalankan di Windows. Proyek ini **tidak** membuka/menghapus DRM, jadi disassembly statis atas kode terenkripsi tidak mungkin.
3. **Grafis** — Direct3D 11/12 + shader DXBC/HLSL harus diganti renderer Vulkan native (termasuk translasi shader offline ke SPIR-V). Adreno 650 dengan driver Qualcomm **tidak mendukung tekstur BC** secara native (diperiksa oleh uji driver); Turnip mendukung BC. Ini memengaruhi pemilihan driver.
4. **Audio/video** — middleware CRI (ADX2/Sofdec) dan nus3bank tertaut statis di EXE; butuh implementasi native ARM64.
5. **Platform** — Steamworks (lisensi, cloud save, online), Win32 (file, thread, jendela, input XInput) harus diganti lapisan Android.
6. **Timing** — belum terbukti apakah simulasi/animasi/timer terikat frame; FPS > 60 dan 16:10 tetap dikunci.

## 4. Proyek terkait yang diperiksa

| Proyek | Isi | Lisensi | Relevansi |
|---|---|---|---|
| TheLeonX/NSC-ModManager | Mod manager C#/WPF (Windows) | tidak ada berkas LICENSE di repo | Dipakai sebagai referensi format `.nsc` (ZIP + `mod_config.ini`), nama exe `NSUNSC.exe`, folder `data_win32`; tidak ada kode yang disalin |
| TheLeonX/NSC-Toolbox | Editor param `.xfbin` (Windows) | — | Referensi nama file param |
| ModdingAPI (ZealotTormunds dkk.) | DLL hook Windows | — | Tidak dapat dipakai di Android ARM64 |
| bylaws/libadrenotools | Muat driver Vulkan kustom tanpa root | BSD-2-Clause | **Dipakai** (submodule) |
| Mesa Turnip | Driver Vulkan open-source Adreno | MIT | Diimpor pengguna sebagai paket |
| Youjose/PyCriCodecs | Codec CRI | lihat repo | Hanya dibaca sebagai rujukan format, tidak dibangun/disalin |

Tidak ditemukan proyek dekompilasi, source port, atau rekompilasi untuk STORM CONNECTIONS maupun seri STORM lain.

## 5. Apa yang sudah berjalan di ARM64 (dapat diverifikasi)

| Komponen | Bukti |
|---|---|
| `libnscore.so` (arm64-v8a) | `abiInfo()` melapor `aarch64:true`; tercantum di laporan scan (`nativeAbi`) |
| Parser @UTF/CPK/CRILAYLA/XFBIN | Uji (ASan/UBSan) di CI terhadap fixture independen (`tests/host`) — termasuk tabel ter-mask dan CRILAYLA dengan back-reference — dijalankan di x86-64 **dan di CPU aarch64 sungguhan** (job `native-arm64`) |
| Pembacaan arsip CPK asli | Dilakukan saat scan di Pad 6 (TOC setiap `.cpk`, sampel entri per ekstensi, magic diverifikasi) |
| Probe Vulkan | Diuji di aarch64 + Mesa lavapipe di CI (fill/copy/clear, data terverifikasi, ~13 GB/s copy sintetis); di Pad 6 dijalankan di proses `:gpuprobe` |
| Simbol JNI & libadrenotools di APK | Diperiksa dari APK rilis: 8 fungsi `NativeCore`, 2 fungsi `VkProbe`, `adrenotools_open_libvulkan` tertaut, hook `libmain_hook.so` dkk. ikut terpaket |

## 6. Yang belum diuji di Pad 6

Pengembang tidak memiliki akses fisik ke perangkat. Semua angka perangkat harus berasal dari **Diagnostik → Ekspor paket diagnostik** di Pad 6. Pengujian gameplay (menu, pemilihan karakter, pertandingan, audio, save/load dalam game, mods dalam game, background/resume, pertandingan berulang) **diblokir** sampai modul ARM64 tersedia — lihat `docs/TESTING.md`.

## 7. Jalan ke depan yang realistis

1. Kumpulkan laporan scan dari Pad 6 (hash EXE, section, impor, penanda) → isi tabel `KnownBuilds`.
2. Tentukan apakah EXE dibungkus DRM (section `.bind`). Bila ya, rekompilasi statis tidak dapat dilakukan proyek ini.
3. Alternatif sah tanpa membuka DRM: **reimplementasi engine native** (seperti pendekatan proyek NStorm 2) yang hanya membaca aset asli (CPK/XFBIN/nus3bank) — skala pekerjaan sangat besar (renderer, animasi, logika pertarungan 130+ karakter).
4. Bila suatu saat ada modul ARM64 yang sah: modul harus mengikuti kontrak `docs/ARM64_MODULE_CONTRACT.md`; launcher memvalidasi ABI, ekspor, dan hash EXE sebelum menyatakan siap.
