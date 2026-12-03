# MelaliProject — PS3 HEN Overclock & FPS Stabilizer (`.pkg`)

**MelaliProject** (`MLOC00001`) adalah aplikasi Homebrew PS3 HEN berdesain **Dark Titanium Cyber Telemetry** (60 FPS `tiny3d`) yang membantu menjaga **FPS tetap stabil tanpa drop** melalui pendinginan Anti-Throttle, pembersihan cache HDD anti-stutter, dan sinkronisasi otomatis **webMAN MOD**.

## Fitur Utama
- **Live Cyber Telemetry Gauges (60 FPS)**: Pantau suhu **CELL CPU (°C)**, **RSX GPU (°C)**, dan **Fan Duty (%)** secara real-time langsung via LV2 Syscall `383` & `409`.
- **4 Boost Profiles Siap Pakai**:
  - **SILENT ECO** (SYSCON / 68°C)
  - **BALANCED BOOST** (42% Fan Lock / 62°C + Cache Clean)
  - **TURBO FPS LOCK** *(Rekomendasi)* — (52% Fan Lock / 58°C + webMAN Min-RAM + Cache Purge)
  - **EXTREME ZERO-DROP** (65% Fan Lock / 54°C + Full Anti-Throttle untuk GTA V, TLOU, RDR)
- **Custom Tuner**: Atur kecepatan kipas manual (`25%–85%` dengan batas keamanan hardware), target suhu dinamis (`50°C–72°C`), mode Minimal RAM webMAN, VSH FPS Overlay, dan feedback buzzer PS3 (`Syscall 392`).
- **Live Dual-Trace Thermal Waveform**: Grafik real-time CELL CPU, RSX GPU, dan Fan Duty lengkap dengan garis peringatan throttle `70°C`.
- **1-Klik Safe HDD Stutter & Cache Purge**: Membersihkan sampah temporary (`/dev_hdd0/tmp/explore/cache`, `/dev_hdd0/tmp/wmtmp`, `/dev_hdd0/tmp/np`, `/dev_hdd0/vsh/task`) secara aman tanpa menyentuh save game, game data, atau file HEN.
- **Integrasi Otomatis webMAN MOD (`127.0.0.1`)**: Menyelaraskan pengaturan kipas dinamis, Minimal RAM, dan tombol cepat **In-Game FPS Overlay** (`[SEGITIGA]`).

## Catatan Teknis PS3 HEN
Pada **PS3 HEN (HFW)**, hypervisor **LV1 terkunci**, sehingga perubahan frekuensi clock RSX (MHz) secara live hanya dimungkinkan di **CFW**. Karena itu, **MelaliProject** memaksimalkan seluruh jalur optimasi nyata yang didukung **LV2 + HEN** (Zero-Throttle Thermal Headroom, HDD Stutter Purge, Minimal RAM Footprint, dan webMAN Dynamic Fan Sync) agar performa game lebih konsisten tanpa drop.

## Cara Build `.pkg` Otomatis
1. Push folder ini ke repository GitHub kamu (branch `main`).
2. GitHub Actions (`.github/workflows/build.yml`) akan otomatis meng-compile **`MelaliProject_OC.pkg`** menggunakan **PSL1GHT / ps3dev**.
3. Download artifact **`MelaliProject-OC-PS3-PKG`**, salin `MelaliProject_OC.pkg` ke flashdisk FAT32, lalu install lewat *Package Manager* di PS3 HEN.
