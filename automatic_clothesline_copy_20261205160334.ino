#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include "time.h"

// ==========================================
// 1. PENGATURAN WIFI & TELEGRAM
// ==========================================
const char* ssid = "dosenkiller";
const char* password = "icadahah123r45";
#define BOTtoken "9013104933:AAFQDeZcI9KhXWngM676dRS609s6syZuh2Q"
#define CHAT_ID "7450401327"

// ==========================================
// 2. PENGATURAN WAKTU REAL-TIME (NTP WIB)
// ==========================================
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 7 * 3600; // Zona Waktu WIB (GMT+7)
const int   daylightOffset_sec = 0;

const int JAM_OTOMATIS_MASUK   = 18; // Jam 18 (6 Sore)
const int MENIT_OTOMATIS_MASUK = 30; // Menit 30 (Setengah 7 Malam)

// ==========================================
// 3. PENGATURAN PIN SENSOR & SERVO
// ==========================================
#define PIN_HUJAN 34    // Pin AO Sensor Hujan
#define PIN_LDR   35    // Pin Pertemuan LDR & Resistor 10k
#define PIN_SERVO 18    // Pin Sinyal Motor Servo 360 (D18)

// Batas nilai analog ESP32 (0 - 4095) -> Sesuaikan lewat Serial Monitor
int batasHujan   = 2500; // Nilai < 2500 artinya GERIMIS / HUJAN
int batasMendung = 1500; // Nilai < 1500 artinya MENDUNG / GELAP (LDR 2 kaki ke 3V3)

// ==========================================
// 4. PENGATURAN SERVO 360 DERAJAT (ARAH SUDAH DIBALIK)
// ==========================================
int stopMicroseconds = 1500; // Titik tengah mati servo 360
int putarMasuk       = 180;  // Dibalik: Putar penuh untuk menarik jemuran masuk
int putarKeluar      = 0;    // Dibalik: Putar penuh untuk mengeluarkan jemuran
int durasiPutar      = 1500; // Lama waktu servo berputar (1500 ms = 1.5 detik)

// ==========================================
// VARIABEL SISTEM (JANGAN DIUBAH)
// ==========================================
WiFiClientSecure client;
UniversalTelegramBot bot(BOTtoken, client);
Servo servoJemuran;

unsigned long waktuCekBotTerakhir = 0;
const unsigned long jedaCekBot = 1000;

bool statusJemuranDiDalam = false;
bool notifMendungTerkirim = false;
bool notifHujanTerkirim   = false;
bool notifCerahTerkirim   = true;  // Set true di awal agar tidak spam saat baru nyala
bool autoMalamSudahJalan  = false; // Penanda agar jadwal 18:30 jalan 1x per hari

void setup() {
  Serial.begin(115200);

  // Setup awal servo di D18 agar langsung diam
  servoJemuran.setPeriodHertz(50);
  servoJemuran.attach(PIN_SERVO, 500, 2400);
  servoJemuran.writeMicroseconds(stopMicroseconds);
  delay(100);
  servoJemuran.detach();

  // Koneksi WiFi
  Serial.print("Menghubungkan ke WiFi: ");
  Serial.println(ssid);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  client.setCACert(TELEGRAM_CERTIFICATE_ROOT);

  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\nWiFi Terhubung!");

  // Sinkronisasi Jam Real-Time dari Internet
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  Serial.println("Menyinkronkan waktu NTP...");
  
  bot.sendMessage(CHAT_ID, "🤖 Jemuran Otomatis aktif!\n⏰ Auto-masuk jam 18:30 WIB.\n\nPerintah:\n/tarik - Masukkan jemuran\n/keluar - Keluarkan jemuran\n/status - Cek posisi, jam & cuaca", "");
}

