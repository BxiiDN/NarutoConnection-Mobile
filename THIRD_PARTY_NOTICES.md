# Pemberitahuan pihak ketiga

Kode proyek ini berlisensi MIT (lihat [LICENSE](LICENSE)). Komponen di bawah tetap memakai lisensi pembuatnya.

## Ikut di dalam APK

| Komponen | Lisensi | Pemakaian |
|---|---|---|
| [libadrenotools](https://github.com/bylaws/libadrenotools) (submodule `external/libadrenotools`) | BSD-2-Clause | Memuat driver Vulkan pilihan pengguna; dikompilasi ke `libnscvkprobe.so` dan `lib*_hook.so` |
| [linkernsbypass](https://github.com/bylaws/liblinkernsbypass) (submodule libadrenotools) | BSD-2-Clause | Dependensi libadrenotools |
| AndroidX, Jetpack Compose, Material 3 | Apache-2.0 | Antarmuka launcher |
| Kotlin, kotlinx.coroutines | Apache-2.0 | Bahasa dan konkurensi |
| LLVM libc++ (dari Android NDK) | Apache-2.0 dengan pengecualian LLVM | Pustaka C++ statis |

## Hanya untuk build dan pengujian

| Komponen | Lisensi |
|---|---|
| Vulkan headers, glslc/shaderc (Android NDK) | Apache-2.0 |
| Mesa lavapipe (uji renderer di CI) | MIT |
| Capstone (disassembler untuk `x64recomp.py`) | BSD-3-Clause |
| pefile | MIT |
| JUnit 4 | EPL-1.0 |
| Robolectric | MIT |
| Roborazzi, AndroidX Test | Apache-2.0 |

## Driver yang diimpor pengguna

Mesa Turnip (MIT) dan driver lain **tidak** disertakan. Pengguna mengimpor paketnya sendiri.

## Game, merek, dan gambar

- NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS beserta aset, karakter, dan mereknya milik pemegang hak masing-masing. Proyek penggemar ini tidak berafiliasi dengan mereka. Nama game dipakai hanya untuk menjelaskan kompatibilitas.
- Repositori dan APK tidak berisi file game, kunci dekripsi, atau kode hasil rekompilasi dari game.
- Format CRI (@UTF, CPK, CRILAYLA) dan NUCC/XFBIN diimplementasikan sendiri. Tidak ada kode CRI SDK, CyberConnect2, atau Bandai Namco.
- Latar launcher dan ikon antarmuka adalah karya asli proyek ini, digambar lewat kode (`ui/components/Backdrop.kt`, `Icons.kt`).
- **Ikon aplikasi** (`mipmap-*/ic_launcher*`) disediakan pemilik repositori dan menampilkan karakter dari seri aslinya. Ikon ini **tidak** tercakup lisensi MIT. Ganti ikonnya sebelum menyebarkan fork.

## Teks lisensi libadrenotools dan linkernsbypass

```
BSD 2-Clause License

Copyright (c) 2021, Billy Laws

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```
