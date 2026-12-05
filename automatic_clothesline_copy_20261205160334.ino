#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>

// ==========================================
// 1. PENGATURAN WIFI & TELEGRAM
// ==========================================
const char* ssid = "dosenkiller";
const char* password = "icadahah123r45";
#define BOTtoken "9013104933:AAFQDeZcI9KhXWngM676dRS609s6syZuh2Q"
#define CHAT_ID "7450401327"

// ==========================================
// 2. PENGATURAN PIN SENSOR & SERVO
// ==========================================
#define PIN_HUJAN 34    // Pin AO Sensor Hujan
#define PIN_LDR   35    // Pin Pertemuan LDR & Resistor 10k
#define PIN_SERVO 13    // Pin Sinyal Motor Servo 360

// Batas nilai analog ESP32 (0 - 4095) -> Sesuaikan lewat Serial Monitor
int batasHujan   = 2500; // Nilai < 2500 artinya GERIMIS / HUJAN
int batasMendung = 1500; // Nilai < 1500 artinya MENDUNG / GELAP (LDR 2 kaki ke 3V3)

// ==========================================
// 3. PENGATURAN SERVO 360 DERAJAT (ANTI-MUTER TERUS)
// ==========================================
int stopMicroseconds = 1500; // Titik tengah mati servo 360 (1500 us)
int putarMasuk       = 0;    // Putar penuh ke satu arah (menarik jemuran)
int putarKeluar      = 180;  // Putar penuh ke arah sebaliknya (mengeluarkan jemuran)
int durasiPutar      = 2000; // Lama waktu servo berputar dalam milidetik (2000 = 2 detik)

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
bool notifHujanTerkirim = false;

void setup() {
  Serial.begin(115200);

  // Pastikan servo langsung diam & diputus sinyalnya saat awal menyala
  servoJemuran.attach(PIN_SERVO);
  servoJemuran.writeMicroseconds(stopMicroseconds);
  delay(100);
  servoJemuran.detach();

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
  
  bot.sendMessage(CHAT_ID, "🤖 Jemuran Otomatis (Servo 360) aktif!\n\nPerintah:\n/tarik - Masukkan jemuran\n/keluar - Keluarkan jemuran\n/status - Cek posisi & intensitas hujan", "");
}

void loop() {
  int nilaiHujan = analogRead(PIN_HUJAN);
  int nilaiLDR   = analogRead(PIN_LDR);

  // Hitung intensitas hujan dalam persen (0% = kering, 100% = basah penuh)
  int persenHujan = hitungPersenHujan(nilaiHujan);
  String kategoriHujan = getKategoriHujan(persenHujan);

  Serial.print("Hujan: "); Serial.print(nilaiHujan);
  Serial.print(" ("); Serial.print(persenHujan); Serial.print("% - "); Serial.print(kategoriHujan);
  Serial.print(") | LDR: "); Serial.println(nilaiLDR);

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
      notifHujanTerkirim = true;
      notifMendungTerkirim = true;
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
    }
  }

  // ------------------------------------------
  // KONDISI 3: CERAH KEMBALI
  // ------------------------------------------
  else if (nilaiHujan >= batasHujan && nilaiLDR >= batasMendung) {
    notifHujanTerkirim = false;
    notifMendungTerkirim = false;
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
        bot.sendMessage(CHAT_ID, "✅ Siap! Jemuran sudah ditarik ke dalam.", "");
      } else {
        bot.sendMessage(CHAT_ID, "ℹ️ Jemuran memang sudah berada di dalam.", "");
      }
    } 
    else if (teks == "/keluar") {
      if (statusJemuranDiDalam) {
        keluarkanJemuran();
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

      String laporan = "📊 STATUS JEMURAN & CUACA\n";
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
  servoJemuran.attach(PIN_SERVO);                 // Sambungkan sinyal servo
  servoJemuran.write(putarMasuk);                 // Putar masuk
  delay(durasiPutar);                             // Tunggu selama durasi
  servoJemuran.writeMicroseconds(stopMicroseconds); // Rem di titik tengah
  delay(100);                                     // Jeda singkat agar berhenti stabil
  servoJemuran.detach();                          // Putus sinyal agar diam total!
  statusJemuranDiDalam = true;
}

void keluarkanJemuran() {
  Serial.println("Mengeluarkan jemuran...");
  servoJemuran.attach(PIN_SERVO);                 // Sambungkan sinyal servo
  servoJemuran.write(putarKeluar);                // Putar keluar
  delay(durasiPutar);                             // Tunggu selama durasi
  servoJemuran.writeMicroseconds(stopMicroseconds); // Rem di titik tengah
  delay(100);                                     // Jeda singkat agar berhenti stabil
  servoJemuran.detach();                          // Putus sinyal agar diam total!
  statusJemuranDiDalam = false;
}
