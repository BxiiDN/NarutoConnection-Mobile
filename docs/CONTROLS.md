# Kontrol

## Pemetaan aksi (diverifikasi dari panduan publik)

| Aksi | Xbox | PlayStation | Keyboard PC | Status |
|---|---|---|---|---|
| Serangan jarak dekat | B | ○ | J | 2+ sumber |
| Lompat | A | × | Space | 2+ sumber |
| Ninjutsu (tahan = isi chakra) | Y | △ | I | 2+ sumber |
| Shuriken | X | □ | L | 2+ sumber |
| Support 1 | LB | L1 | U | 2+ sumber |
| Support 2 | RB | R1 | O | 2+ sumber |
| Substitution Jutsu | LT | L2 | H | 2+ sumber |
| Guard | RT | R2 | K | 2+ sumber |
| Ganti leader kiri/kanan | Stik kanan ←/→ | Stik kanan | Q / E | 2+ sumber |
| Item ninja (palet) | D-pad | D-pad | 1–4 | arah per slot belum dipastikan |
| Awakening | R3 | R3 | G | 1 sumber |
| Ultimate Jutsu | Y + B | △ + ○ | I + J | 1 sumber (kombinasi) |
| Counter | RT + X | R2 + □ | — | 1 sumber (kombinasi) |
| Lempar | RT + Y | R2 + △ | — | 1 sumber (kombinasi) |

Sumber: panduan kontrol GameSkinny, Outsider Gaming, dan Magic Game World untuk STORM CONNECTIONS. Pemetaan belum dibaca dari file konfigurasi game; aksi bertanda "1 sumber" ditandai *belum terverifikasi* di aplikasi.

## Layout sentuh

- Editor: Controls → Touch Layout: ketuk tombol untuk memilih, seret untuk memindah. Slider di bawah mengatur ukuran dan transparansi (semua tombol bila tidak ada yang dipilih). **More** membuka panel ukuran, transparansi, area sentuh, sensitivitas & deadzone (stik), pemetaan, tampil/sembunyi.
- **Try Layout** (multitouch): setiap jari terikat ke tombol pertama yang disentuh, jadi stik + beberapa tombol bisa ditekan bersamaan.
- Area atas 20 % dicadangkan untuk bar HP/chakra/Storm dan timer; editor memberi peringatan bila tombol masuk area itu atau saling tumpuk.
- Profil: simpan, duplikat, hapus, reset bawaan, impor/ekspor JSON (`format: nsc-touch-layout`).

Profil siap pakai di `profiles/controls/`: `default_16x10.json`, `large_buttons.json`, `left_handed.json`.

## Gamepad

USB dan Bluetooth dideteksi lewat `InputManager` (tersambung/terputus/tersambung ulang otomatis). Tersedia uji tombol & analog, remap per aksi (tekan **Ubah** lalu tombol gamepad), uji getar bila didukung, dan pergantian otomatis overlay sentuh ↔ gamepad.
Pencarian Bluetooth memakai izin `BLUETOOTH_SCAN`/`BLUETOOTH_CONNECT` (Android 12+); pairing memakai dialog sistem.
