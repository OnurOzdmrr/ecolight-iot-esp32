/*
 * BALIKESİR ÜNİVERSİTESİ - BİLGİSAYAR MÜHENDİSLİĞİ BÖLÜMÜ
 * GÖMÜLÜ SİSTEMLER FİNAL PROJESİ (Bireysel - Örnek Proje #15 Uyarlaması)
 *
 * Proje Adı: Gün Işığı, Hareket ve Sıcaklığa Duyarlı Akıllı Çalışma Odası
 *            Aydınlatma ve Konfor İzleme Sistemi
 *
 * 5 Zorunlu Bileşen Karşılığı:
 *  1) En az 2 Sensör       : PIR Hareket Sensörü (HC-SR501), LDR Işık Sensörü, DHT22 Sıcaklık/Nem
 *  2) En az 1 Aktüatör     : PWM Kontrollü Aydınlatma LED'i (GPIO 5) + Röle/Fan (GPIO 18)
 *  3) Kablosuz + IoT       : ESP32 Dahili Wi-Fi + MQTT Protokolü (broker.hivemq.com)
 *  4) İzleme Paneli        : Node-RED / MQTT Dash / HiveMQ Web İstemcisi (JSON + Topic yapısı)
 *  5) Kesme ve Zamanlayıcı :
 *     - Harici Donanım Kesmesi (attachInterrupt - IRAM_ATTR): PIR hareket algılama için
 *     - Donanım Zamanlayıcısı (hw_timer_t / esp_timer): 2 saniyede bir periyodik okuma ve zaman aşımı sayacı
 */

#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

// -------------------- PİN TANIMLAMALARI --------------------
#define PIN_PIR      27   // HC-SR501 PIR Sensörü (Harici Kesme Pini)
#define PIN_LDR      34   // LDR Analog Giriş Pini (ADC1_CH6)
#define PIN_DHT      4    // DHT22 Veri Pini
#define PIN_LED_PWM  5    // Aydınlatma LED'i / MOSFET Sürücü Pini (PWM)
#define PIN_RELAY    18   // Röle / Havalandırma Fanı Çıkış Pini

#define DHTTYPE      DHT22

// -------------------- AĞ VE MQTT AYARLARI --------------------
const char* WIFI_SSID     = "Wokwi-GUEST";       // Gerçek donanımda kendi Wi-Fi adınızı yazın
const char* WIFI_PASSWORD = "";                  // Gerçek donanımda Wi-Fi şifrenizi yazın
const char* MQTT_BROKER   = "broker.hivemq.com"; // Ücretsiz genel MQTT sunucusu
const int   MQTT_PORT     = 1883;

// MQTT Konu Başlıkları (Topics)
const char* TOPIC_TELEMETRY = "balikesir_gomulu/ecolight/telemetri"; // JSON tüm veriler
const char* TOPIC_LIGHT     = "balikesir_gomulu/ecolight/isik";
const char* TOPIC_TEMP      = "balikesir_gomulu/ecolight/sicaklik";
const char* TOPIC_MOTION    = "balikesir_gomulu/ecolight/hareket";
const char* TOPIC_PWM       = "balikesir_gomulu/ecolight/pwm";
const char* TOPIC_CMD_MODE  = "balikesir_gomulu/ecolight/kontrol/mod";  // "OTO" veya "MANUEL"
const char* TOPIC_CMD_PWM   = "balikesir_gomulu/ecolight/kontrol/pwm";  // "0" - "100"
const char* TOPIC_CMD_FAN   = "balikesir_gomulu/ecolight/kontrol/fan";  // "1" veya "0"

// -------------------- KESME VE ZAMANLAYICI DEĞİŞKENLERİ --------------------
volatile bool pirMotionTriggered = false;
volatile unsigned long lastMotionEpochSec = 0;
volatile bool timerTickFlag = false;
volatile unsigned long uptimeSeconds = 0;

hw_timer_t* periodicTimer = NULL;

// -------------------- SİSTEM DURUM DEĞİŞKENLERİ --------------------
bool autoMode = true;            // true: Otomatik mod, false: Panelden manuel kontrol
int  manualPwmPercent = 0;       // Manuel modda hedef parlaklık (%)
bool manualFanState = false;     // Manuel modda fan durumu

