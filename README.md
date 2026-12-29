# 🌡️ IoT Tabanlı Sıcaklık Kontrollü Fan

Ortam sıcaklığı eşiği geçince fanı kendiliğinden açan, telefondan ve web panelinden izlenip yönetilebilen ESP32 projesi.

## Özellikler

- Sıcaklık ve nem ölçümü, OLED ekranda anlık gösterim
- **Otomatik mod:** fan eşik sıcaklığında açılır, 1°C altında kapanır (histerezis)
- **Manuel mod:** fan telefondan açılıp kapatılır
- Eşik sıcaklığı telefondan değiştirilebilir (20–40°C)
- İnternet kesilince otomatik modda çalışmaya devam eder, 15 saniyede bir Wi-Fi'a yeniden bağlanmayı dener
- Ölçümler sadece anlamlı bir değişimde ya da 5 dakikada bir buluta gönderilir

## Parçalar

| Parça | Görevi |
|---|---|
| ESP32 | Sensörü okur, karar verir, internete bağlanır |
| DHT11 + 10kΩ direnç | Sıcaklık ve nem ölçümü (direnç: veri hattı için pull-up) |
| 1 kanallı röle modülü (active-low) | Fanı açıp kapatan elektronik anahtar |
| 5V fan | Soğutma |
| SSD1306 OLED (128x64, I2C) | Değerleri cihaz üstünde gösterir |

## Bağlantılar

| Parça | ESP32 |
|---|---|
| DHT11 DATA | GPIO 4 (10kΩ ile 3.3V'a) |
| Röle IN | GPIO 26 |
| OLED SDA / SCL | GPIO 21 / GPIO 22 |
| DHT11, OLED ve röle VCC | 3.3V |
| Fan beslemesi | 5V (VIN), rölenin COM ve NO uçları üzerinden |
| Tüm GND uçları | GND |

## Blynk veri akışları

| Pin | Ad | Tip | Aralık |
|---|---|---|---|
| V0 | Sicaklik | Double | 0–50 °C |
| V1 | Nem | Integer | 0–100 % |
| V2 | Fan | Integer | 0–1 |
| V3 | Mod (0 = otomatik, 1 = manuel) | Integer | 0–1 |
| V4 | Esik | Double | 20–40 °C |

## Kurulum

1. Arduino IDE'ye ESP32 kart desteğini kur.
2. Library Manager'dan **Blynk**, **DHT sensor library** (Adafruit) ve **Adafruit SSD1306** kütüphanelerini kur.
3. Blynk'te yukarıdaki veri akışlarıyla bir şablon ve cihaz oluştur.
4. `sicaklik_fan_blynk/secrets.example.h` dosyasını aynı klasöre `secrets.h` adıyla kopyala, Blynk ve Wi-Fi bilgilerini yaz.
5. `sicaklik_fan_blynk.ino` dosyasını karta yükle, Serial Monitor'ü 115200 hızında aç.

## Karşılaşılan sorun

Röle 5V ile beslenirken ESP32'nin 3.3V'luk HIGH sinyalini "kapat" olarak algılamıyor, fan sürekli açık kalıyordu. Röle beslemesi 3.3V'a alınınca düzeldi. Daha sağlam çözüm, araya transistör ya da seviye dönüştürücü koymaktır.

## Geliştirme fikirleri

- DHT11 yerine DHT22 ya da BME280
- Röle yerine MOSFET ve PWM ile kademeli fan hızı
- Sıcaklık sınırı aşılınca telefona bildirim
- Kablosuz güncelleme (OTA)
