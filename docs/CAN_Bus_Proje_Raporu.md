# CAN Bus Tabanlı Çok Düğümlü Araç İçi İletişim Sistemi

**Ders:** Gömülü Sistemler / Mikrodenetleyici Uygulamaları  
**Tarih:** Haziran 2026  

---

## İçindekiler

1. Giriş
2. Amaç ve Kapsam
3. Kullanılan Donanım
4. Sistem Mimarisi
5. CAN Bus Konfigürasyonu
6. Yazılım Tasarımı
7. Test ve Sonuçlar
8. Karşılaşılan Sorunlar ve Çözümleri
9. Sonuç
10. Kaynaklar

---

## 1. Giriş

Controller Area Network (CAN), 1986 yılında Robert Bosch GmbH tarafından araç içi elektronik birimlerin birbirleriyle güvenilir biçimde haberleşmesi amacıyla geliştirilmiş bir seri iletişim protokolüdür. Bugün otomotiv sektöründe motor kontrol ünitesi (ECU), ABS, airbag, klima ve gösterge paneli gibi onlarca birim CAN bus üzerinden iletişim kurmaktadır.

Bu projede CAN protokolünün temel özellikleri; üç ayrı STM32F103C8T6 mikrodenetleyici tabanlı düğüm kullanılarak gerçek bir uygulama üzerinde incelenmiştir. Sistem; mesafe ölçümü, fren durumu algılama ve görsel uyarı gösterimi işlevlerini CAN bus aracılığıyla birbirine bağlı düğümlere dağıtarak gerçekleştirmektedir.

---

## 2. Amaç ve Kapsam

Projenin amacı:

- CAN bus protokolünü gerçek donanım üzerinde uygulamak,
- Çok düğümlü bir sistemde mesaj önceliklendirmesini (arbitrasyon) gözlemlemek,
- STM32 HAL kütüphanesi ile CAN çevre birimi başlatma, filtre yapılandırma ve kesme tabanlı alım işlemlerini öğrenmek,
- Donanım katmanında diferansiyel sinyal iletişiminin (CANH/CANL) önemini kavramaktır.

---

## 3. Kullanılan Donanım

| Bileşen | Miktar | Açıklama |
|---|---|---|
| STM32F103C8T6 (Blue Pill) | 3 | 72 MHz Cortex-M3, 64KB Flash |
| MCP2551 | 3 | CAN bus transceiver, 1 Mbit/s |
| HC-SR04 | 1 | Ultrasonik mesafe sensörü, 2–400 cm |
| Taktil buton | 1 | Fren simülasyonu |
| LED (kırmızı) | 4 | Mesafe/fren göstergesi |
| Direnç 330Ω | 4 | LED seri direnci |
| Direnç 120Ω | 2 | CAN bus terminasyon |
| Breadboard + kablo | — | Bağlantı |

### 3.1 STM32F103C8T6 (Blue Pill)

ARM Cortex-M3 çekirdeğine sahip, maksimum 72 MHz'de çalışabilen mikrodenetleyicidir. Dahili PLL ile 8 MHz HSE kristalinden 72 MHz sistem saati elde edilmiştir. CAN1 çevre birimi APB1 veri yoluna (36 MHz) bağlıdır. CAN pinleri varsayılan olarak PA11/PA12 olmasına karşın, projede AFIO remap özelliği kullanılarak **PB8 (RX)** ve **PB9 (TX)** pinlerine taşınmıştır; böylece USB ile çakışma engellenmiştir.

### 3.2 MCP2551 CAN Transceiver

Mikrodenetleyicinin CMOS seviyesindeki TX/RX sinyallerini, CAN standardının gerektirdiği diferansiyel CANH/CANL sinyallerine dönüştürür. RS (Slope Control) pini GND'e bağlanarak yüksek hız modunda çalıştırılmıştır. RS pinin açık (float) bırakılması durumunda transceiver bekleme moduna girmekte ve iletişim gerçekleşememektedir.

### 3.3 HC-SR04 Ultrasonik Sensör

TRIG pinine 10 µs'lik bir darbe gönderildiğinde 8 adet 40 kHz ultrasonik ses darbesi yayarak ECHO pininde yansıma süresine orantılı bir sinyal üretir. Mesafe hesabı şu formülle yapılır:

