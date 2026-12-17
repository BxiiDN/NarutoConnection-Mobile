# Kompatibilitas Android

## Status

| Bagian | Status |
|---|---|
| Launcher | Berjalan di Android 10+ arm64-v8a |
| Engine native (Vulkan, audio, sentuh, gamepad) | Berjalan di Xiaomi Pad 6, 59,6 FPS pada 2115×1322 (10 Des 2026, adegan uji) |
| Penampil model dan arena dari file game | Terbangun, **belum diuji** di Pad 6 |
| Permainan STORM CONNECTIONS | **Belum dapat dimainkan** |

## Kebutuhan perangkat

| | Minimum | Perangkat acuan |
|---|---|---|
| Android | 10 (API 29) | Xiaomi Pad 6 (pipa), HyperOS |
| ABI | arm64-v8a saja | Snapdragon 870 |
| GPU | Vulkan 1.0 | Adreno 650 |
| RAM | 6 GB disarankan | 8 GB |
| Ruang kosong | ukuran folder game (±33 GB) | 256 GB |
| Root | tidak perlu | tidak |

Tidak ada build 32-bit, x86, atau emulator Android.

## Driver GPU

| Driver | Adreno 650 | Catatan |
|---|---|---|
| Bawaan (Qualcomm) | Berjalan | Tanpa tekstur BC native, jadi didekode di CPU |
| Mesa Turnip (diimpor pengguna) | v26.0.0 R8 lulus uji | Vulkan 1.3, tekstur BC native |
| Non-Adreno (Mali, Xclipse) | Belum diuji | Hanya driver bawaan; impor driver khusus Adreno |

Driver impor diuji di proses terpisah dulu. Bila crash, launcher tetap hidup dan memakai driver bawaan.

## Opsi grafis

| Opsi | Di renderer |
|---|---|
| Resolusi internal, rasio 16:10/penuh, batas 30/60 FPS | Ada |
| Kualitas tekstur, anisotropic filtering 2x–16x | Ada |
| FXAA, sharpening adaptif | Ada |
| Bayangan, bloom, partikel | Ada |
| AMD FSR, ambient occlusion, volumetrik, depth of field, motion blur, kualitas cahaya | Belum ada; terkunci di launcher |

Anisotropic filtering dan sharpening baru diuji di lavapipe (renderer perangkat lunak), belum di Pad 6.

## Mengapa game belum bisa dimainkan

`NSUNSC.exe` berisi kode x86-64 untuk Windows. Proyek ini memakai **rekompilasi statis**: kode diterjemahkan ke C sebelum dijalankan, lalu dikompilasi ke ARM64. Tidak ada emulator CPU, interpreter, atau JIT.

| Tahap | Status |
|---|---|
| Terjemahan instruksi x86-64, vtable, jump table, SSE, atomik | Terbukti sama dengan x86-64 asli; diuji di setiap push |
| Startup CRT asli sampai `WinMain` (35.297 fungsi) | Berjalan di Pad 6 |
| Multithreading, file Win32, exception C++/SEH | Berjalan di Pad 6 pada program uji |
| `SteamAPI_Init` di `WinMain` | **Berhenti di sini.** Tidak ada klien Steam untuk Android biasa |
| Direct3D 11 → Vulkan untuk kode game | Belum ada |
| Audio/video CRI (ADX2, Sofdec) | Belum ada |

Proyek ini tidak memalsukan jawaban Steam, karena itu berarti melewati pemeriksaan kepemilikan. Dua jalur yang tersisa:

1. Engine native yang membaca aset dari salinan game milik pengguna dan menulis ulang logikanya (jalur utama).
2. Pustaka Steam resmi untuk Android ARM64, di perangkat yang memang punya klien Steam.

Rincian: [docs/COMPATIBILITY.md](docs/COMPATIBILITY.md), [docs/STEAMWORKS.md](docs/STEAMWORKS.md), [docs/ENGINE.md](docs/ENGINE.md), [tools/recomp/README.md](tools/recomp/README.md).

## Melaporkan hasil

Settings → Diagnostics → **Ekspor paket diagnostik**, lalu lampirkan zip-nya ke issue. Isinya laporan, log, dan info perangkat; tidak ada file game.