void loop() {
  int nilaiHujan = analogRead(PIN_HUJAN);
  int nilaiLDR   = analogRead(PIN_LDR);

  int persenHujan = hitungPersenHujan(nilaiHujan);
  String kategoriHujan = getKategoriHujan(persenHujan);

  // Ambil data jam real-time
  struct tm timeinfo;
  bool waktuValid = getLocalTime(&timeinfo);

  // ------------------------------------------
  // JADWAL OTOMATIS JAM 18:30 (SETENGAH 7 MALAM)
  // ------------------------------------------
  if (waktuValid) {
    int jamSekarang   = timeinfo.tm_hour;
    int menitSekarang = timeinfo.tm_min;

    // Reset penanda jadwal saat lewat tengah malam (jam 00:00)
    if (jamSekarang == 0 && menitSekarang == 0) {
      autoMalamSudahJalan = false;
    }

    // Jika tepat jam 18:30 dan belum dijalankan hari ini
    if (jamSekarang == JAM_OTOMATIS_MASUK && menitSekarang == MENIT_OTOMATIS_MASUK && !autoMalamSudahJalan) {
      autoMalamSudahJalan = true;
      if (!statusJemuranDiDalam) {
        tarikJemuran();
        bot.sendMessage(CHAT_ID, "🌆 Sudah pukul 18:30 WIB! Jemuran otomatis ditarik ke dalam untuk malam hari.", "");
      } else {
        bot.sendMessage(CHAT_ID, "🌆 Pukul 18:30 WIB: Jemuran sudah aman berada di dalam.", "");
      }
    }
  }

  // ------------------------------------------
  // KONDISI 1: HUJAN / GERIMIS TURUN (OTOMATIS TARIK)
  // ------------------------------------------
  if (nilaiHujan < batasHujan) {
    if (!statusJemuranDiDalam) {
      tarikJemuran();
    }
    if (!notifHujanTerkirim) {
      String pesanHujan = "🌧️ AIR TERDETEKSI! Jemuran otomatis ditarik ke dalam.\n";
      pesanHujan += "💧 Intensitas Hujan: " + String(persenHujan) + "% (" + kategoriHujan + ")";
      
      bot.sendMessage(CHAT_ID, pesanHujan, "");
      notifHujanTerkirim   = true;
      notifMendungTerkirim = true;
      notifCerahTerkirim   = false; // Siapkan notifikasi cerah jika nanti reda
    }
  }
  
  // ------------------------------------------
  // KONDISI 2: MENDUNG (NOTIFIKASI DULU, DIAM)
  // ------------------------------------------
  else if (nilaiLDR < batasMendung && !statusJemuranDiDalam) {
    if (!notifMendungTerkirim) {
      String pesanMendung = "☁️ Langit terdeteksi MENDUNG.\n";
      pesanMendung += "💧 Intensitas Hujan: " + String(persenHujan) + "% (" + kategoriHujan + ")\n\n";
      pesanMendung += "Mau tarik jemuran sekarang? Ketik /tarik untuk memasukkan.";
      
      bot.sendMessage(CHAT_ID, pesanMendung, "");
      notifMendungTerkirim = true;
      notifCerahTerkirim   = false; // Siapkan notifikasi cerah jika nanti terang lagi
    }
  }

  // ------------------------------------------
  // KONDISI 3: CERAH & TIDAK HUJAN (TANYA MAU KELUARIN ATAU TIDAK)
  // ------------------------------------------
  else if (nilaiHujan >= batasHujan && nilaiLDR >= batasMendung) {
    notifHujanTerkirim   = false;
    notifMendungTerkirim = false;

    // Jika posisi jemuran sedang di dalam & belum pernah dikabari cerah
    if (statusJemuranDiDalam && !notifCerahTerkirim) {
      // Jangan tawarkan keluar kalau sudah lewat jam 18:30 malam
      bool sudahMalam = (waktuValid && (timeinfo.tm_hour > JAM_OTOMATIS_MASUK || (timeinfo.tm_hour == JAM_OTOMATIS_MASUK && timeinfo.tm_min >= MENIT_OTOMATIS_MASUK)));
      
      if (!sudahMalam) {
        String pesanCerah = "☀️ Cuaca sudah CERAH dan tidak hujan!\n";
        pesanCerah += "💧 Intensitas Hujan: " + String(persenHujan) + "% (" + kategoriHujan + ")\n\n";
        pesanCerah += "Mau keluarkan jemuran lagi? Ketik /keluar untuk menjemur.";
        
        bot.sendMessage(CHAT_ID, pesanCerah, "");
      }
      notifCerahTerkirim = true;
    }
  }

  // ------------------------------------------
  // CEK PESAN TELEGRAM
  // ------------------------------------------
  if (millis() - waktuCekBotTerakhir > jedaCekBot) {
    int jumlahPesanBaru = bot.getUpdates(bot.last_message_received + 1);
    while (jumlahPesanBaru) {
      prosesPesanTelegram(jumlahPesanBaru);
      jumlahPesanBaru = bot.getUpdates(bot.last_message_received + 1);
    }
    waktuCekBotTerakhir = millis();
  }
}

