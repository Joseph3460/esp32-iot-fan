/*
  Sıcaklık kontrollü fan - 2. sürüm (Blynk IoT)
  ESP32 + DHT11 + 1 kanallı röle (active-low, VCC 3.3V'ta) + SSD1306 OLED

  Ne yapar:
  - Sıcaklığı ve nemi ölçer, OLED'de gösterir
  - Değerleri Blynk bulutuna gönderir (telefondan / tarayıcıdan izlenir)
  - Otomatik mod: sıcaklık ESIK'e ulaşınca fan açılır, ESIK - 1'de kapanır
  - Manuel mod: fan telefondan açılıp kapatılır
  - Eşik sıcaklığı telefondan değiştirilebilir
  - İnternet koparsa cihaz otomatik modda çalışmaya devam eder

  Blynk veri akışları (datastream):
  V0 Sicaklik (Double)   V1 Nem (Integer)   V2 Fan (0/1)
  V3 Mod (0 = otomatik, 1 = manuel)          V4 Esik (Double, 20-40)

  Gerekli kütüphaneler: Blynk, DHT sensor library (Adafruit), Adafruit SSD1306
*/

// ---------- GİZLİ BİLGİLER ----------
// Blynk ve Wi-Fi bilgileri secrets.h dosyasında durur, depoya yüklenmez.
// secrets.example.h dosyasını secrets.h adıyla kopyalayıp kendi bilgilerini yaz.
#include "secrets.h"

#define BLYNK_PRINT Serial   // Blynk bağlantı mesajlarını Serial Monitor'e yazar

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

// ---------- PİNLER ----------
#define DHT_PIN    4     // DHT11 DATA
#define RELAY_PIN  26    // Röle IN
// OLED: SDA = 21, SCL = 22

// ---------- AYARLAR ----------
#define DHT_TYPE   DHT11
#define OLED_ADDR  0x3C

float ESIK = 28.0;              // Başlangıç eşiği (telefondan değiştirilebilir)
const float HISTEREZIS = 1.0;   // Fan ESIK - 1 °C'de kapanır

// Blynk ücretsiz planında aylık mesaj sınırı var (yaklaşık 30.000).
// Bu yüzden değerleri sürekli değil, değişince ya da arada bir gönderiyoruz.
const float SICAKLIK_DEGISIM = 0.5;          // bu kadar değişince gönder (°C)
const float NEM_DEGISIM      = 3.0;          // bu kadar değişince gönder (%)
const unsigned long EN_AZ_ARALIK  = 15000;   // iki gönderim arası en az 15 sn
const unsigned long EN_COK_ARALIK = 300000;  // değişmese de 5 dakikada bir gönder

// ---------- NESNELER VE DEĞİŞKENLER ----------
DHT dht(DHT_PIN, DHT_TYPE);
Adafruit_SSD1306 ekran(128, 64, &Wire, -1);
BlynkTimer timer;

float sicaklik = NAN;
float nem = NAN;
bool fanAcik   = false;
bool manuelMod = false;   // V3
bool manuelFan = false;   // manuel modda istenen fan durumu
bool ekranVar  = false;

float gonderilenSicaklik = -100;
float gonderilenNem = -100;
unsigned long sonGonderim = 0;
unsigned long sonWifiDeneme = 0;

// ---------- FAN ----------
// Röle LOW ile çekiyor (active-low)
void fanAyarla(bool ac) {
  digitalWrite(RELAY_PIN, ac ? LOW : HIGH);
  if (ac != fanAcik) {
    fanAcik = ac;
    Serial.println(fanAcik ? "Fan ACILDI" : "Fan KAPANDI");
    if (Blynk.connected()) Blynk.virtualWrite(V2, fanAcik ? 1 : 0);
  }
}

// İnternet yoksa manuel mod geçersiz sayılır, cihaz otomatik çalışır
bool otomatikMi() {
  return !manuelMod || !Blynk.connected();
}

void kontrolEt() {
  if (otomatikMi()) {
    if (isnan(sicaklik)) return;
    if (!fanAcik && sicaklik >= ESIK) {
      fanAyarla(true);
    } else if (fanAcik && sicaklik <= ESIK - HISTEREZIS) {
      fanAyarla(false);
    }
  } else {
    fanAyarla(manuelFan);
  }
}

// ---------- BLYNK'E VERİ GÖNDERME ----------
void blynkeGonder(bool zorla) {
  if (!Blynk.connected() || isnan(sicaklik) || isnan(nem)) return;

  unsigned long simdi = millis();
  bool degisti = fabs(sicaklik - gonderilenSicaklik) >= SICAKLIK_DEGISIM ||
                 fabs(nem - gonderilenNem) >= NEM_DEGISIM;
  bool cokErken   = simdi - sonGonderim < EN_AZ_ARALIK;
  bool sureDoldu  = simdi - sonGonderim >= EN_COK_ARALIK;

  if (zorla || sureDoldu || (degisti && !cokErken)) {
    Blynk.virtualWrite(V0, sicaklik);
    Blynk.virtualWrite(V1, (int)round(nem));
    gonderilenSicaklik = sicaklik;
    gonderilenNem = nem;
    sonGonderim = simdi;
  }
}

