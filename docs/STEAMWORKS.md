# Steamworks: dependensi API, autentikasi lisensi, dan DRM (NSUNSC.exe)

## Ringkasan klasifikasi (audit 9 Des 2026)

| Lapisan | Ada di build ini? | Bukti | Konsekuensi untuk port |
|---|---|---|---|
| **DRM pembungkus** (SteamStub/`.bind`, packer) | **Tidak** | tidak ada section `.bind`; entropi `.text` 6,44 (kode biasa); entry point langsung ke CRT MSVC (`0x1414426CC`) | Kode dapat dianalisis statis tanpa membuka proteksi apa pun |
| **Autentikasi lisensi** (kepemilikan + sesi) | **Ya** | `WinMain 0x1406110d0`: `SteamAPI_RestartAppIfNecessary(1020790)` lalu `SteamAPI_Init()`; gagal → `MessageBoxW("Could not initialize Steam.")`, `return 0` | Kode game asli tidak melewati WinMain tanpa klien Steam yang sah. **Tidak dipalsukan.** |
| **Dependensi API** (layanan) | **Ya** | 12 impor `steam_api64.dll`, 10 antarmuka (tabel di bawah); callback dipompa per frame di `0x14129b9a4` | Fitur online/cloud/achievement butuh Steam; logika permainan lokal tidak memanggil Steam secara langsung |
| Enkripsi aset CPK | Ya (obfuscation file) | callback `0x14136a140` didaftarkan lewat `criFsLoader_SetInplaceDecryptionCbFunc`; keystream xorshift-128 | Bukan pemeriksaan lisensi. Mesin native membaca kunci dari `NSUNSC.exe` milik pengguna saat runtime; kunci tidak disimpan di repo |

## Solusi kompatibilitas yang sah (tanpa memalsukan lisensi)

1. **Mesin native (jalur utama proyek)**: tidak menjalankan kode NSUNSC.exe sama sekali, jadi tidak ada `SteamAPI_Init`
   yang perlu dijawab. Mesin hanya membaca file milik pengguna. Fitur online tidak tersedia.
2. **Jembatan ke klien Steam asli** (untuk jalur rekompilasi): helper Windows di PC pengguna memuat
   `steam_api64.dll` resmi dan menjawab panggilan API dari tablet lewat jaringan lokal. Kepemilikan tetap
   diverifikasi Steam. Belum diimplementasikan; butuh keputusan pemilik (PC harus menyala, latensi).
3. **Izin pemegang hak** (build tanpa Steam dari penerbit). Di luar kendali proyek.

### Riset 10 Des 2026: Steamworks Android ARM64 dan Steam Frame

Keputusan pemilik: **tidak ada Steam Bridge** ke PC (opsi 2 di atas dibatalkan). Temuan:

