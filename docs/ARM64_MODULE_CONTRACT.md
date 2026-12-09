# Kontrak modul game ARM64

Launcher hanya menyatakan game **siap** bila semua ini terpenuhi:

1. File `files/prepared/arm64/libnsc_game.so` ada.
2. ELF64 LE, `e_machine = AArch64 (183)`, `ET_DYN`, punya `.dynsym`.
3. Mengekspor: `nsc_abi_version`, `nsc_game_main`, `nsc_game_shutdown`.
4. `files/prepared/arm64/manifest.json`:
   ```json
   { "nscAbi": 1, "exeSha256": "<SHA-256 NSUNSC.exe yang dipindai>", "abi": "arm64-v8a" }
   ```
5. `exeSha256` sama dengan hash `NSUNSC.exe` di folder NSConnection.
6. Scan menemukan arsip CPK yang valid.

Saat ini tidak ada modul yang memenuhi kontrak ini, dan build launcher belum memiliki host runtime untuk memanggil `nsc_game_main`. Karena itu tombol **Main/Lanjutkan** menampilkan daftar alasan, bukan memulai apa pun.