int   currentLightPercent = 0;   // Ortam gün ışığı seviyesi (%0 karanlık - %100 çok aydınlık)
float currentTempC = 0.0;        // Ortam sıcaklığı (°C)
float currentHumidity = 0.0;     // Ortam bağıl nemi (%)
bool  roomOccupied = false;      // Odada aktif hareket var mı?
int   appliedPwmPercent = 0;     // LED'e uygulanan güncel PWM oranı (%)
bool  fanActive = false;         // Fan/Röle aktif mi?
unsigned long savedEnergySeconds = 0; // Otomatik kapatma/kısma ile tasarruf edilen süre (sn)

const unsigned long MOTION_TIMEOUT_SEC = 30; // Hareket yoksa 30 sn sonra ışığı kapat (Sunumda hızlı test için 30 sn)
const float TEMP_THRESHOLD_C = 28.0;         // 28 °C üstünde fanı çalıştır

DHT dht(PIN_DHT, DHTTYPE);
WiFiClient espClient;
PubSubClient mqttClient(espClient);

// -------------------- 1) HARİCİ DONANIM KESMESİ (EXTERNAL INTERRUPT) --------------------
void IRAM_ATTR onPirMotionISR() {
  pirMotionTriggered = true;
  lastMotionEpochSec = uptimeSeconds;
}

// -------------------- 2) DONANIM ZAMANLAYICISI KESMESİ (TIMER ISR) --------------------
void IRAM_ATTR onPeriodicTimerISR() {
  uptimeSeconds += 2;
  timerTickFlag = true; // Ana döngüye 2 saniyelik periyodik okuma işareti ver
}

// -------------------- MQTT MESAJ GELDİĞİNDE ÇALIŞAN FONKSİYON --------------------
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  message.trim();

  Serial.printf("[MQTT KOMUT] Başlık: %s | Mesaj: %s\n", topic, message.c_str());

  String topicStr(topic);
  if (topicStr == TOPIC_CMD_MODE) {
    if (message.equalsIgnoreCase("MANUEL") || message == "0") {
      autoMode = false;
    } else {
      autoMode = true;
    }
  } else if (topicStr == TOPIC_CMD_PWM) {
    autoMode = false;
    manualPwmPercent = constrain(message.toInt(), 0, 100);
  } else if (topicStr == TOPIC_CMD_FAN) {
    autoMode = false;
    manualFanState = (message == "1" || message.equalsIgnoreCase("ON"));
  }
}

void connectWiFi() {
  Serial.print("Wi-Fi ağa bağlanılıyor: ");
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println("\nWi-Fi Bağlandı! IP Adresi: " + WiFi.localIP().toString());
}

void reconnectMQTT() {
  if (mqttClient.connected()) return;

  Serial.print("MQTT Broker'a bağlanılıyor...");
  String clientId = "BAUN-EcoLight-" + String(random(1000, 9999));
  if (mqttClient.connect(clientId.c_str())) {
    Serial.println(" Bağlandı!");
    mqttClient.subscribe(TOPIC_CMD_MODE);
    mqttClient.subscribe(TOPIC_CMD_PWM);
    mqttClient.subscribe(TOPIC_CMD_FAN);
  } else {
    Serial.printf(" Başarısız (rc=%d).\n", mqttClient.state());
  }
}

void setLedBrightnessPercent(int percent) {
  appliedPwmPercent = constrain(percent, 0, 100);
  int dutyCycle = map(appliedPwmPercent, 0, 100, 0, 255);
  analogWrite(PIN_LED_PWM, dutyCycle);
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("====================================================");
  Serial.println(" BALIKESİR ÜNİVERSİTESİ - GÖMÜLÜ SİSTEMLER PROJESİ ");
  Serial.println(" Akıllı Aydınlatma ve Konfor İzleme Sistemi Başladı ");
  Serial.println("====================================================");

  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_LDR, INPUT);
  pinMode(PIN_LED_PWM, OUTPUT);
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, LOW);

  dht.begin();

  // 1) Harici Donanım Kesmesi Kurulumu (PIR yükseldiğinde anında tetiklenir)
  attachInterrupt(digitalPinToInterrupt(PIN_PIR), onPirMotionISR, RISING);

  // 2) Donanım Zamanlayıcısı Kurulumu (Her 2 saniyede bir tetiklenir)
  // Not: ESP32 Arduino Core 3.x ve 2.x uyumluluğu için timerBegin kontrolü
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
  periodicTimer = timerBegin(1000000); // 1 MHz (1 us çözünürlük)
  timerAttachInterrupt(periodicTimer, &onPeriodicTimerISR);
  timerAlarm(periodicTimer, 2000000, true, 0); // 2.000.000 us = 2 saniye
