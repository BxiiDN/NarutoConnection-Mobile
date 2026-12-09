# Protokol uji bertahap (Pad 6)

Jalankan di Pad 6, lalu **Diagnostik → Ekspor paket diagnostik** dan lampirkan zip-nya ke issue/PR.
Uji sintetis dan bukti gameplay dicatat terpisah.

| # | Tahap | Cara | Status build ini |
|---|---|---|---|
| 1 | Pemuatan aset | Folder Game → Scan. Lulus bila CPK valid > 0 dan sampel entri dikenali (NUCC/NUS3/USM/…) | dapat diuji |
| 2 | Eksekusi kode game ARM64 | butuh modul ARM64 | diblokir |
| 3 | Menu | — | diblokir |
| 4 | Pemilihan karakter | — | diblokir |
| 5 | Satu pertandingan lengkap | — | diblokir |
| 6 | Audio | — | diblokir |
| 7 | Kontrol | Kontrol → Uji input (sentuh multitouch, gamepad, analog, remap, getar) | launcher saja |
| 8 | Save/load | Save → impor, aktifkan, cadangan, pulihkan, ekspor | file saja |
| 9 | Mods | Mods → impor, urutan, konflik, mode aman, pulihkan | overlay saja |
| 10 | Background/resume | tekan Home lalu kembali; log mencatat pause/resume | launcher saja |
| 11 | Pertandingan berulang | — | diblokir |
| S1 | Driver bawaan (sintetis) | Driver → Uji di proses terpisah | dapat diuji |
| S2 | Turnip (sintetis) | Driver → Impor → Uji | dapat diuji |

## Uji yang dijalankan di CI (setiap push)

- `tests/host`: parser @UTF/CPK (biasa & ter-mask), CRILAYLA (literal + back-reference), XFBIN, auditor PE (dengan PE Windows nyata bila tersedia), auditor ELF, input acak negatif — semuanya dengan AddressSanitizer + UBSan.
- Job `native-arm64` di runner **aarch64** (ubuntu-24.04-arm): uji parser yang sama berjalan di CPU ARM64 sungguhan, ditambah probe Vulkan terhadap Mesa lavapipe (sintetis). Log: branch `ci-logs-arm64`.
- Build APK arm64-v8a (NDK r27c, 1 job native) dengan pencatatan RAM puncak dan sisa disk (`ci-logs/resource-summary.txt`).