```
mesafe (cm) = darbe_süresi (µs) / 58
```

Sensörün çalışma gerilimi 5V olup ölçüm aralığı 2–400 cm'dir.

---

## 4. Sistem Mimarisi

Sistem, tek bir CAN bus hattına bağlı üç düğümden oluşmaktadır:

```
┌─────────────────┐     ┌─────────────────┐     ┌─────────────────┐
│   NODE1         │     │   NODE3         │     │   NODE4         │
│   Sensör        │     │   Fren          │     │   LED           │
│                 │     │                 │     │                 │
│ HC-SR04         │     │ Fren Butonu     │     │ 4x LED          │
│ STM32F103       │     │ STM32F103       │     │ STM32F103       │
│ MCP2551         │     │ MCP2551         │     │ MCP2551         │
│ TX: ID=0x100    │     │ TX: ID=0x010    │     │ RX: 0x100,0x010 │
└────────┬────────┘     └────────┬────────┘     └────────┬────────┘
         │                       │                       │
─────────┴───────────────────────┴───────────────────────┴─────────
                        CAN BUS — 500 kbps
         │                                                         │
       [120Ω]                                                    [120Ω]
```

**Mesaj Yapısı:**

| CAN ID | Gönderen | DLC | Veri | Açıklama |
|--------|----------|-----|------|----------|
| 0x010 | NODE3 | 1 byte | 0x00 / 0x01 | Fren: basılı değil / basılı |
| 0x100 | NODE1 | 2 byte | MSB, LSB | Mesafe (cm), big-endian |

ID değeri küçük olan mesaj CAN arbitrasyon mekanizması gereği daha yüksek önceliğe sahiptir. Dolayısıyla fren mesajı (0x010), mesafe mesajına (0x100) göre her zaman önce iletilir.

---

## 5. CAN Bus Konfigürasyonu

### 5.1 Bit Zamanlama

Tüm düğümlerde aynı bit hızı yapılandırması kullanılmıştır:

| Parametre | Değer |
|-----------|-------|
| APB1 saati | 36 MHz |
| Baud Rate Prescaler | 4 |
| Zaman kuantumu (TQ) | 1 / (36 MHz / 4) ≈ 111 ns |
| BS1 (Bit Segment 1) | 13 TQ |
| BS2 (Bit Segment 2) | 4 TQ |
| SJW | 1 TQ |
| **Bit hızı** | **36 MHz / 4 / (1+13+4) = 500 kbps** |

Örnekleme noktası: (1 + 13) / 18 = **%77.8** — CAN standardının önerdiği %75–80 aralığında.

### 5.2 CAN Filtresi (NODE4)

NODE4 yalnızca 0x100 ve 0x010 ID'li mesajları kabul etmektedir. 32-bit mask modunda iki ayrı filtre bankası yapılandırılmıştır:

```c
/* Bank 0: ID = 0x100 */
f.FilterIdHigh     = 0x100 << 5;   // = 0x2000
f.FilterMaskIdHigh = 0x7FF << 5;   // = 0xFFE0 → tam eşleşme

/* Bank 1: ID = 0x010 */
f.FilterIdHigh     = 0x010 << 5;   // = 0x0200
f.FilterMaskIdHigh = 0x7FF << 5;   // tam eşleşme
```

32-bit modunda standart ID, filtre kaydının bit[31:21] konumuna yerleşmektedir. HAL kütüphanesi `FilterIdHigh` değerini 16 bitlik üst yarıya yazdığından, ID değeri 5 bit sola kaydırılarak `FilterIdHigh`'a atanmaktadır.

---

## 6. Yazılım Tasarımı

Tüm düğümler STM32 HAL kütüphanesi kullanılarak geliştirilmiştir. Sistem saati 72 MHz'e (PLL × 9, HSE 8 MHz) yapılandırılmış, CAN pinleri AFIO remap ile PB8/PB9'a yönlendirilmiştir.

### 6.1 NODE1 — Sensör Düğümü

NODE1, HC-SR04 sensörünü 50 ms aralıklarla sorgular ve ölçülen mesafeyi CAN üzerinden yayınlar.

**Mesafe ölçümü** TIM2 donanım zamanlayıcısı ile mikrosaniye çözünürlüğünde gerçekleştirilir:

```c
static uint16_t HC_SR04_Measure(void)
{
    // 10 µs TRIG darbesi
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_SET);
    delay_us(10);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);

    // ECHO yükselen kenar beklenir
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_RESET)
        if (HAL_GetTick() - t_start > 30) return 999; // timeout

    // ECHO darbe süresi ölçülür
    __HAL_TIM_SET_COUNTER(&htim2, 0);
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_SET)
        if (__HAL_TIM_GET_COUNTER(&htim2) > 30000) return 999;

    return (uint16_t)(__HAL_TIM_GET_COUNTER(&htim2) / 58);
}
```

Ölçüm 999 döndürürse sensör menzil dışı veya bağlantı hatası anlamına gelir. CAN mesajı iki bayt olarak big-endian biçimde iletilir:

```c
data[0] = (uint8_t)(cm >> 8);
data[1] = (uint8_t)(cm & 0xFF);
```

### 6.2 NODE3 — Fren Düğümü

NODE3, PA0 pinine bağlı butonu dahili pull-up direnci etkin biçimde okur. Titreşim (debounce) problemi yazılımsal olarak çözülmüştür: buton durumu 20 ms boyunca değişmeden kalırsa geçerli kabul edilir.

```c
uint8_t curr = (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_RESET) ? 1 : 0;
if (curr != raw) { raw = curr; last_change = now; }
if (now - last_change >= DEBOUNCE_MS) stable = raw;
```

Kararlı durum her 50 ms'de bir CAN üzerinden yayınlanır (ID: 0x010, 1 byte).

### 6.3 NODE4 — LED Gösterge Düğümü

NODE4 kesme tabanlı CAN alımı kullanmaktadır. `HAL_CAN_RxFifo0MsgPendingCallback` içinde gelen mesaj ID'sine göre ilgili global değişkenler güncellenir.

Ana döngü iki mesajın tazeliğini (500 ms zaman aşımı) kontrol ederek LED durumunu belirler:

**Öncelik 1 — Fren aktif:** Tüm LED'ler 250 ms periyotla birlikte yanıp söner (hazard efekti).

**Öncelik 2 — Mesafe taze:** LED'ler mesafeye göre basamak (ladder) modunda yanar:

| Mesafe | LED1 | LED2 | LED3 | LED4 |
|--------|------|------|------|------|
| ≤ 40 cm | ● | ○ | ○ | ○ |
| ≤ 30 cm | ● | ● | ○ | ○ |
| ≤ 20 cm | ● | ● | ● | ○ |
| ≤ 10 cm | ● | ● | ● | ● |
| > 40 cm | ○ | ○ | ○ | ○ |

**Öncelik 3 — Zaman aşımı:** Hiçbir mesaj gelmezse tüm LED'ler söner.

Kesme ve ana döngü arasında paylaşılan değişkenler `volatile` ile tanımlanmış, atomik erişim için `__disable_irq()` / `__enable_irq()` çifti kullanılmıştır:

```c
__disable_irq();
cm         = g_rx_cm;
brake      = g_brake;
cm_tick    = g_rx_cm_tick;
brake_tick = g_rx_brake_tick;
__enable_irq();
```

---

## 7. Test ve Sonuçlar

### 7.1 Beklenti

| Test | Beklenen Davranış |
|------|-------------------|
| Nesne yaklaşır (≤ 40 cm) | LED1 yanar |
| Nesne yaklaşır (≤ 10 cm) | LED1–4 hepsi yanar |
| Fren butonu basılır | Tüm LED'ler 4 Hz'de yanıp söner |
| Fren bırakılır | Mesafe göstergesi devam eder |
| CAN bağlantısı kesilir | 500 ms sonra LED'ler söner |
| NODE1/3 çalışıyor, NODE4 kapalı | PC13 heartbeat 0.5 Hz'de yanıp söner |

### 7.2 Gözlemler

- Tüm düğümlerde PC13 heartbeat LED'i 0.5 Hz'de düzenli yanıp sönerek mikrodenetleyicilerin çalıştığını doğrulamıştır.
- NODE1 her 50 ms'de CAN mesajı iletirken, NODE4 her alınan mesajda LED durumunu güncellemektedir.
- CAN bus'tan bir düğüm çıkarıldığında, NODE4 500 ms sonra zaman aşımı tespit ederek LED'leri söndürmüştür.
- Fren butonu basıldığında hazard modunun mesafe göstergesine göre öncelikli çalıştığı doğrulanmıştır.

