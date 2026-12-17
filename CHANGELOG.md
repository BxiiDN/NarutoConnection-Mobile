# Changelog

Versi mengikuti nomor build CI: `0.2.N` = run ke-N.

## 0.2 (belum dirilis)

Game **belum dapat dimainkan**. Lihat [ANDROID_COMPATIBILITY.md](ANDROID_COMPATIBILITY.md).

### Ditambahkan
- Antarmuka launcher baru: Home, Game Files, Graphics, Controls, Saves, Settings.
- Pengaturan grafis sebagai draf: baru disimpan saat **Apply** ditekan. Preset Performance, Balanced, Quality, Ultra, Custom.
- Renderer: anisotropic filtering 2x–16x dan sharpening adaptif, keduanya masuk uji mandiri renderer.
- Editor tombol sentuh satu layar penuh dengan ukuran sesuai proporsi layar asli.
- Settings → GPU Driver: info driver hasil uji nyata; driver impor diuji otomatis sebelum dipakai.
- Gambar latar Home pilihan sendiri, tersimpan hanya di perangkat.
- CI: APK debug dan rilis, uji launcher dengan tangkapan layar, uji recompiler x86-64 → ARM64 di CPU ARM64 asli.
- Dokumen: `BUILDING.md`, `ANDROID_COMPATIBILITY.md`, `THIRD_PARTY_NOTICES.md`, `CHANGELOG.md`.

### Diubah
- Tata letak tombol sentuh bawaan. Profil yang sudah disimpan tidak berubah, dan tata letak lama tetap ada di `profiles/controls/default_16x10.json`.
- Mods, Driver Manager, Engine, dan Diagnostics pindah ke Settings.
- Menghapus save meminta konfirmasi dan tetap membuat cadangan.

### Dihapus
- Ilustrasi karakter di Home. Penggantinya seni api asli proyek ini.

### Dari cabang `engine-skeleton`
- Runtime engine native (Vulkan, AAudio, sentuh/gamepad, diagnostik, kontrol suhu), mode jelajah dan duel generik.
- Penampil model karakter dan arena dari arsip CPK milik pengguna.
- Recompiler: startup CRT sampai `WinMain`, multithreading, sistem file Win32, exception C++/SEH.

## 0.1 (build-2 sampai build-7)

- Launcher pertama, pemindai folder game, audit PE/CPK/XFBIN native ARM64.
- Uji dan impor driver Turnip lewat libadrenotools.
- Kontrol sentuh, gamepad, save, mods, diagnostik.
- Lapisan aset engine dan renderer Vulkan dasar.
