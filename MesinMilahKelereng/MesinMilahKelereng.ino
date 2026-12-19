/*
 * Mesin Milah Kelereng Warna - ESP32 + TCS3200 + Servo
 * Video YouTube (Short): https://youtube.com/shorts/A3bZaZF7YyA
 * Video tutorial lengkap: https://www.youtube.com/watch?v=1SNzYkkUEEQ
 * Channel: Sagalana - https://www.youtube.com/@sagalana8347
 *
 * Cara kerja:
 *  - Satu kelereng berhenti di kantong baca, tepat di atas sensor
 *    warna TCS3200, ditahan pintu servo penahan yang tertutup.
 *  - Tekan tombol mulai: TCS3200 membaca filter merah, hijau, lalu
 *    biru bergantian. ESP32 memilih warna terkuat (durasi pulsa
 *    LOW paling pendek di pin OUT).
 *  - Servo pemilah memutar corong bawah ke wadah warna itu
 *    (merah 35, hijau 75, biru 115, tidak dikenal 155 derajat),
 *    lalu pintu penahan membuka sebentar dan kelereng jatuh ke
 *    wadahnya. LCD menghitung jumlah tiap warna.
 *
 * Wiring:
 *  - TCS3200 VCC -> 3V3, GND -> GND (OUT jadi level 3,3 V, aman
 *    langsung masuk GPIO ESP32)
 *  - TCS3200 S0 -> GPIO18, S1 -> GPIO19 (skala frekuensi 20%)
 *  - TCS3200 S2 -> GPIO25, S3 -> GPIO26 (pilih filter warna)
 *  - TCS3200 OUT -> GPIO27 (baca durasi pulsa dengan pulseIn)
 *  - LCD 16x2 I2C (0x27): SDA -> GPIO21, SCL -> GPIO22,
 *    VCC -> 5V, GND -> GND
 *  - Servo penahan (pintu kantong): sinyal GPIO13
 *  - Servo pemilah (corong bawah): sinyal GPIO14
 *  - Kedua servo SG90 diberi makan catu 5 V terpisah (adaptor
 *    5 V 2 A), BUKAN dari pin 3V3/5V ESP32. Ground catu servo
 *    WAJIB disatukan dengan GND ESP32.
 *  - Tombol mulai: GPIO32 ke GND (pull-up internal)
 *
 * Kalibrasi:
 *  - Angka R/G/B adalah durasi pulsa LOW dalam mikrodetik, bukan
 *    0-255. Makin kecil, makin kuat warna itu. Jarak sensor ke
 *    kelereng (ideal 1-2 cm), cahaya ruangan, dan warna kelereng
 *    mengubah angka, jadi sesuaikan AMBANG_GELAP_US dan
 *    AMBANG_PUTIH_US sambil melihat Serial Monitor (115200).
 *  - Sudut servo sesuaikan dengan mekanik corong buatanmu.
 *
 * Library: LiquidCrystal_I2C, ESP32Servo (zip di folder libraries/).
 * Compile: arduino-cli compile --fqbn esp32:esp32:esp32 MesinMilahKelereng
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>

// ---------- KONFIGURASI PIN ----------
#define PIN_S0 18    // skala frekuensi TCS3200 (bersama S1)
#define PIN_S1 19
#define PIN_S2 25    // pilih filter warna (bersama S3)
#define PIN_S3 26
#define PIN_OUT 27   // keluaran frekuensi TCS3200
#define PIN_SERVO_PENAHAN 13  // pintu kantong baca
#define PIN_SERVO_PEMILAH 14  // corong bawah ke wadah warna
#define PIN_TOMBOL 32         // tombol mulai, ke GND

// LCD I2C 16x2, alamat 0x27
#define LCD_ALAMAT 0x27
#define LCD_KOLOM 16
#define LCD_BARIS 2

// Skala frekuensi TCS3200: S0 HIGH + S1 LOW = 20% (paling stabil
// untuk pulseIn di ESP32; 100% terlalu cepat, 2% terlalu lambat).
#define S0_SKALA_20 HIGH
#define S1_SKALA_20 LOW

// Pilih filter warna (S2, S3) sesuai datasheet TCS3200:
//   merah : S2 LOW,  S3 LOW   | biru  : S2 LOW,  S3 HIGH
//   clear : S2 HIGH, S3 LOW   | hijau : S2 HIGH, S3 HIGH
#define FILTER_MERAH_S2 LOW
#define FILTER_MERAH_S3 LOW
#define FILTER_HIJAU_S2 HIGH
#define FILTER_HIJAU_S3 HIGH
#define FILTER_BIRU_S2 LOW
#define FILTER_BIRU_S3 HIGH

// Ambang klasifikasi (durasi pulsa LOW, mikrodetik).
#define AMBANG_GELAP_US 700  // ketiga warna di atas ini = gelap/kosong
#define AMBANG_PUTIH_US 70   // ketiga warna di bawah ini = putih

// Sudut servo (derajat) - sesuaikan dengan mekanik corongmu.
#define SUDUT_PINTU_TUTUP 0
#define SUDUT_PINTU_BUKA 70
#define SUDUT_WADAH_MERAH 35
#define SUDUT_WADAH_HIJAU 75
#define SUDUT_WADAH_BIRU 115
#define SUDUT_WADAH_SISA 155  // warna tidak dikenal / putih / gelap

// Waktu (ms)
#define TUNGGU_FILTER_MS 80    // filter TCS3200 stabil
#define TUNGGU_PEMILAH_MS 450  // corong sampai ke wadah tujuan
#define TUNGGU_JATUH_MS 500    // kelereng jatuh, pintu menutup lagi
#define DEBOUNCE_MS 40
#define TIMEOUT_PULSEIN_US 100000

// ---------- WARNA ----------
enum Warna { WARNA_MERAH = 0, WARNA_HIJAU = 1, WARNA_BIRU = 2,
             WARNA_SISA = 3 };

const char *NAMA_WARNA[] = {"MERAH", "HIJAU", "BIRU", "SISA"};
const int SUDUT_WADAH[] = {SUDUT_WADAH_MERAH, SUDUT_WADAH_HIJAU,
                           SUDUT_WADAH_BIRU, SUDUT_WADAH_SISA};

LiquidCrystal_I2C lcd(LCD_ALAMAT, LCD_KOLOM, LCD_BARIS);
Servo servoPenahan;
Servo servoPemilah;

unsigned int jumlah[4] = {0, 0, 0, 0};

// ---------- BACA SATU WARNA ----------
// Mengembalikan durasi pulsa LOW (mikrodetik). Makin kecil = makin kuat.
unsigned long bacaWarna(bool s2, bool s3) {
  digitalWrite(PIN_S2, s2);
  digitalWrite(PIN_S3, s3);
  delay(TUNGGU_FILTER_MS);
  return pulseIn(PIN_OUT, LOW, TIMEOUT_PULSEIN_US);
}

// ---------- TENTUKAN WARNA DOMINAN ----------
Warna tentukanWarna(unsigned long r, unsigned long g, unsigned long b) {
  if (r == 0 || g == 0 || b == 0) return WARNA_SISA;  // tidak ada pulsa
  if (r > AMBANG_GELAP_US && g > AMBANG_GELAP_US && b > AMBANG_GELAP_US) {
    return WARNA_SISA;  // terlalu gelap / kantong kosong
  }
  if (r < AMBANG_PUTIH_US && g < AMBANG_PUTIH_US && b < AMBANG_PUTIH_US) {
    return WARNA_SISA;  // putih, masuk wadah sisa
  }
  if (r <= g && r <= b) return WARNA_MERAH;
  if (g <= r && g <= b) return WARNA_HIJAU;
  return WARNA_BIRU;
}

// ---------- TAMPIL DI LCD ----------
void tampilHitungan() {
  lcd.setCursor(0, 0);
  lcd.print("M:");
  lcd.print(jumlah[WARNA_MERAH]);
  lcd.print(" H:");
  lcd.print(jumlah[WARNA_HIJAU]);
  lcd.print(" B:");
  lcd.print(jumlah[WARNA_BIRU]);
  lcd.print("   ");
  lcd.setCursor(0, 1);
  lcd.print("Tekan tombol... ");
}

// ---------- PILAH SATU KELERENG ----------
void pilahSatu() {
  unsigned long merah = bacaWarna(FILTER_MERAH_S2, FILTER_MERAH_S3);
  unsigned long hijau = bacaWarna(FILTER_HIJAU_S2, FILTER_HIJAU_S3);
  unsigned long biru = bacaWarna(FILTER_BIRU_S2, FILTER_BIRU_S3);
  Warna warna = tentukanWarna(merah, hijau, biru);

  Serial.print("R=");
  Serial.print(merah);
  Serial.print(" G=");
  Serial.print(hijau);
  Serial.print(" B=");
  Serial.print(biru);
  Serial.print(" -> ");
  Serial.println(NAMA_WARNA[warna]);

  lcd.setCursor(0, 1);
  lcd.print("Warna: ");
  lcd.print(NAMA_WARNA[warna]);
  lcd.print("      ");

  // Corong ke wadah tujuan dulu, baru pintu kantong dibuka.
  servoPemilah.write(SUDUT_WADAH[warna]);
  delay(TUNGGU_PEMILAH_MS);
  servoPenahan.write(SUDUT_PINTU_BUKA);
  delay(TUNGGU_JATUH_MS);
  servoPenahan.write(SUDUT_PINTU_TUTUP);
  delay(TUNGGU_JATUH_MS);

  jumlah[warna]++;
  tampilHitungan();
}

void setup() {
  Serial.begin(115200);
  Serial.println("Mesin Milah Kelereng Warna mulai...");

  pinMode(PIN_S0, OUTPUT);
  pinMode(PIN_S1, OUTPUT);
  pinMode(PIN_S2, OUTPUT);
  pinMode(PIN_S3, OUTPUT);
  pinMode(PIN_OUT, INPUT);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);

  digitalWrite(PIN_S0, S0_SKALA_20);
  digitalWrite(PIN_S1, S1_SKALA_20);

  servoPenahan.setPeriodHertz(50);
  servoPemilah.setPeriodHertz(50);
  servoPenahan.attach(PIN_SERVO_PENAHAN, 500, 2400);
  servoPemilah.attach(PIN_SERVO_PEMILAH, 500, 2400);
  servoPenahan.write(SUDUT_PINTU_TUTUP);
  servoPemilah.write(SUDUT_WADAH_HIJAU);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Milah Kelereng");
  lcd.setCursor(0, 1);
  lcd.print("TCS3200 siap...");
  delay(1200);
  tampilHitungan();
}

void loop() {
  // Tombol ditekan (LOW) = pilah satu kelereng di kantong baca.
  if (digitalRead(PIN_TOMBOL) == LOW) {
    delay(DEBOUNCE_MS);
    if (digitalRead(PIN_TOMBOL) == LOW) {
      pilahSatu();
      while (digitalRead(PIN_TOMBOL) == LOW) {
        delay(10);  // tunggu tombol dilepas
      }
    }
  }
}
