# WAV Стереоаудіоплеєр на ESP32-S3

WAV Стереоаудіоплеєр на базі **ESP32-S3-DevKitC-1 (N16R8)** з апаратним I2S ЦАП **PCM5102A**, підсилювачем класу D **PAM8403**, OLED-дисплеєм **SSD1306 (128×64)**, модулем **MicroSD (SPI/FAT32)** та керуванням через енкодер **KY-040** і тактову кнопку.

> **Демонстрація роботи:** [Відеодемо на Google Drive](https://drive.google.com/file/d/1KKyjeVQnYsmlcVR4Ze5OmiLOmGgf1B-D/view?usp=drive_link)

---

## Основні можливості

- **Відтворення нестиснутого аудіо (PCM WAV):** парсинг заголовків за ідентифікаторами чанків (`RIFF`, `fmt `, `data`) з підтримкою частот дискретизації **8 – 48 кГц** (16-біт, моно/стерео).
- **Чистий звуковий тракт:** вивід через 32-бітний I2S інтерфейс на ЦАП **PCM5102A** та підсилювач **PAM8403**.
- **Плавне регулювання гучності (DSP):** програмне масштабування з експоненційним згладжуванням (`VOLUME_SMOOTH_ALPHA = 0.002f`) для усунення клацань при обертанні енкодера та обмеженням максимального підсилення (`VOLUME_MAX_GAIN = 0.10f`) для запобігання кліпінгу PAM8403.
- **Zero-allocation у потоці відтворення:** усі аудіобуфери (`6 × 4096 байт`) попередньо виділяються у внутрішній DMA-сумісній SRAM (`MALLOC_CAP_DMA`).
- **Двоядерна архітектура FreeRTOS:** чітке розділення читання з SD-карти (Core 0), реального часу DSP + I2S DMA (Core 1) та інтерфейсу користувача (Core 0).
- **OLED-інтерфейс та індикація:** відображення статусу, назви треку, прогрес-бару часу, номера треку в плейлисті та рівня гучності (крок 5%), а також три світлодіоди стану (Зелений / Жовтий / Червоний).

---

## Архітектура програми

Проєкт побудований у модульному процедурному стилі на чистому C (ESP-IDF) із 4-рівневою архітектурою:

```text
src/
├── config/
│   ├── board_pins.h       # Єдине джерело призначення GPIO
│   └── audio_config.h     # Параметри SPI, I2S DMA, буферів, DSP, FreeRTOS та OLED
├── drivers/
│   ├── audio_dac.c/h      # Драйвер I2S ЦАП PCM5102A
│   ├── sd_storage.c/h     # Монтування MicroSD по SPI (FATFS) та м'ютекс доступу
│   ├── oled_display.c/h   # I2C драйвер OLED SSD1306 (128x64) та примітиви малювання
│   └── user_input.c/h     # GPIO ISR енкодера, програмний антибрязкіт кнопок, LED
├── services/
│   ├── wav_parser.c/h     # Чанковий парсер WAV-заголовків
│   ├── volume_dsp.c/h     # Експоненційне згладжування гучності
│   └── playlist.c/h       # Статичний плейлист (до 64 треків, без динамічної пам'яті)
├── app/
│   ├── player_fsm.c/h     # Скінченний автомат станів плеєра (IDLE/PLAYING/PAUSED/ERROR)
│   └── rtos_tasks.c/h     # Конвеєр FreeRTOS (sd_reader_task, i2s_dma_task, ui_task)
└── main.c                 # Точка входу app_main() та ініціалізація периферії
```

### Потік даних та задачі FreeRTOS

1. **`sd_reader_task` (Core 0, пріоритет 5, стек 4096):** відкриває активний `.wav` файл із `/sdcard`, парсить заголовок, читає сирі PCM-дані у вільні DMA-буфери з `free_buffer_queue` та передає їх у `filled_buffer_queue`.
2. **`i2s_dma_task` (Core 1, пріоритет 6, стек 4096):** забирає заповнені буфери з `filled_buffer_queue`, застосовує програмний DSP гучності, конвертує семпли у 32-бітний стереоформат і записує їх у I2S GDMA (`8` дескрипторів по `511` фреймів), повертаючи буфер у `free_buffer_queue`.
3. **`ui_task` (Core 0, пріоритет 2, стек 4096):** опитує чергу подій вводу, передає команди в `player_fsm`, оновлює світлодіоди стану та перевіряє стан для OLED кожні `200 мс` (передаючи кадр по I2C лише при реальній зміні вмісту екрана).

## Апаратна частина та розпіновка (GPIO)

Усі цифрові лінії працюють на логічному рівні **3.3 В**. Заборонені для периферії піни ESP32-S3 (GPIO33–GPIO37 для Octal PSRAM/Flash, GPIO19–GPIO20 для USB/JTAG) не використовуються.

> **Примітка:** розпіновка в [`src/config/board_pins.h`](src/config/board_pins.h) відповідає **зібраному макетному прототипу**. Для розведеної друкованої плати KiCad мапінг у `board_pins.h` треба оновлювати.

| Периферія | Інтерфейс | Сигнал | GPIO |
| :--- | :--- | :--- | :--- |
| **MicroSD модуль** | `SPI2_HOST` (10 МГц) | `CS` | `GPIO 6` |
| | | `MOSI` | `GPIO 7` |
| | | `SCK` | `GPIO 15` |
| | | `MISO` | `GPIO 16` |
| **ЦАП PCM5102A** | `I2S_NUM_0` (32-біт, без `MCLK`, `SCK -> GND`) | `BCLK` | `GPIO 48` |
| | | `DOUT` (`DIN`) | `GPIO 47` |
| | | `LCK` (`WS`) | `GPIO 21` |
| **OLED SSD1306 (0x3C)** | `I2C_NUM_0` (400 кГц) | `SCL` | `GPIO 17` |
| | | `SDA` | `GPIO 18` |
| **Енкодер KY-040** | GPIO ISR | `CLK` | `GPIO 11` |
| | | `DT` | `GPIO 12` |
| | | `SW` (кнопка) | `GPIO 13` |
| **Кнопка Play/Pause** | GPIO ISR | `SW` | `GPIO 14` |
| **Індикація стану** | GPIO Out | Зелений LED (Playing) | `GPIO 8` |
| | | Жовтий LED (Paused) | `GPIO 9` |
| | | Червоний LED (Error) | `GPIO 10` |

---

## Керування плеєром

- **Обертання енкодера (KY-040):** регулювання гучності з кроком `5%` (`0% – 100%`).
- **Кнопка Play/Pause (`GPIO 14`):** перемикання відтворення / паузи.
- **Кнопка енкодера (`GPIO 13`):**
  - *Одне натискання:* наступний трек.
  - *Подвійне натискання (до 350 мс):* попередній трек.

---

## Друкована плата (KiCad)

Усі вихідні файли проєктування плати та 3D-моделі розміщені в каталозі [`hardware/kicad/`](hardware/kicad/):

- Схема та плата: `FinalProject_Audioplayer.kicad_pro`, `FinalProject_Audioplayer.kicad_sch`, `FinalProject_Audioplayer.kicad_pcb`
- 3D-моделі компонентів: [`hardware/kicad/3dmodels/`](hardware/kicad/3dmodels/)
- Список компонентів (BOM): [`hardware/bom.csv`](hardware/bom.csv)
- Принципова схема у форматі PDF: [`docs/schemes/wav-audio-player-esp32s3_scheme.pdf`](docs/schemes/wav-audio-player-esp32s3_scheme.pdf)

<details>
<summary><b>Список компонентів (BOM)</b></summary>

| Позиція | Номінал / Компонент | Корпус (Footprint) | К-сть |
| :--- | :--- | :--- | :---: |
| C1, C2, C9, C11, C15, C27 | 10uF 16V | `C_0805_2012Metric_Pad1.18x1.45mm_HandSolder` | 6 |
| C3, C4, C5, C6, C10, C12, C13, C14, C21, C26 | 100nF 50V | `C_0805_2012Metric_Pad1.18x1.45mm_HandSolder` | 10 |
| C7 | 10uF 16V | `CP_EIA-3528-21_Kemet-B_HandSolder` | 1 |
| C8 | 22uF 16V | `CP_EIA-3528-21_Kemet-B_HandSolder` | 1 |
| C16, C17 | 1uF 50V | `C_0805_2012Metric_Pad1.18x1.45mm_HandSolder` | 2 |
| C18 | 470uF 16V | `CP_Elec_8x10.5` | 1 |
| C19, C24 | 470nF 50V | `C_0805_2012Metric_Pad1.18x1.45mm_HandSolder` | 2 |
| C20, C22 | 2n2 50V | `C_0805_2012Metric_Pad1.18x1.45mm_HandSolder` | 2 |
| C23, C25 | 2u2 16V | `C_0805_2012Metric_Pad1.18x1.45mm_HandSolder` | 2 |
| D1 | Red LED 5mm | `LED_D5.0mm_Clear` | 1 |
| D2 | Yellow LED 5mm | `LED_D5.0mm_Clear` | 1 |
| D3 | Green LED 5mm | `LED_D5.0mm_Clear` | 1 |
| J1 | USB-C port | `USB_C_Receptacle_HRO_TYPE-C-31-M-12` | 1 |
| J2 | SSD1306 128x64 | `Display_OLED_SSD1306_I2C_128x64` | 1 |
| J3 | Micro SD Card connector | `microSD_HC_Hirose_DM3AT-SF-PEJM5` | 1 |
| J4 | L Speaker 4Om 3W | `JST_EH_S2B-EH_1x02_P2.50mm_Horizontal` | 1 |
| J5 | R Speaker 4Om 3W | `JST_EH_S2B-EH_1x02_P2.50mm_Horizontal` | 1 |
| NT1 | DGND_AGND | `NetTie-2_SMD_Pad0.5mm` | 1 |
| R1, R2, R4, R7, R9, R11, R12, R13, R14, R16, R18, R20, R22, R23 | 10k | `R_0805_2012Metric_Pad1.20x1.40mm_HandSolder` | 14 |
| R3, R8, R10 | 220R | `R_0805_2012Metric_Pad1.20x1.40mm_HandSolder` | 3 |
| R5, R6 | 5k1 | `R_0805_2012Metric_Pad1.20x1.40mm_HandSolder` | 2 |
| R15, R21 | 120k | `R_0805_2012Metric_Pad1.20x1.40mm_HandSolder` | 2 |
| R17, R19 | 470R | `R_0805_2012Metric_Pad1.20x1.40mm_HandSolder` | 2 |
| SW1 | EC11 Encoder | `RotaryEncoder_Alps_EC12E-Switch_Vertical_H20mm` | 1 |
| SW2 | RESET | `SW_SPST_PTS810` | 1 |
| SW3 | BOOT | `SW_SPST_PTS810` | 1 |
| SW4 | PLAY/PAUSE | `SW_PUSH_6mm_H8mm` | 1 |
| U1 | ESP32-S3-WROOM-1 | `ESP32-S3-WROOM-1` | 1 |
| U2 | AMS1117-3.3 | `SOT-223-3_TabPin2` | 1 |
| U3 | PAM8403D | `SOIC-16_3.9x9.9mm_P1.27mm` | 1 |
| U4 | PCM5102A | `TSSOP-20_4.4x6.5mm_P0.65mm` | 1 |

</details>

### Принципова схема, розводка та 3D-вигляд

| Принципова схема (KiCad) | 3D-вигляд плати |
| :---: | :---: |
| ![Схема KiCad](docs/schemes/wav-audio-player-esp32s3_scheme.svg) | ![3D-вигляд плати](docs/images/pcb_in_3d.png) |

| Верхній шар міді (F.Cu) | Нижній шар міді (B.Cu) |
| :---: | :---: |
| ![Верхній шар міді](docs/images/front_copper_layer.png) | ![Нижній шар міді](docs/images/back_copper_layer.png) |

---

## Прототип

| Прототип з динаміками | Вигляд спереду | Вигляд ззаду |
| :---: | :---: | :---: |
| ![Фінальний прототип](docs/images/prototype_final.jpg) | ![Прототип спереду](docs/images/prototype_f.jpg) | ![Прототип ззаду](docs/images/prototype_b.jpg) |

---

## Збірка та прошивка (PlatformIO)

**Вимоги до середовища:** PlatformIO Core або PlatformIO IDE (VS Code) з платформою `espressif32`, фреймворком **ESP-IDF** та цільовим профілем `esp32-s3-devkitc-1-n16r8v`.

1. Клонування репозиторію:
   ```bash
   git clone https://github.com/roman-semeniuk/wav-audio-player-esp32s3.git
   cd wav-audio-player-esp32s3
   ```
2. При прошивці відлагоджувальної плати через USB-порт зовнішнє живлення `+5V` має бути від'єднане.

3. Завантаження прошивки:
   ```bash
   pio run -t upload
   ```
4. MicroSD-карта має мати файлову систему **FAT32**, аудіофайли у форматі **16-біт Linear PCM WAV** (`8–48 кГц`, моно або стерео) мають бути розташовані в корені MicroSD-карти.
