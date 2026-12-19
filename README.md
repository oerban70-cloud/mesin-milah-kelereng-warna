# Mesin Milah Kelereng Warna — ESP32 + TCS3200 + Servo

Kelereng kecampur semua warna? Mesin ini memilahnya sendiri:
satu kelereng berhenti di kantong baca, sensor warna TCS3200
membaca merah, hijau, biru bergantian, lalu servo pemilah
mengarahkan corong ke wadah warna itu dan pintu kantong membuka.

Video YouTube (Short): https://youtube.com/shorts/A3bZaZF7YyA
Video tutorial lengkap: https://www.youtube.com/watch?v=1SNzYkkUEEQ
Channel: Sagalana — https://www.youtube.com/@sagalana8347

## Cara kerja

1. Satu kelereng berhenti di kantong baca, tepat di atas sensor
   TCS3200, ditahan pintu servo penahan yang tertutup.
2. Tekan tombol mulai. TCS3200 membaca filter merah, hijau, lalu
   biru bergantian (pin S2/S3 memilih filter, pin OUT mengeluarkan
   frekuensi; sketch mengukur durasi pulsa LOW dengan `pulseIn` —
   makin pendek pulsanya, makin kuat warna itu).
3. ESP32 memilih warna terkuat. Warna yang terlalu gelap, putih,
   atau tidak terbaca masuk kategori SISA.
4. Servo pemilah memutar corong bawah ke wadah tujuan (merah 35,
   hijau 75, biru 115, sisa 155 derajat), lalu servo penahan
   membuka pintu 70 derajat sebentar dan kelereng jatuh ke
   wadahnya. LCD menghitung jumlah merah, hijau, dan biru.

## Wiring

| Dari | Ke | Catatan |
| --- | --- | --- |
| TCS3200 VCC / GND | 3V3 / GND ESP32 | OUT jadi level 3,3 V, aman langsung ke GPIO |
| TCS3200 S0 / S1 | GPIO18 / GPIO19 | skala frekuensi 20% (S0 HIGH, S1 LOW) |
| TCS3200 S2 / S3 | GPIO25 / GPIO26 | pilih filter merah/hijau/biru |
| TCS3200 OUT | GPIO27 | baca durasi pulsa dengan pulseIn |
| LCD VCC / GND | rel 5V adaptor / GND | LCD I2C alamat 0x27 |
| LCD SDA / SCL | GPIO21 / GPIO22 | bus I2C |
| Servo penahan pintu SIG | GPIO13 | tutup 0 derajat, buka 70 derajat |
| Servo pemilah corong SIG | GPIO14 | sudut wadah 35/75/115/155 derajat |
| Kedua servo SG90 VCC / GND | adaptor 5 V 2 A terpisah / GND bersama | jangan dari pin ESP32; ground wajib disatukan |
| Tombol mulai | GPIO32 ke GND | pull-up internal, debounce 40 ms |

Skema lengkap: `schematic.png` di repo ini.

## Penting sebelum dipakai

- **Catu servo**: dua servo SG90 jangan diberi makan dari pin
  3V3/5V ESP32. Pakai adaptor 5 V 2 A terpisah dan satukan
  ground-nya dengan GND ESP32, kalau tidak servo diam atau
  ESP32 reset sendiri.
- **Kalibrasi warna**: angka R/G/B adalah durasi pulsa dalam
  mikrodetik, bukan 0-255. Jarak sensor ke kelereng (ideal
  1-2 cm), cahaya ruangan, dan warna kelereng mengubah angka.
  Sesuaikan `AMBANG_GELAP_US` dan `AMBANG_PUTIH_US` sambil
  melihat Serial Monitor (115200) dengan kelereng aslimu.
- **Sudut servo**: sudut wadah dan pintu di sketch adalah titik
  awal. Sesuaikan dengan mekanik corong dan kantong buatanmu.

## Konfigurasi di sketch

Semua pengaturan ada di bagian atas `MesinMilahKelereng.ino`:
pin, alamat LCD, ambang klasifikasi, sudut servo, dan waktu
tunggu. Tidak ada placeholder tersembunyi.

## Verifikasi

- Compile terverifikasi dengan arduino-cli 1.6.0, board ESP32 Dev
  Module, ESP32 core 4.0.0: sketch 331.707 byte (25% flash),
  RAM global 25.084 byte (7%).
- Library: LiquidCrystal_I2C dan ESP32Servo (zip di folder
  `libraries/`).
- Status jujur: desain dan kode terverifikasi compile, belum
  dites fisik sebagai satu alat jadi. Mekanik corong, sudut
  servo, dan ambang warna wajib dikalibrasi di alat aslimu.

## Lisensi

MIT — lihat `LICENSE`.
