# EcoLight IoT — Gün Işığı, Hareket ve Sıcaklığa Duyarlı Akıllı Aydınlatma ve Konfor İzleme Sistemi

**Balıkesir Üniversitesi — Bilgisayar Mühendisliği Bölümü**  
**Gömülü Sistemler Final Projesi (2026–2027 Güz)**  
**Öğrenci:** Muhammet Onur Özdemir (`202213709063`)

## Proje Özeti
Bu proje, ESP32-WROOM-32 mikrodenetleyicisi kullanarak çalışma ortamlarında gün ışığı hasadı, hareket tabanlı otomatik aydınlatma kısma (PWM) ve sıcaklığa bağlı havalandırma kontrolü gerçekleştiren bir Nesnelerin İnterneti (IoT) gömülü sistemidir.

### Dersin 5 Zorunlu Bileşeni
1. **Sensörler (3 Adet):** HC-SR501 PIR Hareket Sensörü (`GPIO 27`), LDR Gün Işığı Sensörü (`GPIO 34 / ADC1`), DHT22 Sıcaklık ve Nem Sensörü (`GPIO 4`)
2. **Aktüatörler (2 Adet):** PWM Kontrollü Aydınlatma LED'i / MOSFET (`GPIO 5`), 5 V Röle + Mini Fan (`GPIO 18`)
3. **Kablosuz Bağlantı & IoT Protokolü:** ESP32 Dahili Wi-Fi + MQTT v3.1.1 (`broker.hivemq.com`)
4. **İzleme Paneli:** Tarayıcıdan doğrudan çalışan canlı Web MQTT Paneli (`panel.html`) veya Node-RED Dashboard
5. **Kesme ve Zamanlayıcı:** PIR için Harici Donanım Kesmesi (`attachInterrupt` + `IRAM_ATTR`) ve 2,0 s periyotlu Donanım Zamanlayıcısı (`hw_timer_t`)

## Canlı Wokwi Simülasyonu
Projeyi kurulum yapmadan doğrudan tarayıcıda çalıştırmak için:
- **Wokwi Canlı Devre:** https://wokwi.com/projects/484914297662655489

## Hızlı Çalıştırma (Wokwi Simülasyonu + Canlı Panel)
1. Yukarıdaki [Wokwi simülasyon bağlantısını](https://wokwi.com/projects/484914297662655489) açıp yeşil **Play** (Başlat) düğmesine basın (veya yeni bir ESP32 Arduino projesine `sketch.ino`, `diagram.json` ve `libraries.txt` dosyalarını yapıştırın).
2. Bilgisayarınızda `panel.html` dosyasına çift tıklayıp tarayıcıda açın; panel otomatik olarak `broker.hivemq.com` üzerinden Wokwi'deki ESP32'ye canlı bağlanacaktır.

## Depo Yapısı
- `sketch.ino`: ESP32 gömülü yazılımı (ISR, Timer, PWM kontrolü ve MQTT)
- `diagram.json`: Wokwi devre bağlantı şeması
- `libraries.txt`: Gerekli Arduino kütüphaneleri (`PubSubClient`, `DHT sensor library`, `Adafruit Unified Sensor`)
- `panel.html`: Kurulum gerektirmeyen canlı MQTT Web izleme ve uzaktan kontrol paneli
- `docs/`: Sistem blok diyagramı ve devre şeması görselleri

## Sistem Blok Diyagramı ve Devre Şeması

![Sistem Blok Diyagramı](docs/sistem_blok_diyagrami.png)

![Devre Şeması](docs/devre_semasi.png)
