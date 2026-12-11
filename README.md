# STM32 CAN Bus — 3 Düğümlü Araç İçi İletişim Sistemi

Üç STM32F103C8T6 (Blue Pill) düğümünün **500 kbps CAN Bus** üzerinden haberleştiği, araç içi iletişimi modelleyen bir gömülü sistem projesi. Sensör düğümü mesafeyi ölçer, fren düğümü fren durumunu bildirir, LED düğümü bu iki bilgiyi birleştirip görsel uyarı verir.

![Sistem şeması](docs/proje_semasi.svg)

## Özellikler

- Tek CAN hattına bağlı 3 düğüm, 500 kbps, 11 bit standart ID
- **ID ile önceliklendirme:** Fren mesajı (`0x010`), arbitrasyonda mesafe mesajını (`0x100`) her zaman geçer
- **Donanım filtresi:** LED düğümü yalnızca `0x100` ve `0x010` ID'li mesajları kabul eder
- **Kesme tabanlı alım:** `HAL_CAN_RxFifo0MsgPendingCallback`
- **Fail-safe:** 500 ms boyunca mesaj gelmezse LED'ler söner
- Fren butonunda 20 ms yazılımsal debounce
- Her düğümde PC13 heartbeat LED'i

## Donanım

| Bileşen | Adet | Açıklama |
|---|---|---|
| STM32F103C8T6 (Blue Pill) | 3 | 72 MHz Cortex-M3 |
| MCP2551 | 3 | Yüksek hızlı CAN transceiver |
| HC-SR04 | 1 | Ultrasonik mesafe sensörü (2–400 cm) |
| Taktil buton | 1 | Fren simülasyonu |
| LED + 330 Ω | 4 | Mesafe / fren göstergesi |
| 120 Ω direnç | 2 | Hat başı ve sonu sonlandırma |

## Sistem Mimarisi

```
┌──────────────┐     ┌──────────────┐     ┌──────────────────┐
│ NODE1 Sensör │     │ NODE3 Fren   │     │ NODE4 LED        │
│ HC-SR04      │     │ Buton        │     │ 4× LED           │
│ TX: 0x100    │     │ TX: 0x010    │     │ RX: 0x100, 0x010 │
└──────┬───────┘     └──────┬───────┘     └────────┬─────────┘
       │                    │                      │
───────┴────────────────────┴──────────────────────┴───────
  [120 Ω]              CAN BUS — 500 kbps            [120 Ω]
```

| CAN ID | Gönderen | DLC | Veri | Periyot |
|---|---|---|---|---|
| `0x010` | NODE3 | 1 | `0x00` bırakıldı / `0x01` basılı | 50 ms |
| `0x100` | NODE1 | 2 | Mesafe (cm), big-endian | 50 ms |

**NODE4 davranışı** (öncelik sırasıyla):

1. **Fren basılı:** 4 LED birlikte yanıp söner (dörtlü flaşör).
2. **Mesafe verisi güncel:** LED'ler mesafeye göre kademeli yanar.
3. **Zaman aşımı (500 ms):** Tüm LED'ler söner.

| Mesafe | LED1 | LED2 | LED3 | LED4 |
|---|:-:|:-:|:-:|:-:|
| > 40 cm | ○ | ○ | ○ | ○ |
| ≤ 40 cm | ● | ○ | ○ | ○ |
| ≤ 30 cm | ● | ● | ○ | ○ |
| ≤ 20 cm | ● | ● | ● | ○ |
| ≤ 10 cm | ● | ● | ● | ● |

## Pin Bağlantıları

| Düğüm | Pin | Bağlantı |
|---|---|---|
| Hepsi | PB8 | CAN_RX ← MCP2551 RXD (AFIO remap) |
| Hepsi | PB9 | CAN_TX → MCP2551 TXD (AFIO remap) |
| Hepsi | PC13 | Heartbeat LED |
| NODE1 | PA0 / PA1 | HC-SR04 TRIG / ECHO |
| NODE3 | PA0 | Fren butonu (dahili pull-up) |
| NODE4 | PA0–PA3 | LED1–LED4 (330 Ω seri) |

MCP2551'in RS pini GND'ye bağlıdır (yüksek hız modu). CAN pinleri USB ile çakışmaması için PA11/PA12 yerine PB8/PB9'a taşınmıştır.

## CAN Bit Zamanlaması

| Parametre | Değer |
|---|---|
| APB1 saati | 36 MHz |
| Prescaler | 4 |
| BS1 / BS2 / SJW | 13 / 4 / 1 TQ |
| Bit hızı | 36 MHz / 4 / (1 + 13 + 4) = **500 kbps** |
| Örnekleme noktası | %77,8 |

## Klasör Yapısı

```
├── firmware/
│   ├── node1_sensor/   NODE1: HC-SR04 ölçümü, CAN TX (0x100)
│   ├── NODE3_FREN/     NODE3: fren butonu, CAN TX (0x010)
│   └── NODE4_LED/      NODE4: LED gösterge, CAN RX (0x100, 0x010)
└── docs/
    ├── CAN_Bus_Proje_Raporu.md
    ├── CAN Bus Tabanlı Çok Düğümlü Araç İçi İletişim Sistemi.docx
    └── proje_semasi.svg
```

## Derleme ve Yükleme

1. STM32CubeIDE'de **File → Import → General → Existing Projects into Workspace** adımlarını izle.
2. `firmware/` altındaki düğüm klasörünü seç.
3. Projeyi derle, ardından ST-Link ile ilgili Blue Pill'e yükle. Her düğüm ayrı bir karta yüklenir.

İlk **Run** sırasında STM32CubeIDE yeni bir hata ayıklama yapılandırması oluşturur.

## Karşılaşılan Sorunlar

- **CAN mesajları ulaşmıyordu:** CANH = 3,1 V, CANL = 1,86 V ölçüldü ve hattın sürekli hata durumunda olduğu görüldü. Sorunun kaynağı, bir MCP2551'in RS pininin GND'ye bağlı olmamasıydı. Bu yüzden transceiver bekleme modunda kalıyor ve ACK üretemiyordu. RS pini GND'ye bağlanınca iletişim kuruldu.
- **"Çalışıyor mu, takıldı mı?" ayrımı:** Ana döngüye 500 ms periyotlu heartbeat eklendi. Böylece mesaj almayan bir MCU, açılışta takılan bir MCU'dan ayırt edilebildi.

## Ayrıntılı Rapor

Donanım, yazılım tasarımı ve test sonuçları [proje raporunda](docs/CAN_Bus_Proje_Raporu.md) anlatılıyor. Raporun Word sürümü [burada](<docs/CAN Bus Tabanlı Çok Düğümlü Araç İçi İletişim Sistemi.docx>).

---

**Hazırlayan:** Furkan Mutlu Özmen, Ankara Üniversitesi Elektrik-Elektronik Mühendisliği
**Ders:** Gömülü Sistemler / Mikrodenetleyici Uygulamaları, Haziran 2026