#else
  periodicTimer = timerBegin(0, 80, true); // 80 MHz / 80 = 1 MHz
  timerAttachInterrupt(periodicTimer, &onPeriodicTimerISR, true);
  timerAlarmWrite(periodicTimer, 2000000, true); // 2 saniye
  timerAlarmEnable(periodicTimer);
#endif

  connectWiFi();
  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(mqttCallback);
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!mqttClient.connected()) {
      reconnectMQTT();
    }
    mqttClient.loop();
  }

  // PIR Kesmesi tetiklendiyse anında işle
  if (pirMotionTriggered) {
    pirMotionTriggered = false;
    roomOccupied = true;
    Serial.println("[KESME - ISR] PIR Hareket Algılandı! Oda durumu: DOLU");
  }

  // Donanım Zamanlayıcısı (2 saniyede bir) bayrağı kaldırdıysa sensörleri oku ve kontrol et
  if (timerTickFlag) {
    timerTickFlag = false;

    // 1. LDR Gün Işığı Okuması (ESP32 12-bit ADC: 0..4095)
    int rawAdc = analogRead(PIN_LDR);
    // Wokwi LDR modülünde düşük ADC yüksek ışık anlamına gelebilir; 0-100% aralığına ölçekliyoruz:
    currentLightPercent = map(rawAdc, 4095, 0, 0, 100);
    currentLightPercent = constrain(currentLightPercent, 0, 100);

    // 2. DHT22 Sıcaklık ve Nem Okuması
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      currentTempC = t;
      currentHumidity = h;
    }

    // 3. Hareket Zaman Aşımı Kontrolü
    if (digitalRead(PIN_PIR) == HIGH) {
      lastMotionEpochSec = uptimeSeconds;
      roomOccupied = true;
    } else if ((uptimeSeconds - lastMotionEpochSec) >= MOTION_TIMEOUT_SEC) {
      roomOccupied = false;
    }

    // 4. Kontrol Algoritması (Otomatik veya Manuel Mod)
    if (autoMode) {
      if (roomOccupied) {
        // Gün ışığı %80'in üzerindeyse LED'e ihtiyaç yok (%0), karanlıksa ters orantılı PWM ver
        if (currentLightPercent >= 80) {
          setLedBrightnessPercent(0);
          savedEnergySeconds += 2;
        } else {
          int targetPwm = map(currentLightPercent, 0, 80, 100, 15);
          setLedBrightnessPercent(targetPwm);
          if (targetPwm < 100) savedEnergySeconds += 1;
        }
      } else {
        // Odada kimse yoksa ışığı tamamen kapat -> Enerji tasarrufu
        setLedBrightnessPercent(0);
        savedEnergySeconds += 2;
      }

      // Sıcaklık eşik değeri aşılırsa fanı/röleyi aç
      fanActive = (currentTempC >= TEMP_THRESHOLD_C);
      digitalWrite(PIN_RELAY, fanActive ? HIGH : LOW);
    } else {
      // Panelden Manuel Mod
      setLedBrightnessPercent(manualPwmPercent);
      fanActive = manualFanState;
      digitalWrite(PIN_RELAY, fanActive ? HIGH : LOW);
    }

    // 5. Seri Port ve MQTT Telemetri Yayını
    char jsonPayload[256];
    snprintf(
      jsonPayload, sizeof(jsonPayload),
      "{\"mod\":\"%s\",\"hareket\":%d,\"gun_isigi_yuzde\":%d,\"led_pwm_yuzde\":%d,\"sicaklik\":%.1f,\"nem\":%.1f,\"fan\":%d,\"tasarruf_sn\":%lu}",
      autoMode ? "OTOMATIK" : "MANUEL",
      roomOccupied ? 1 : 0,
      currentLightPercent,
      appliedPwmPercent,
      currentTempC,
      currentHumidity,
      fanActive ? 1 : 0,
      savedEnergySeconds
    );

    Serial.println(jsonPayload);

    if (mqttClient.connected()) {
      mqttClient.publish(TOPIC_TELEMETRY, jsonPayload);
      mqttClient.publish(TOPIC_LIGHT, String(currentLightPercent).c_str());
      mqttClient.publish(TOPIC_TEMP, String(currentTempC, 1).c_str());
      mqttClient.publish(TOPIC_MOTION, roomOccupied ? "1" : "0");
      mqttClient.publish(TOPIC_PWM, String(appliedPwmPercent).c_str());
    }
  }
}
