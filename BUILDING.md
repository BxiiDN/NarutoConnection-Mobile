# Membangun dari kode sumber

## Cara termudah: GitHub Actions (tanpa komputer)

Setiap push ke `main` dan setiap pull request dibangun otomatis oleh `.github/workflows/android.yml`. Untuk menjalankannya sendiri: tab **Actions** → **Build APK** → **Run workflow**.

Hasilnya ada di bagian **Artifacts** pada halaman run:

| Artifact | Isi |
|---|---|
| `NarutoConnection-release-apk` | APK rilis arm64-v8a + `SHA256SUMS.txt` |
| `NarutoConnection-debug-apk` | APK debug (ID aplikasi berakhiran `.debug`, dapat dipasang berdampingan) |
| `launcher-screenshots` | Tangkapan setiap layar launcher, dirender di CI |
| `recomp-bundle`, `recomp-arm64-log` | Bukti uji rekompilasi statis x86-64 → ARM64 |
| `arm64-native-test-logs`, `build-logs` | Log uji dan build |

Branch [`ci-preview`](https://github.com/BxiiDN/NarutoConnection-Mobile/tree/ci-preview) selalu berisi APK dan tangkapan layar dari run terakhir, tanpa perlu membuka zip. Push ke `main` juga menerbitkan pre-release `build-N` di halaman **Releases**.

## Job CI

| Job | Mesin | Yang dibuktikan |
|---|---|---|
| `recomp-x64` | x86-64 | Program uji Windows x86-64 milik proyek direkompilasi ke C; hasilnya sama dengan byte aslinya |
| `recomp-arm64` | CPU ARM64 asli | C yang sama dikompilasi ke ARM64 dan memberi keluaran yang sama |
| `native-arm64` | CPU ARM64 asli | Parser aset (ASan/UBSan), engine, uji renderer Vulkan di Mesa lavapipe |
| `build` | x86-64 | Uji host, APK debug + rilis, uji launcher, pemeriksaan isi APK |

## Lokal (opsional)

Kebutuhan: JDK 17, Gradle 8.14.3, Android SDK 35, NDK 27.2.12479018, CMake 3.22.1, Python 3.

```bash
git clone --recursive https://github.com/BxiiDN/NarutoConnection-Mobile
cd NarutoConnection-Mobile
gradle assembleDebug assembleRelease   # app/build/outputs/apk/{debug,release}/
gradle testDebugUnitTest               # uji launcher + app/build/screenshots/
```

Lupa `--recursive`? Jalankan `git submodule update --init --recursive`. Tanpa submodule, dukungan driver Turnip tidak ikut terbangun.

Uji native di PC (butuh header Vulkan, `glslc`, dan driver Vulkan apa pun; `test_renderer` dilewati bila tidak ada):

```bash
python3 tests/host/make_fixtures.py /tmp/fx
cmake -S tests/host -B /tmp/hb && cmake --build /tmp/hb -j2
/tmp/hb/test_nscore /tmp/fx && /tmp/hb/test_engine_asset && /tmp/hb/test_runtime && /tmp/hb/test_game
/tmp/hb/test_renderer /tmp/pcache.bin
```

Uji recompiler (butuh clang, lld, LLVM, `pip install capstone pefile`):

```bash
tools/recomp/ci/make_bundle.sh /tmp/bundle
```

## Tanda tangan APK

`signing/public-release.jks` adalah kunci **publik** proyek agar build siapa pun bisa saling menimpa saat pembaruan. Kunci ini tidak membuktikan siapa pembuat APK. Untuk kunci sendiri, isi variabel `NSC_KEYSTORE`, `NSC_KEYSTORE_PASSWORD`, `NSC_KEY_ALIAS`, dan `NSC_KEY_PASSWORD`.

## Yang tidak boleh di-commit

File game, kunci dekripsi, dan C hasil rekompilasi `NSUNSC.exe` (turunan kode game). `.gitignore` sudah menutup folder keluarannya.
