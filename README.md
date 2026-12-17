# NarutoConnection Mobile

Launcher Android native ARM64 untuk proyek port **NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS** (PC) ke **Xiaomi Pad 6 (pipa, Snapdragon 870, Adreno 650)**.

> **Status jujur:** game **belum dapat dimainkan**. Kode game `NSUNSC.exe` adalah x86-64 Windows + Direct3D, dan belum ada modul ARM64 hasil rekompilasi statis. Launcher tidak akan pernah menyatakan game siap hanya karena executable ditemukan. Rinciannya ada di [`docs/COMPATIBILITY.md`](docs/COMPATIBILITY.md).

Tanpa emulator CPU, interpreter x86, JIT, Wine/Winlator/GameHub, Box64/FEX, QEMU, VM, streaming, atau remote PC. Gratis, tanpa login, iklan, langganan, atau root.

## Yang ada di APK

| Layar | Fungsi |
|---|---|
| Home | Status nyata, Play, ringkasan versi game, resolusi, preset, driver. Gambar latar bisa diganti dari galeri |
| Game Files | Pilih folder game (tanpa root), verifikasi EXE dan arsip CPK, verifikasi penuh SHA-256. Folder game hanya dibaca |
| Graphics | Preset dan semua opsi yang benar-benar ada di renderer Vulkan. Yang belum ada ditandai gembok |
| Controls | Editor tombol sentuh multitouch, gamepad USB/Bluetooth, remap, uji input |
| Saves | Slot save, impor/ekspor save PC, cadangan, pulihkan |
| Settings | Driver GPU bawaan atau Turnip, engine dan penampil file game, mods, diagnostik, tampilan |

Di balik layar:

- `libnscore.so`: pembaca PE, ELF, CPK, CRILAYLA, XFBIN, tekstur, dan mesh, ditulis sendiri untuk ARM64.
- `libnscvkprobe.so`: engine dan renderer Vulkan, audio, input, penampil file game.
- `tools/recomp`: recompiler statis x86-64 → C → ARM64. Hanya alat pengembang; hasilnya tidak masuk APK.

## Unduh

APK rilis dan debug (arm64-v8a) ada di **Releases** dan di artefak GitHub Actions. Tidak ada file game di dalamnya.

## Penempatan file

Lihat [`docs/NSCONNECTION_SETUP.md`](docs/NSCONNECTION_SETUP.md).

## Build

GitHub Actions membangun dan menguji setiap push dan pull request. Cara lengkap: [BUILDING.md](BUILDING.md).

Struktur:

```
app/src/main/cpp/nscore/     parser native (PE, ELF, @UTF/CPK, CRILAYLA, XFBIN, probe aset)
app/src/main/cpp/vkprobe/    probe driver Vulkan (sistem / libadrenotools)
app/src/main/java/...        launcher Kotlin + Compose
external/libadrenotools      submodule (BSD-2-Clause)
tests/host/                  uji host + pembuat fixture sintetis
profiles/controls/           profil layout sentuh siap impor
tools/recomp/                recompiler statis x86-64 → C → ARM64 + uji pembanding
docs/                        kompatibilitas, setup, kontrol, driver, protokol uji
```

## Dokumen

- [Kompatibilitas Android](ANDROID_COMPATIBILITY.md) · [Build](BUILDING.md) · [Perubahan](CHANGELOG.md) · [Pihak ketiga](THIRD_PARTY_NOTICES.md)
- [Laporan teknis game](docs/COMPATIBILITY.md) · [Engine](docs/ENGINE.md) · [Steam](docs/STEAMWORKS.md) · [Recompiler](tools/recomp/README.md)
- [Kontrol](docs/CONTROLS.md) · [Driver](docs/DRIVERS.md) · [Protokol uji](docs/TESTING.md)

## Lisensi

Kode launcher: MIT. Game dan seluruh asetnya milik pemegang hak masing-masing dan tidak disertakan.