- Steamworks SDK **1.63+** menyertakan `libsteam_api.so` resmi untuk **Android ARM64** dan Linux ARM64
  ([dokumen Valve](https://partner.steamgames.com/doc/steamhardware/steamframe/engines/custom),
  [GamingOnLinux](https://www.gamingonlinux.com/2025/11/steamworks-sdk-adds-support-for-linux-arm-and-android-and-it-seems-we-know-the-first-android-game-on-steam)).
  Target yang didokumentasikan adalah APK yang dipasang lewat depot Android dan dijalankan oleh **Lepton** (kontainer
  Android) di **Steam Frame**, yang memiliki klien Steam ARM64 sendiri
  ([apk_upload](https://partner.steamgames.com/doc/steamhardware/steamframe/apk_upload)).
- Valve tidak mendokumentasikan cara `SteamAPI_Init` dari Android bekerja tanpa klien Steam di perangkat yang sama,
  dan tidak ada klien Steam untuk Android biasa. Klien Linux ARM64 resmi hanya untuk Steam Frame; Valve menyatakan
  Steam Linux tidak mendukung perangkat Arm lain.
- Metode autentikasi Steamworks (session ticket, encrypted app ticket, Web API `CheckAppOwnership`, OpenID) semuanya
  berangkat dari klien Steam yang login, atau dari server penerbit dengan kunci Web API penerbit. Tidak satu pun bisa
  dipakai aplikasi pihak ketiga di Pad 6 tanpa klien Steam.

**Kesimpulan untuk Pad 6**: belum ada autentikasi resmi yang berjalan mandiri di Android biasa. Jalur sah yang tersisa:

1. **Adaptor ke `libsteam_api.so` resmi Android ARM64** (rencana): impor `steam_api64.dll` dari kode hasil rekompilasi
   diteruskan, dengan konversi ABI Windows x64 → AArch64, ke pustaka Valve yang asli. Bila tidak ada klien Steam,
   `SteamAPI_Init` dari pustaka resmi itu mengembalikan gagal dan game berhenti di WinMain, persis seperti di Windows
   tanpa Steam. Di perangkat yang punya klien Steam (Steam Frame/Lepton), pengecekan kepemilikan dilakukan Steam
   sendiri. Pustaka SDK harus diunduh pengguna dari akun Steamworks-nya; tidak disertakan di repo.
2. **Build atau izin dari pemegang hak**: di luar kendali proyek.

Sampai salah satunya ada, kode game hasil rekompilasi tidak melewati WinMain. Komponen di belakang WinMain
(Win32, CRI, D3D11) dikembangkan dan diuji terpisah, per fungsi, terhadap referensi x86, tanpa menjalankan alur game
yang melompati pemeriksaan lisensi.

Yang **ditolak**: `steam_api64` pengganti yang melapor sukses tanpa Steam, emulator Steam, atau tiket palsu.

---

# Peta dependensi Steamworks: NSUNSC.exe

Build yang dianalisis: `NSUNSC.exe` dengan sha256 `cecf0405…b20d1e`, AppID `1020790` (`0xF9376`, konstanta di `0x14061110d`).
Semua alamat di bawah ini adalah VA di image tersebut. Data diambil dari analisis statis tabel impor dan call site. Belum
ada satu pun fungsi Steam yang diimplementasikan. Setiap panggilan ke `steam_api64.dll` dari kode hasil
rekompilasi berhenti dengan trap yang mencantumkan nama impor dan alamat pemanggilnya.

## Impor langsung (`steam_api64.dll`, 12 fungsi)

| Impor | Call site | Kategori |
|---|---:|---|
| `SteamAPI_RestartAppIfNecessary` | 2 (WinMain `0x140611112`, `0x14117206b`) | **kepemilikan / peluncuran** |
| `SteamAPI_Init` | 2 (WinMain `0x140611130`, `0x14117205f`) | **autentikasi / sesi** |
| `SteamAPI_Shutdown` | 2 (WinMain `0x1406111d0`, `0x141172065`) | sesi |
| `SteamAPI_GetHSteamUser` | 10 | sesi (pengambil antarmuka) |
| `SteamInternal_ContextInit` | 308 | **pengambil antarmuka**, dipanggil juga dari initializer statis |
| `SteamInternal_FindOrCreateUserInterface` | 11 | pengambil antarmuka (lihat tabel versi) |
| `SteamAPI_RegisterCallback` / `UnregisterCallback` | 18 / 54 | **callback** |
| `SteamAPI_RegisterCallResult` / `UnregisterCallResult` | 14 / 30 | **callback** (hasil panggilan asinkron) |
| `SteamAPI_RunCallbacks` | 2 (`nuccSys::CheckSystemCallback` `0x14129b9a4`) | callback (pompa per frame) |
| `SteamGameServer_RunCallbacks` | 2 (`0x14129b9aa`) | callback (server game) |

## Antarmuka yang diminta (string versi di `.rdata` + call site `FindOrCreateUserInterface`)

| Antarmuka | Call site | Kategori | Fungsi untuk game |
|---|---|---|---|
| `SteamUser023` | `0x1408499d8` | **autentikasi** | SteamID, tiket sesi/auth untuk online |
| `STEAMAPPS_INTERFACE_VERSION008` | `0x1408499a8` | **kepemilikan** | langganan/DLC, bahasa game |
| `STEAMREMOTESTORAGE_INTERFACE_VERSION016` | `0x1410e2788` | **penyimpanan** | Steam Cloud (`ccNetOnlineStorage`) |
| `STEAMUSERSTATS_INTERFACE_VERSION012` | `0x1410ca368` | opsional | achievement, statistik, leaderboard |
| `SteamFriends017` | `0x140840ff8` | opsional | nama persona, overlay, rich presence |
| `SteamMatchMaking009` | (string ada di `.rdata`) | opsional (online) | lobi |
| `SteamNetworking006` | `0x1410b1ed8` | opsional (online) | P2P |
| `SteamUtils010` | (string ada di `.rdata`) | opsional | AppID, notifikasi overlay |
| `SteamInput006` | `0x140b2d5a8` | opsional | input controller lewat Steam |
| `STEAMVIDEO_INTERFACE_V002` | `0x141138198` | opsional | video Steam |

## Gerbang di WinMain (`0x1406110d0`)

```
SteamAPI_RestartAppIfNecessary(1020790) == true  ->  log "SteamAPI_RestartAppIfNecessary failed", return 0  (game keluar)
SteamAPI_Init() == false                         ->  log "SteamAPI_Init failed",
                                                     MessageBoxW("Could not initialize Steam.", "SYSTEM ERROR"), return 0
lalu: LoadStringW x2 -> 0x1413f1830(0x140610b60) -> 0x140ae3ba0 -> SteamAPI_Shutdown
```

Kedua cabang gagal mengakhiri game. Tanpa jawaban Steam yang sah, jalur inisialisasi asli tidak bisa melewati WinMain.

## Dampak terhadap startup yang sudah dijalankan

`SteamInternal_ContextInit` dipanggil dari initializer C++ statis (`__xc`), jauh sebelum WinMain. Fungsi ini
menyimpan penghitung dan pointer antarmuka ke struktur konteks milik game (memori `.data` game). Isi struktur itu
bergantung pada implementasi `steam_api64.dll` asli, yang tidak dimiliki dan tidak disertakan proyek ini. Karena
itu panggilan ini dihitung sebagai **hambatan**, bukan sesuatu yang boleh ditebak.

## Keputusan yang diperlukan (belum diambil, tidak ada yang dibuat "selalu berhasil")

1. **Kepemilikan dan peluncuran (`RestartAppIfNecessary`, `ISteamApps`)**
   - A. *Steam asli lewat jaringan*: klien Steam di PC milik pengguna menjawab lewat jembatan IPC. Kepemilikan
     tetap diverifikasi Steam. Dampaknya: PC harus menyala dan login, perlu latensi jaringan, dan protokol IPC
     Steam tidak terdokumentasi.
   - B. *Bukti kepemilikan offline yang diekspor dari Steam*: misalnya berkas tiket aplikasi terenkripsi Steam
     dari PC pengguna, diverifikasi dengan kunci publik Steam. Dampaknya perlu riset format tiket. Tanpa
     verifikasi kriptografis yang nyata, opsi ini sama dengan "selalu berhasil" dan **ditolak**.
   - C. *Jalur yang tidak memerlukan Steam*: game berhenti di gerbang ini. Status "Runtime game belum terpasang"
     tetap dipertahankan.
   - **Rekomendasi saat ini: C**, sambil melanjutkan subsistem yang tidak bergantung pada Steam. Opsi A atau B
     dibuka hanya jika ada keputusan eksplisit dari pemilik proyek.
2. **Autentikasi (`SteamAPI_Init`, `ISteamUser`)**: mengikuti keputusan nomor 1. Sesi lokal tanpa Steam
   berarti fitur online (lobi, P2P, leaderboard) tidak tersedia. Fitur itu tidak dipalsukan.
3. **Callback**: ini mekanisme lokal (daftar objek `CCallbackBase` beserta `RunCallbacks`), sehingga bisa
   diimplementasikan nyata tanpa Steam. Panggilan registrasi menyimpan objek, dan `RunCallbacks` hanya
   mengirim event yang benar-benar terjadi. Tanpa sesi Steam tidak ada event yang dikirim. Ini **bukan** sukses
   palsu, karena game menerima "tidak ada event", sama seperti saat Steam tidak mengirim apa pun.
4. **Penyimpanan (`ISteamRemoteStorage`)**: save lokal Android di folder game (`ccNetOnlineStorage` memakai
   Steam Cloud). Pilihannya: (a) `ISteamRemoteStorage` dengan `IsCloudEnabledForAccount=false`, sehingga game
   memakai jalur save lokalnya sendiri jika ada; atau (b) penyimpanan berkas lokal lewat antarmuka cloud.
   Pilihan (b) mengubah semantik sinkronisasi. Yang perlu diputuskan: apakah save pengguna dari PC diimpor
   satu kali.
5. **Opsional (`UserStats`, `Friends`, `MatchMaking`, `Networking`, `Utils`, `Input`, `Video`)**: dilaporkan
   sebagai "tidak tersedia" dengan nilai kembali yang memang didefinisikan Steamworks untuk kondisi offline,
   misalnya pointer antarmuka NULL bila game memeriksanya. Fitur ini baru dimodelkan setelah dibuktikan
   bahwa game menangani nilai tersebut, lewat jalur kode yang diuji.

## Subsistem yang tidak bergantung pada Steam dan sudah berjalan

- CRT startup sampai `__xi` beserta sebagian `__xc`, dari loader TLS callback sampai initializer statis C++
  (lihat `tools/native_poc/README.md`, bagian "Startup CRT asli").
- Pipeline aset CPK, RNG, dan hash.
