**Build ini: launcher + runtime engine native ARM64 (Vulkan). BUKAN game STORM CONNECTIONS yang dapat dimainkan.**

Baru sejak build-7 (arm64-v8a, Android 10+):

- **Penampil file game** (Grafis → *Buka penampil file game*): model karakter (`data/spc/*bod1.xfbin`) dan arena
  (`data/stage`) dibaca langsung dari arsip CPK di folder NSConnection Anda dan dirender dengan Vulkan native.
  Pose diam, tanpa animasi atau gameplay. Tekstur hanya dipasang bila hash material cocok dengan tekstur di file
  yang sama (tautan ini belum terverifikasi pada data game; bagian lain tampil abu-abu). **Belum diuji di Pad 6.**

- **Runtime engine** (Grafis → *Jalankan runtime engine*, proses `:engine`): render thread di `ANativeWindow`,
  audio AAudio, kontrol sentuh + gamepad, overlay diagnostik (FPS, frame time p99, CPU, RAM, suhu, GPU),
  governor termal, save otomatis. Mode jelajah dan mode duel generik (konten prosedural engine sendiri,
  bukan karakter atau arena game). Di Pad 6 (driver Qualcomm, 10 Des 2026): 59,6 FPS di 2115×1322 internal.
- **Renderer**: material, cahaya Blinn-Phong + 4 lampu titik, bayangan PCF, partikel, bloom, tonemap ACES, FXAA.
  Uji renderer di Pad 6: LULUS. Opsi bayangan/FXAA/bloom/kepadatan efek kini aktif.
- **Driver**: validator menerima Turnip yang hanya mengekspor HMI; Turnip v26.0.0 R8 lulus uji di Pad 6
  (Vulkan 1.3, tekstur BC native).
- **Parser aset** (hanya verifikasi numerik, tidak ditampilkan): skeleton `nuccChunkClump/Coord` 1.531/1.531,
  animasi `nuccChunkAnm` 30.252/30.252 chunk, format tekstur NUT 6 (A1RGB5) dan 7 (ARGB4444).
- Perbaikan yang ditemukan di Pad 6: layar terputar 90°, ketukan singkat hilang, isi bar HP tak terlihat,
  rintangan menutupi kamera.

Status port kode game (`NSUNSC.exe`), alat di `tools/recomp`, tidak dipaketkan ke APK:
startup CRT sampai WinMain direkompilasi statis dan berjalan di Pad 6 dengan state identik x86
(35.297 fungsi), termasuk multithreading, filesystem Win32, dan exception handling C++/SEH.
Jalur ini **berhenti di `SteamAPI_Init`** di WinMain: tanpa klien Steam di perangkat, game asli keluar,
dan proyek ini tidak memalsukan pemeriksaan lisensi. Detail: `docs/STEAMWORKS.md`, `docs/COMPATIBILITY.md`.

Belum ada: Direct3D 11 → Vulkan untuk kode game, audio CRI ADX2, gameplay STORM CONNECTIONS.
Tombol Main tetap menampilkan *BELUM SIAP* dengan alasannya.

Tidak ada file game, kunci dekripsi, atau kode hasil rekompilasi di dalam APK atau rilis ini.
