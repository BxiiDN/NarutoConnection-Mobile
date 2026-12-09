# Driver GPU (Qualcomm bawaan & Turnip)

- Driver sistem **tidak pernah diubah**; tidak perlu root.
- Turnip dimuat lewat **libadrenotools** (`adrenotools_open_libvulkan`, mode `ADRENOTOOLS_DRIVER_CUSTOM`) **di dalam proses uji `:gpuprobe`**. Hook adrenotools dipaketkan di `nativeLibraryDir` (APK memakai `useLegacyPackaging = true`).

## Impor

Paket zip format AdrenoTools: `meta.json` (`name`, `vendor`, `driverVersion`, `minApi`, `libraryName`, …) + file `.so`.
Validasi: ELF64 little-endian, `e_machine = AArch64`, `ET_DYN`, ekspor `vk_icdGetInstanceProcAddr`/`vkGetInstanceProcAddr`, `minApi ≤ API perangkat`, dependensi `DT_NEEDED` dikenal, SHA-256 dicatat.

## Uji di proses terpisah

Proses `:gpuprobe` memuat driver, membuat instance & device Vulkan, mencatat properti/fitur/format (termasuk dukungan BC1–BC7 untuk tekstur DDS versi PC), lalu menjalankan beban **sintetis** (fill + copy + clear 256×256, data diverifikasi) dengan timestamp GPU, waktu CPU p50/p95, dan RSS. Jika proses mati tanpa laporan, hasil dicatat sebagai crash (beserta `ApplicationExitInfo`), dan bila driver itu sedang dipilih, pilihan **kembali ke driver bawaan**. Driver hanya bisa dipilih setelah ujinya lulus.

## Kandidat untuk Adreno 650 (a6xx)

| Kandidat | Sumber | Catatan |
|---|---|---|
| Mesa Turnip, rilis stabil | github.com/K11MCH1/AdrenoToolsDrivers/releases | pilih paket berlabel Turnip; a6xx didukung Mesa upstream |
| Mesa Turnip CI | github.com/Weab-chan/freedreno_turnip-CI/releases | lebih baru, risiko regresi lebih tinggi |
| Sumber Mesa | gitlab.freedesktop.org/mesa/mesa | penerbit asli |

**Belum ada rekomendasi.** Rekomendasi harus berasal dari perbandingan pada pertandingan dan pengaturan yang sama di Pad 6 (kesalahan visual, crash, frame time, FPS, RAM). Itu baru mungkin setelah runtime game ada. Hasil uji sintetis ditandai `"synthetic": true` dan tidak dipakai sebagai dasar rekomendasi.
