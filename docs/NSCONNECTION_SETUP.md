# Menempatkan file game di folder NSConnection

Gunakan **salinan instalasi Steam milik Anda sendiri**. APK dan repositori ini tidak berisi file game.

## 1. Salin dari PC

Di PC (Steam), buka: Steam → Library → klik kanan *NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS* → Manage → **Browse local files**. Salin **seluruh isi** folder tersebut.

## 2. Struktur di tablet

```
/storage/emulated/0/NSConnection/
├── NSUNSC.exe              ← wajib (diaudit, di-hash, tidak dijalankan)
├── steam_api64.dll         ← diperiksa keberadaannya
├── data_win32/             ← wajib: arsip *.cpk (data game)
│   └── *.cpk
└── (file & folder lain dari instalasi Steam, biarkan apa adanya)
```

Folder lain (mis. `moddingapi/`, `d3dcompiler_47.dll` hasil mod) akan terdeteksi dan dilaporkan sebagai kode Windows yang tidak dapat berjalan.

Ruang: instalasi PC ±30 GB. Pastikan penyimpanan Pad 6 cukup.

## 3. Beri izin di launcher

1. Buka **NarutoConnection** → **Folder Game** → **Pilih folder NSConnection**.
2. Di pemilih folder Android, masuk ke `NSConnection` lalu tekan **Gunakan folder ini** → **Izinkan**.
3. Izin baca disimpan permanen (persistable URI permission). Launcher tidak pernah menulis ke folder ini.
4. Scan otomatis berjalan. **Scan ulang** untuk cepat; **Scan penuh** juga menghitung SHA-256 semua `.cpk/.exe/.dll` (lama untuk ±30 GB).

## 4. Di mana launcher menyimpan datanya

Semua di penyimpanan privat aplikasi (`/data/user/0/com.bxiidn.narutoconnection/files/`):

| Folder | Isi |
|---|---|
| `prepared/` | hasil persiapan, `vfs_overlay.json`, `arm64/` (tempat modul ARM64 bila kelak ada) |
| `config/` | layout kontrol, peta gamepad |
| `saves/` | profil save + `_backup/` |
| `mods/` | paket mod yang diekstrak + cadangan status |
| `drivers/` | driver Turnip yang diimpor |
| `reports/`, `logs/` | laporan scan, uji driver, log |
| cache `nsc/shader` | cache shader (kosong sampai renderer ada) |

## 5. Save dari PC

Salin isi `<Steam>\userdata\<id>\1020790\remote\` ke tablet, lalu **Save → Pilih folder 'remote'**. Save masuk ke profil baru dan tidak langsung aktif.
