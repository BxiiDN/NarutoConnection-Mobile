**Build launcher audit — BUKAN port game yang dapat dimainkan.**

Isi APK (arm64-v8a, Android 10+):
- Launcher landscape 16:10 (Kotlin/Compose) dengan pemilih folder SAF untuk `/storage/emulated/0/NSConnection`.
- Kode native ARM64 (`libnscore.so`) yang membaca file PC asli: audit PE `NSUNSC.exe`, TOC arsip CRI CPK, CRILAYLA, header NUCC/XFBIN.
- Uji driver Vulkan di proses terpisah (`:gpuprobe`), impor Turnip lewat libadrenotools, fallback otomatis ke driver bawaan.
- Editor layout sentuh multitouch, gamepad USB/Bluetooth, remap, uji input; pengelola save dan mods.

Status: game **belum dapat dijalankan**. Kode game (`NSUNSC.exe`) adalah x86-64 Windows + Direct3D; belum ada modul ARM64 hasil rekompilasi statis. Lihat `docs/COMPATIBILITY.md`.

Tidak ada file game komersial di dalam APK atau rilis ini.
