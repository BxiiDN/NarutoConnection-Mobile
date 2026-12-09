**Build 6: lapisan aset mesin native + renderer Vulkan (uji mandiri). BUKAN game yang dapat dimainkan.**

Baru di build ini (arm64-v8a, Android 10+):
- **Lapisan aset mesin native** (`libnscore.so`): membuka arsip CPK asli di tempat (SAF, tanpa salinan), dekripsi
  entri dengan kunci yang dibaca dari `NSUNSC.exe` milik pengguna saat runtime, CRILAYLA, kontainer XFBIN/NUCC,
  tekstur NTP3, dan mesh NDP3/NUD. Scan kini menjalankan verifikasi sampel ini di perangkat (`engineAssets`).
  Di host pada instalasi asli: 8.585/8.585 entri `dataRegion.cpk` valid, 6.572/6.572 XFBIN stage/karakter terurai,
  70.210/70.210 mesh lolos validasi struktur.
- **Renderer Vulkan native** (`libnscvkprobe.so`, proses `:gpuprobe`): driver Qualcomm bawaan atau Turnip
  (libadrenotools), target internal dengan render scale, viewport 16:10, tekstur BC native atau dekode CPU,
  batas FPS 30/60, cache pipeline per driver. Grafis → *Uji renderer* menjalankan uji mandiri dengan konten
  prosedural. Lulus di lavapipe (x86-64 dan aarch64 CI). **Belum diuji di Pad 6.**
- Pengaturan grafis render scale, batas FPS, kualitas tekstur, rasio 16:10, dan cache shader kini disimpan dan
  dipakai renderer. Opsi lain tetap terkunci.

Belum ada: skeleton, material, animasi, kamera, collision, logika pertarungan, audio. Game **belum dapat
dijalankan**. Kode game asli berhenti di gerbang Steam pada WinMain (lihat `docs/STEAMWORKS.md`).
Detail: `docs/ENGINE.md`, `docs/COMPATIBILITY.md`.

Tidak ada file game, kunci dekripsi, atau kode hasil rekompilasi di dalam APK atau rilis ini.