---

## 8. Karşılaşılan Sorunlar ve Çözümleri

### 8.1 NODE4 LED'inin Sürekli Yanık Kalması

**Sorun:** İlk çalıştırmada NODE4'ün PC13 LED'i sürekli yanık kalmakta, harici LED'ler çalışmamaktaydı.

**Analiz:** PC13, GPIO başlatma sırasında LOW (LED açık, aktif-low) olarak ayarlanmakta, ancak yalnızca CAN mesajı alındığında toggle edilmekteydi. CAN mesajı alınmadığı için LED ilk konumunda kalmaktaydı.

**Çözüm:** Ana döngüye 500 ms periyotlu heartbeat toggle eklendi. Bu sayede "MCU çalışıyor fakat mesaj almıyor" durumu, "MCU başlangıçta takıldı" durumundan ayırt edildi.

### 8.2 CAN İletişiminin Çalışmaması

**Sorun:** Heartbeat çalışmasına rağmen CAN mesajları NODE4'e ulaşmıyordu. Pass-all filtre ile test edilmesine karşın GPIOA LED'leri tepki vermedi.

**Analiz:** CANH = 3.1 V, CANL = 1.86 V olarak ölçüldü. Diferansiyel gerilim (1.24 V) beklenen dominant geriliminin (2 V) altındaydı. Bus üzerinde sürekli bir hata döngüsü (error passive) bulunduğu anlaşıldı.

**Kök Neden:** Donanımsal bir bağlantı hatası tespit edildi. MCP2551 transceiver'larından birinin RS pini GND'e bağlı değildi; bu durum transceiveri standby modunda tutarak bus üzerinde ACK üretilmesini engelliyordu. ACK alınamayan düğümler sürekli yeniden iletim deneyerek hata sayacını artırmaktaydı.

**Çözüm:** RS pini GND'e bağlandı ve iletişim sağlandı.

### 8.3 Terminasyon Direncinin Önemi

CAN bus'ta 120Ω terminasyon direnci; hat empedansını eşleştirir, sinyal yansımalarını önler ve bus'un recessive (pasif) durumunda doğru ortak mod gerilimini (≈ 2.5 V) sağlar. Tek veya eksik terminasyon durumunda bus üzerindeki gürültü artmakta ve iletişim hataları yaşanmaktadır.

---

## 9. Sonuç

Bu projede CAN protokolü, üç STM32F103 tabanlı düğüm üzerinde başarıyla uygulanmıştır. Proje sürecinde edinilen başlıca kazanımlar şunlardır:

- **Donanım katmanı:** MCP2551 transceiver'ının RS pini konfigürasyonu ve 120Ω terminasyon direncinin CAN bus güvenilirliği açısından kritik önemi gözlemlenmiştir.
- **Yazılım katmanı:** STM32 HAL ile CAN filtre yapılandırması, kesme tabanlı alım ve çok görevli paylaşılan değişken yönetimi uygulanmıştır.
- **Sistem tasarımı:** Mesaj ID'si ile önceliklendirme (0x010 > 0x100) ve zaman aşımı mekanizması ile hata yönetimi gerçekleştirilmiştir.

CAN protokolünün diferansiyel sinyal yapısı, gürültüye karşı yüksek bağışıklık sağlamakta; mesaj önceliklendirme ve hata tespiti özellikleri ise endüstriyel ve otomotiv uygulamalarındaki yaygınlığını açıklamaktadır.

---

## 10. Kaynaklar

1. STMicroelectronics, *RM0008 Reference Manual — STM32F101xx, STM32F102xx, STM32F103xx*, Rev. 21.
2. STMicroelectronics, *STM32F10x HAL and Low-Layer Drivers User Manual (UM1850)*.
3. Microchip Technology, *MCP2551 High-Speed CAN Transceiver Datasheet*, DS21667E.
4. Robert Bosch GmbH, *CAN Specification Version 2.0*, 1991.
5. Texas Instruments, *Introduction to the Controller Area Network (CAN)*, Application Report SLOA101B.
