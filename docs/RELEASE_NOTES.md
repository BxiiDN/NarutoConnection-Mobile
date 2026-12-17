**Launcher baru + engine native ARM64. Game STORM CONNECTIONS belum dapat dimainkan.**

Pasang `*-release.apk` untuk pemakaian biasa. `*-debug.apk` untuk pengembang dan dapat dipasang berdampingan. Keduanya khusus arm64-v8a, Android 10+.

Baru:
- Antarmuka baru: Home, Game Files, Graphics, Controls, Saves, Settings.
- Anisotropic filtering dan sharpening nyata di renderer Vulkan (belum diuji di Pad 6).
- Penampil model karakter dan arena dari file game milik Anda (belum diuji di Pad 6).
- Uji recompiler x86-64 → ARM64 berjalan otomatis di CPU ARM64 asli.

Kode game hasil rekompilasi berjalan sampai `WinMain`, lalu berhenti di `SteamAPI_Init` karena tidak ada klien Steam di Android. Pemeriksaan itu tidak dipalsukan.

Tidak ada file game, kunci, atau kode hasil rekompilasi game di rilis ini. Daftar lengkap: `CHANGELOG.md`. Rincian status: `ANDROID_COMPATIBILITY.md`.