void prosesPesanTelegram(int jumlahPesan) {
  for (int i = 0; i < jumlahPesan; i++) {
    String chat_id = String(bot.messages[i].chat_id);
    if (chat_id != CHAT_ID) continue;

    String teks = bot.messages[i].text;

    if (teks == "/tarik") {
      if (!statusJemuranDiDalam) {
        tarikJemuran();
        notifCerahTerkirim = false; // Supaya nanti kalau cerah bisa ditawari keluar
        bot.sendMessage(CHAT_ID, "✅ Siap! Jemuran sudah ditarik ke dalam.", "");
      } else {
        bot.sendMessage(CHAT_ID, "ℹ️ Jemuran memang sudah berada di dalam.", "");
      }
    } 
    else if (teks == "/keluar") {
      if (statusJemuranDiDalam) {
        keluarkanJemuran();
        notifCerahTerkirim = true;
        bot.sendMessage(CHAT_ID, "☀️ Siap! Jemuran sudah dikeluarkan lagi.", "");
      } else {
        bot.sendMessage(CHAT_ID, "ℹ️ Jemuran memang sudah berada di luar.", "");
      }
    }
    else if (teks == "/status") {
      int nilaiHujan = analogRead(PIN_HUJAN);
      int nilaiLDR   = analogRead(PIN_LDR);
      int persenHujan = hitungPersenHujan(nilaiHujan);
      String kategoriHujan = getKategoriHujan(persenHujan);
      
      String posisi = statusJemuranDiDalam ? "Di DALAM (Teduh)" : "Di LUAR (Menjemur)";
      String cuaca  = (nilaiLDR < batasMendung) ? "Mendung / Gelap" : "Cerah / Terang";

      // Format jam saat ini untuk ditampilkan di /status
      char waktuStr[25] = "Belum sinkron";
      struct tm timeinfo;
      if (getLocalTime(&timeinfo)) {
        strftime(waktuStr, sizeof(waktuStr), "%H:%M:%S WIB", &timeinfo);
      }

      String laporan = "📊 STATUS JEMURAN & CUACA\n";
      laporan += "• Waktu Alat: " + String(waktuStr) + "\n";
      laporan += "• Posisi Jemuran: " + posisi + "\n";
      laporan += "• Cahaya (LDR): " + cuaca + "\n";
      laporan += "• Intensitas Hujan: " + String(persenHujan) + "% (" + kategoriHujan + ")";

      bot.sendMessage(CHAT_ID, laporan, "");
    }
  }
}

// ==========================================
// FUNGSI KONVERSI INTENSITAS HUJAN
// ==========================================
int hitungPersenHujan(int nilaiAnalog) {
  int persen = map(nilaiAnalog, 4095, 0, 0, 100);
  return constrain(persen, 0, 100);
}

String getKategoriHujan(int persen) {
  if (persen <= 20) {
    return "Kering";
  } else if (persen <= 55) {
    return "Gerimis";
  } else {
    return "Hujan Deras";
  }
}

// ==========================================
// FUNGSI GERAK SERVO 360 BERBASIS WAKTU + DETACH
// ==========================================
void tarikJemuran() {
  Serial.println("Menarik jemuran...");
  servoJemuran.setPeriodHertz(50);
  servoJemuran.attach(PIN_SERVO, 500, 2400);
  servoJemuran.write(putarMasuk);
  delay(durasiPutar);
  servoJemuran.writeMicroseconds(stopMicroseconds);
  delay(100);
  servoJemuran.detach();
  statusJemuranDiDalam = true;
}

void keluarkanJemuran() {
  Serial.println("Mengeluarkan jemuran...");
  servoJemuran.setPeriodHertz(50);
  servoJemuran.attach(PIN_SERVO, 500, 2400);
  servoJemuran.write(putarKeluar);
  delay(durasiPutar);
  servoJemuran.writeMicroseconds(stopMicroseconds);
  delay(100);
  servoJemuran.detach();
  statusJemuranDiDalam = false;
}
