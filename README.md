# NarutoConnection Mobile

Launcher Android native ARM64 untuk proyek port **NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS** (PC) ke **Xiaomi Pad 6 (pipa, Snapdragon 870, Adreno 650)**.

> **Status jujur:** game **belum dapat dimainkan**. Kode game `NSUNSC.exe` adalah x86-64 Windows + Direct3D, dan belum ada modul ARM64 hasil rekompilasi statis. Launcher tidak akan pernah menyatakan game siap hanya karena executable ditemukan. Rinciannya ada di [`docs/COMPATIBILITY.md`](docs/COMPATIBILITY.md).

Tanpa emulator CPU, interpreter x86, JIT, Wine/Winlator/GameHub, Box64/FEX, QEMU, VM, streaming, atau remote PC. Gratis, tanpa login, iklan, langganan, atau root.

## Yang sudah ada di APK

| Bagian | Isi |
|---|---|
| Folder game | Pemilih folder Android (SAF) untuk `/storage/emulated/0/NSConnection`, izin persisten, scan rekursif dengan progres, scan ulang, scan penuh SHA-256 |
| Audit native ARM64 (`libnscore.so`) | PE `NSUNSC.exe` (arsitektur, versi, impor, section/entropi, TLS, penanda DRM `.bind`), penanda middleware, TOC arsip CRI CPK (+tabel ter-mask), CRILAYLA, header NUCC/XFBIN, uji pemuatan aset per tipe |
| Kesiapan | Wajib modul `libnsc_game.so` ARM64 yang cocok dengan hash EXE ([kontrak](docs/ARM64_MODULE_CONTRACT.md)); Main/Lanjutkan menampilkan alasan yang spesifik |
| Grafis | Profil Hemat/Seimbang/Kualitas dan semua opsi yang diminta, **terkunci dengan alasan** sampai renderer game ada |
| Driver | Uji Vulkan di proses terpisah `:gpuprobe`, impor Turnip via libadrenotools, validasi ELF/ABI/minApi/simbol ICD, fallback otomatis ke driver Qualcomm |
| Kontrol | Layout sentuh arena 16:10 multitouch + editor (geser, ukuran, transparansi, area sentuh, sensitivitas, deadzone, pemetaan, kombinasi), profil, impor/ekspor; gamepad USB/Bluetooth, pencarian & pairing BT, remap, uji tombol/analog, getar, pergantian otomatis |
| Save | Profil save, impor save PC/komunitas ke profil baru (cek struktur), cadangan otomatis, pulihkan, ekspor |
| Mods | Impor `.nsc/.ensc/.zip`, aktif/nonaktif, urutan, konflik, mode aman, pulihkan status, overlay aset virtual; mod DLL/ModdingAPI dinonaktifkan |
| Penampil file game | Model karakter dan arena dari arsip CPK milik Anda, dirender native (Vulkan), pose diam; tekstur hanya bila hash material cocok (belum terverifikasi) |
| Diagnostik | Tahap uji 1–11 + uji sintetis terpisah, info perangkat, ekspor paket diagnostik |

## Unduh

APK ada di **Releases** (pre-release `build-N`) dan di artefak GitHub Actions. Tidak ada file game di dalamnya.

## Penempatan file

Lihat [`docs/NSCONNECTION_SETUP.md`](docs/NSCONNECTION_SETUP.md).

## Build

Dibangun otomatis oleh GitHub Actions (`.github/workflows/android.yml`) setiap push ke `main`: uji host parser (ASan/UBSan) → APK arm64-v8a → rilis. Log build, RAM puncak, dan sisa disk tersimpan di branch `ci-logs`.

Lokal (opsional): `tools/build.sh [jobs]` atau `tools/build.ps1 -Jobs 1`. Default 1 job native untuk laptop RAM 8 GB; naikkan setelah melihat `resources.log`.

Struktur:

```
app/src/main/cpp/nscore/     parser native (PE, ELF, @UTF/CPK, CRILAYLA, XFBIN, probe aset)
app/src/main/cpp/vkprobe/    probe driver Vulkan (sistem / libadrenotools)
app/src/main/java/...        launcher Kotlin + Compose
external/libadrenotools      submodule (BSD-2-Clause)
tests/host/                  uji host + pembuat fixture sintetis
profiles/controls/           profil layout sentuh siap impor
docs/                        kompatibilitas, setup, kontrol, driver, protokol uji
```

## Dokumen

- [Laporan kompatibilitas](docs/COMPATIBILITY.md)
- [Kontrol](docs/CONTROLS.md) · [Driver](docs/DRIVERS.md) · [Protokol uji](docs/TESTING.md)
- [Pihak ketiga](THIRD_PARTY.md)

## Lisensi

Kode launcher: MIT. Game dan seluruh asetnya milik pemegang hak masing-masing dan tidak disertakan.