// ---------- EKRAN ----------
void ekranaYaz(bool hata) {
  if (!ekranVar) return;

  ekran.clearDisplay();
  ekran.setTextColor(SSD1306_WHITE);
  ekran.setTextSize(1);

  // Üst satır: başlık + bağlantı durumu
  ekran.setCursor(0, 0);
  ekran.print("Sicaklik");
  ekran.setCursor(86, 0);
  ekran.print(Blynk.connected() ? "ONLINE" : "OFFLN");

  if (hata) {
    ekran.setCursor(0, 24);
    ekran.println("Sensor okunamadi!");
  } else {
    ekran.setTextSize(2);
    ekran.setCursor(0, 12);
    ekran.print(sicaklik, 1);
    ekran.print(" C");

    ekran.setTextSize(1);
    ekran.setCursor(0, 34);
    ekran.print("Nem: %");
    ekran.print(nem, 0);
  }

  ekran.setCursor(0, 46);
  ekran.print("Esik: ");
  ekran.print(ESIK, 1);
  ekran.print(" C");

  ekran.setCursor(0, 56);
  ekran.print("Fan: ");
  ekran.print(fanAcik ? "ACIK" : "KAPALI");
  ekran.setCursor(104, 56);
  ekran.print(otomatikMi() ? "OTO" : "MAN");

  ekran.display();
}

// ---------- SENSÖR (her 2 saniyede bir) ----------
void sensorOku() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (isnan(t) || isnan(h)) {
    Serial.println("DHT11 okunamadi!");
    ekranaYaz(true);
    return;
  }

  sicaklik = t;
  nem = h;
  kontrolEt();

  Serial.print("Sicaklik: ");
  Serial.print(sicaklik, 1);
  Serial.print(" C | Nem: %");
  Serial.print(nem, 0);
  Serial.print(" | Fan: ");
  Serial.print(fanAcik ? "ACIK" : "KAPALI");
  Serial.print(" | Mod: ");
  Serial.print(otomatikMi() ? "OTO" : "MAN");
  Serial.print(" | Blynk: ");
  Serial.println(Blynk.connected() ? "bagli" : "bagli degil");

  ekranaYaz(false);
  blynkeGonder(false);
}

// ---------- BLYNK OLAYLARI ----------
// Buluta bağlanınca cihazdaki güncel durumu panele gönder
BLYNK_CONNECTED() {
  Blynk.virtualWrite(V2, fanAcik ? 1 : 0);
  Blynk.virtualWrite(V3, manuelMod ? 1 : 0);
  Blynk.virtualWrite(V4, ESIK);
  blynkeGonder(true);
}

// Telefondan fan anahtarına basılınca: manuel moda geç ve fanı ayarla
BLYNK_WRITE(V2) {
  manuelFan = (param.asInt() == 1);
  if (!manuelMod) {
    manuelMod = true;
    Blynk.virtualWrite(V3, 1);
  }
  kontrolEt();
}

// Mod anahtarı: 0 = otomatik, 1 = manuel
BLYNK_WRITE(V3) {
  manuelMod = (param.asInt() == 1);
  if (manuelMod) manuelFan = fanAcik;   // manuele geçince fan olduğu gibi kalsın
  kontrolEt();
}

// Eşik kaydırıcısı
BLYNK_WRITE(V4) {
  float yeni = param.asFloat();
  if (yeni < 20) yeni = 20;
  if (yeni > 40) yeni = 40;
  ESIK = yeni;
  Serial.print("Yeni esik: ");
  Serial.println(ESIK, 1);
  kontrolEt();
}

// ---------- KURULUM ----------
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("Sicaklik kontrollu fan (Blynk) basliyor...");

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH);   // açılışta fan kapalı
  fanAcik = false;

  dht.begin();

  Wire.begin(21, 22);
  ekranVar = ekran.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  if (ekranVar) {
    ekran.clearDisplay();
    ekran.setTextSize(1);
    ekran.setTextColor(SSD1306_WHITE);
    ekran.setCursor(0, 24);
    ekran.println("WiFi'a baglaniyor...");
    ekran.display();
  }

  // Wi-Fi'a bağlan (en fazla 10 saniye bekle, olmazsa internetsiz devam et)
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_ADI, WIFI_SIFRE);
  Serial.print("WiFi'a baglaniyor");
  unsigned long baslangic = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - baslangic < 10000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi baglandi, IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi baglanamadi, internetsiz (otomatik) devam ediliyor.");
  }
  sonWifiDeneme = millis();

  Blynk.config(BLYNK_AUTH_TOKEN);
  if (WiFi.status() == WL_CONNECTED) Blynk.connect(5000);

  timer.setInterval(2000L, sensorOku);
}

// ---------- ANA DÖNGÜ ----------
void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    Blynk.run();
  } else if (millis() - sonWifiDeneme > 15000) {
    // Wi-Fi koptuysa 15 saniyede bir tekrar dene
    sonWifiDeneme = millis();
    Serial.println("WiFi yok, tekrar deneniyor...");
    WiFi.disconnect();
    WiFi.begin(WIFI_ADI, WIFI_SIFRE);
  }
  timer.run();
}
