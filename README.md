# 👕 Automatic Clothesline (Jemuran Otomatis Berbasis ESP32 & Telegram)

Sistem jemuran otomatis berbasis Internet of Things (IoT) menggunakan mikrokontroler **ESP32** yang terintegrasi dengan **Bot Telegram**. Sistem ini mampu mendeteksi hujan secara otomatis, memantau tingkat kecerahan langit (mendung maupun cerah kembali), melaporkan persentase intensitas hujan, menjadwalkan penarikan otomatis pada malam hari, serta memberikan kendali jarak jauh kepada pengguna.

---

## ✨ Fitur Utama
* **Proteksi Hujan Otomatis:** Saat sensor mendeteksi air hujan/gerimis, motor servo 360° otomatis menarik jemuran ke dalam ruangan dan mengirimkan laporan persentase intensitas hujan (*Kering / Gerimis / Hujan Deras*) ke Telegram.
* **Notifikasi Mendung & Cerah Cerdas:**
  * Saat sensor LDR mendeteksi langit gelap/mendung namun belum turun hujan, sistem mengirimkan peringatan terlebih dahulu ke Telegram untuk meminta konfirmasi sebelum menarik jemuran.
  * Saat cuaca kembali cerah dan tidak hujan (sebelum pukul 18:30 WIB), sistem mengirimkan notifikasi penawaran kepada pengguna apakah jemuran ingin dikeluarkan kembali.
* **Penjadwalan Otomatis Malam Hari (NTP Real-Time):** Menggunakan sinkronisasi waktu internet zona **WIB (GMT+7)** untuk menarik jemuran masuk secara otomatis tepat pada pukul **18:30 WIB** (setengah 7 malam) demi keamanan pakaian di malam hari.
* **Kendali & Monitoring Jarak Jauh:** Pengguna dapat mengontrol dan memantau kondisi jemuran kapan saja melalui perintah chat Telegram:
  * `/tarik` — Memasukkan jemuran ke dalam (teduh).
  * `/keluar` — Mengeluarkan jemuran kembali ke luar.
  * `/status` — Mengecek waktu alat (WIB), posisi jemuran, kondisi cahaya, dan persentase intensitas hujan secara *real-time*.

---

## 🛠️ Komponen Perangkat Keras (Hardware)
1. **ESP32 DevKit V1** (Mikrokontroler & Modul WiFi)
2. **Modul Sensor Hujan (Raindrop Sensor)**
3. **Sensor Cahaya LDR (2 Kaki)** + **Resistor 10kΩ** (*Voltage Divider*)
4. **Motor Servo 360° (*Continuous Rotation*)**
5. **Breadboard & Kabel Jumper**

---

## 🔌 Konfigurasi Pinout (Wiring)

| Komponen | Pin / Kaki Komponen | Terhubung ke Pin ESP32 | Keterangan |
| :--- | :--- | :--- | :--- |
| **Sensor Hujan** | `VCC` | `3V3` | Catu daya 3.3V |
| | `GND` | `GND` | Ground |
| | `AO` | `GPIO 34` (`D34`) | Pembacaan analog intensitas air |
| **LDR (2 Kaki)** | Kaki 1 | `3V3` | Catu daya 3.3V |
| | Kaki 2 | `GPIO 35` (`D35`) | Bertemu dengan Resistor 10kΩ |
| **Resistor 10kΩ** | Kaki 1 | `GPIO 35` (`D35`) | Jalur pembagi tegangan LDR |
| | Kaki 2 | `GND` | Ground |
| **Motor Servo 360°** | Merah (`+`) | `VIN` (5V) | Catu daya 5V |
| | Cokelat/Hitam (`-`) | `GND` | Ground |
| | Oranye/Kuning (`Signal`) | `GPIO 18` (`D18`) | Sinyal kontrol PWM (50Hz) |

---

## 📚 Library Arduino IDE yang Dibutuhkan
Sebelum mengunggah kode ke ESP32, pastikan telah menginstal *library* berikut melalui **Sketch > Include Library > Manage Libraries**:
1. **`UniversalTelegramBot`** *(by Brian Lough)*
2. **`ArduinoJson`** *(by Benoit Blanchon)*
3. **`ESP32Servo`** *(by Kevin Harrington / John K. Bennett)*

*(Catatan: Library `WiFi.h`, `WiFiClientSecure.h`, dan `time.h` sudah tersedia secara bawaan pada paket board ESP32).*

---

## ⚙️ Cara Penggunaan & Konfigurasi
1. Buka file kode `.ino` menggunakan **Arduino IDE**.
2. Isi kredensial jaringan WiFi (frekuensi **2.4 GHz**) dan Bot Telegram pada bagian pengaturan atas kode:
   ```cpp
   const char* ssid = "NAMA_WIFI_KAMU";
   const char* password = "PASSWORD_WIFI_KAMU";
   #define BOTtoken "ISI_TOKEN_BOT_TELEGRAM_KAMU"
   #define CHAT_ID "ISI_CHAT_ID_KAMU"
   ```
3. Sesuaikan nilai kalibrasi `batasHujan`, `batasMendung`, jadwal `JAM_OTOMATIS_MASUK`, serta `durasiPutar` servo (dalam milidetik) sesuai panjang rel/tali jemuran.
4. Pilih board **DOIT ESP32 DEVKIT V1** dan port COM yang sesuai, lalu klik **Upload**.
