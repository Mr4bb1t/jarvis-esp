# ES3C28P — Pinout e referência de hardware

> **Módulo:** ESP32-S3 2.8" IPS 240×320 com touch capacitivo (ES3C28P)
> **Variante sem touch:** ES3N28P (mesmo pinout, sem FT6336G)
> **Fonte primária:** `specs.pdf` (LCDWiki ES3C28P&ES3N28P Specification V1.0, pág. 8–13)
> **Documento oficial:** <https://www.lcdwiki.com/res/ES3C28P/ES3C28P_ES2N28P_Specification_V1.0.pdf>
> **Atualizado em:** 02/12/2026
> **Header C/C++ pronto:** [`es3c28p_pins.h`](./es3c28p_pins.h)

Este arquivo é a referência rápida para qualquer implementação que use o módulo. Antes de escolher um GPIO, confira as seções **Pinos reservados** e **Conflitos**.

---

## 1. Resumo do hardware

| Item | Especificação |
|---|---|
| MCU | ESP32-S3 (dual-core Xtensa LX7, Wi-Fi 2.4 GHz + BLE 5.0) |
| Display | 2.8" IPS TFT, 240×320, driver **ILI9341V**, interface **SPI 4 fios** |
| Touch | Capacitivo **FT6336G**, I2C, endereço **0x38** (somente ES3C28P) |
| Áudio | Codec **ES8311** (I2C **0x18**) + amplificador **FM8002E** + microfone MEMS |
| Armazenamento | microSD via **SDIO 4-bit** |
| USB | USB-C nativo do ESP32-S3 (GPIO19/20) |
| Alimentação | USB-C 5 V ou bateria LiPo 3,7 V (conector 1,25 mm 2P) |
| Consumo | 0,7 W só display / 2,8 W display + speaker + carga |
| Speaker | 1,5 W (8 Ω) ou 2 W (4 Ω) |

> A variante comum é **16 MB flash + 8 MB PSRAM**. Confirme com `esptool flash_id` antes de assumir a memória.

---

## 2. Mapa rápido por periférico

### LCD — ILI9341V (SPI)

| Sinal | GPIO | Observação |
|---|---:|---|
| CS | **10** | Ativo em nível baixo |
| DC / RS | **46** | HIGH = dado, LOW = comando |
| SCK | **12** | Clock SPI |
| MOSI | **11** | Dados ESP32 → LCD |
| MISO | **13** | Dados LCD → ESP32 (leitura) |
| RST | **CHIP_PU** | Compartilhado com o reset do ESP32-S3; **não há GPIO dedicado** |
| BL | **45** | Backlight: HIGH = ligado, LOW = desligado (PWM via LEDC) |

- SPI modo **0** (CPOL=0, CPHA=0), MSB first, 8 bits.
- Cor em **RGB565**.
- Como o reset do LCD é o mesmo do chip (`CHIP_PU`), no TFT_eSPI use `TFT_RST -1`.
- **GPIO45/46 são strapping pins** do ESP32-S3. Já estão ligados ao LCD na placa; não adicione pull-up/pull-down externo que force nível no boot.

### Touch — FT6336G (I2C)

| Sinal | GPIO | Observação |
|---|---:|---|
| SDA | **16** | Compartilhado com ES8311 e header I2C |
| SCL | **15** | Compartilhado com ES8311 e header I2C |
| RST | **18** | Ativo em nível baixo |
| INT | **17** | Ativo em nível baixo quando há toque |

- Endereço I2C de 7 bits: **0x38**.
- Barramento de **100–400 kHz**.
- O barramento 15/16 é compartilhado por **touch + codec de áudio + conector I2C externo**. Use um único driver I2C e proteja o acesso com mutex se houver tasks concorrentes.
- Sequência típica de reset: `RST=LOW` → ~10 ms → `RST=HIGH` → aguardar ~50–100 ms antes de ler.
- Se o touch não for usado, **GPIO15/16 ficam livres como I/O geral** (mas o header I2C continua no mesmo barramento).

### Áudio — ES8311 + FM8002E (I2S + I2C)

| Sinal | GPIO | Observação |
|---|---:|---|
| PA enable | **1** | Ativo em nível baixo (LOW = amplificador ligado) |
| MCLK | **4** | Master clock do I2S |
| BCLK | **5** | Bit clock |
| LRCLK / WS | **7** | HIGH = canal direito, LOW = canal esquerdo |
| DOUT (ESP → codec) | **8** | Dados de saída do ESP32 |
| DIN (codec → ESP) | **6** | Dados de entrada no ESP32 |
| SDA | **16** | Compartilhado com touch/expansão |
| SCL | **15** | Compartilhado com touch/expansão |

- Endereço I2C do ES8311: **0x18** (7 bits).
- O ES8311 precisa de **MCLK**; não use apenas BCLK/WS.
- Para evitar ruído/pop no boot, configure `PA_EN` como saída e mantenha **HIGH** enquanto não estiver reproduzindo áudio.

### microSD — SDIO 4-bit

| Sinal | GPIO |
|---|---:|
| CLK | **38** |
| CMD | **40** |
| D0 | **39** |
| D1 | **41** |
| D2 | **48** |
| D3 | **47** |

- Use o slot SDMMC do ESP32-S3 em modo **4-bit** para maior velocidade.
- Não há pino de card detect documentado; detecte por software após montar.
- Em Arduino:
  ```cpp
  SD_MMC.setPins(38, 40, 39, 41, 48, 47); // CLK, CMD, D0, D1, D2, D3
  if (!SD_MMC.begin("/sdcard", false)) { /* falha */ }
  ```

### LED RGB

| Sinal | GPIO | Observação |
|---|---:|---|
| Dados | **42** | LED RGB endereçável (controlador embutido, 1 fio) |

- Use FastLED ou Adafruit_NeoPixel.
- A ordem física das cores pode variar; teste com `GRB` antes de assumir `RGB`.

### Botões e reset

| Função | Pino | Observação |
|---|---|---|
| BOOT | **GPIO0** | Segurar no power-up entra em download mode |
| RESET | **CHIP_PU** | Reset do ESP32-S3 e do LCD ao mesmo tempo |

- `GPIO0` é strapping: não force LOW no boot sem querer.
- O botão BOOT também pode ser lido como entrada normal depois do boot.

### USB e UART

| Função | GPIO | Observação |
|---|---|---|
| USB D− | **19** | USB nativo do ESP32-S3 |
| USB D+ | **20** | USB nativo do ESP32-S3 |
| UART0 TX | **43** | Debug/download |
| UART0 RX | **44** | Debug/download |

- Se usar USB Serial/JTAG, **não reutilize 19/20**.
- Se não usar a UART0, 43/44 podem virar I/O geral (o console de debug se perde).

### Bateria

| Função | GPIO | Observação |
|---|---:|---|
| Tensão da bateria | **9** | Entrada analógica (ADC1_CH8) |

- Use o ADC com atenuação adequada e **calibre o divisor** da placa; não assuma a razão.
- Não configure GPIO9 como saída.

### Header de expansão (1,25 mm 4P)

| Pino | GPIO | Observação |
|---|---:|---|
| 1 | **2** | I/O livre |
| 2 | **3** | I/O livre — **strapping (JTAG)** |
| 3 | **14** | I/O livre |
| 4 | **21** | I/O livre |

- Os quatro pinos podem formar um **SPI extra** (defina CS/SCK/MOSI/MISO por software).
- Evite usar **GPIO3** como saída que fica HIGH durante o reset; ele participa da seleção de JTAG.
- Se precisar de mais pinos, o barramento I2C (15/16) também está disponível no header I2C.

---

## 3. Mapa completo por GPIO

| GPIO | Função no módulo | Pode reutilizar? |
|---:|---|---|
| 0 | BOOT (strapping) | Só como entrada/botão; cuidado no boot |
| 1 | PA enable do áudio | Evite; controle do amplificador |
| 2 | Expansão | Sim |
| 3 | Expansão (strapping JTAG) | Sim, com cautela no boot |
| 4 | I2S MCLK | Não, se usar áudio |
| 5 | I2S BCLK | Não, se usar áudio |
| 6 | I2S DIN (codec → ESP) | Não, se usar áudio |
| 7 | I2S LRCLK/WS | Não, se usar áudio |
| 8 | I2S DOUT (ESP → codec) | Não, se usar áudio |
| 9 | ADC da bateria | Entrada analógica apenas |
| 10 | LCD CS | Não |
| 11 | LCD MOSI | Não |
| 12 | LCD SCK | Não |
| 13 | LCD MISO | Não |
| 14 | Expansão | Sim |
| 15 | I2C SCL (touch + codec + header) | Sim, se não usar I2C |
| 16 | I2C SDA (touch + codec + header) | Sim, se não usar I2C |
| 17 | Touch INT | Não, se usar touch |
| 18 | Touch RST | Não, se usar touch |
| 19 | USB D− | Não, se usar USB nativo |
| 20 | USB D+ | Não, se usar USB nativo |
| 21 | Expansão | Sim |
| 22–25 | **Não existem no ESP32-S3** | — |
| 26 | PSRAM/flash interno | **Proibido** |
| 27 | PSRAM/flash interno | **Proibido** |
| 28 | PSRAM/flash interno | **Proibido** |
| 29 | Flash QSPI CS | **Proibido** |
| 30 | PSRAM/flash clock | **Proibido** |
| 31 | PSRAM/flash interno | **Proibido** |
| 32 | PSRAM/flash interno | **Proibido** |
| 33 | PSRAM OPI | **Proibido** |
| 34 | PSRAM OPI | **Proibido** |
| 35 | PSRAM OPI | **Proibido** |
| 36 | PSRAM OPI | **Proibido** |
| 37 | PSRAM OPI | **Proibido** |
| 38 | SD CLK | Não, se usar SD |
| 39 | SD D0 | Não, se usar SD |
| 40 | SD CMD | Não, se usar SD |
| 41 | SD D1 | Não, se usar SD |
| 42 | LED RGB | Não, se usar o LED |
| 43 | UART0 TX | Sim, sem debug serial |
| 44 | UART0 RX | Sim, sem debug serial |
| 45 | LCD backlight (strapping) | Não; PWM de brilho |
| 46 | LCD DC (strapping) | Não |
| 47 | SD D3 | Não, se usar SD 4-bit |
| 48 | SD D2 | Não, se usar SD 4-bit |

---

## 4. Pinos reservados e conflitos

### Não use de jeito nenhum
- **GPIO26–GPIO37**: flash SPI e PSRAM OPI internos. Mesmo que algum apareça em conector, não ligue nada.

### Conflitos conhecidos
- **GPIO15/16**: um único barramento I2C para touch (0x38), ES8311 (0x18) e header I2C. Não instancie dois barramentos I2C nesses pinos.
- **GPIO19/20**: USB nativo. Use para Serial/JTAG ou deixe livre; não compartilhe com periféricos.
- **GPIO43/44**: UART0. São o console de debug padrão.
- **CHIP_PU**: reset do ESP32 e do LCD são o mesmo sinal. Não é possível resetar o LCD sem resetar o ESP32.
- **GPIO45/46**: strapping + LCD. Funcionam como saídas depois do boot, mas não podem ser forçados externamente durante o reset.
- **GPIO0**: BOOT. Um pull-down acidental impede o boot normal.

### Ordem de prioridade para pinos livres
1. **GPIO2, 14, 21** — livres e sem função de boot.
2. **GPIO3** — livre, mas é strapping (evite nível imposto no reset).
3. **GPIO15/16** — somente se touch e áudio não forem usados.
4. **GPIO43/44** — somente se o console UART não for necessário.
5. **GPIO19/20** — somente se USB nativo não for necessário.

---

## 5. Configuração pronta — TFT_eSPI (Arduino)

Crie/edite o `User_Setup.h` da biblioteca TFT_eSPI:

```cpp
#define USER_SETUP_ID 2801

#define ILI9341_DRIVER

#define TFT_WIDTH  240
#define TFT_HEIGHT 320

// SPI
#define TFT_MISO 13
#define TFT_MOSI 11
#define TFT_SCLK 12
#define TFT_CS   10
#define TFT_DC   46

// Reset do LCD compartilhado com CHIP_PU do ESP32-S3
#define TFT_RST  -1

// Backlight
#define TFT_BL   45
#define TFT_BACKLIGHT_ON HIGH

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define LOAD_FONT7
#define LOAD_FONT8
#define LOAD_GFXFF
#define SMOOTH_FONT

#define SPI_FREQUENCY       40000000
#define SPI_READ_FREQUENCY  16000000
```

- Se houver instabilidade, reduza `SPI_FREQUENCY` para **20 MHz**.
- `TFT_RST -1` é intencional: o reset do display acontece junto com o reset do ESP32.

## 6. Configuração pronta — pinos em C++

```cpp
// Display
constexpr int PIN_LCD_CS   = 10;
constexpr int PIN_LCD_DC   = 46;
constexpr int PIN_LCD_SCK  = 12;
constexpr int PIN_LCD_MOSI = 11;
constexpr int PIN_LCD_MISO = 13;
constexpr int PIN_LCD_BL   = 45;

// Touch FT6336G
constexpr int PIN_TOUCH_SDA = 16;
constexpr int PIN_TOUCH_SCL = 15;
constexpr int PIN_TOUCH_RST = 18;
constexpr int PIN_TOUCH_INT = 17;
constexpr uint8_t TOUCH_I2C_ADDR = 0x38;

// Áudio ES8311
constexpr int PIN_I2S_MCLK = 4;
constexpr int PIN_I2S_BCLK = 5;
constexpr int PIN_I2S_WS   = 7;
constexpr int PIN_I2S_DOUT = 8;  // ESP -> codec
constexpr int PIN_I2S_DIN  = 6;  // codec -> ESP
constexpr int PIN_PA_EN    = 1;  // LOW = amplificador ligado
constexpr uint8_t ES8311_I2C_ADDR = 0x18;

// microSD (SDIO 4-bit)
constexpr int PIN_SD_CLK = 38;
constexpr int PIN_SD_CMD = 40;
constexpr int PIN_SD_D0  = 39;
constexpr int PIN_SD_D1  = 41;
constexpr int PIN_SD_D2  = 48;
constexpr int PIN_SD_D3  = 47;

// Outros
constexpr int PIN_RGB_LED   = 42;
constexpr int PIN_BATTERY   = 9;   // ADC1_CH8
constexpr int PIN_BOOT      = 0;
constexpr int PIN_EXP_1     = 2;
constexpr int PIN_EXP_2     = 3;
constexpr int PIN_EXP_3     = 14;
constexpr int PIN_EXP_4     = 21;
```

### Header pronto

O arquivo [`es3c28p_pins.h`](./es3c28p_pins.h) já contém todas essas constantes com o prefixo `ES3C28P_`, pronto para Arduino ou ESP-IDF:

```cpp
#include "es3c28p_pins.h"

// Exemplos
pinMode(ES3C28P_LCD_CS, OUTPUT);
pinMode(ES3C28P_LCD_BL, OUTPUT);
digitalWrite(ES3C28P_LCD_BL, ES3C28P_LCD_BL_ON);

Wire.begin(ES3C28P_TOUCH_SDA, ES3C28P_TOUCH_SCL);
```

- `ES3C28P_LCD_RST` e `ES3C28P_RESET_PIN` valem `ES3C28P_PIN_NONE` (`-1`), pois o reset é compartilhado com `CHIP_PU`.
- O header é compatível com C e C++ (usa `#define`, sem depender de `constexpr`).

## 7. Configuração pronta — MicroPython

```python
from machine import Pin, I2C, SPI

# Display (SPI)
spi = SPI(2, baudrate=40_000_000, polarity=0, phase=0,
          sck=Pin(12), mosi=Pin(11), miso=Pin(13))
lcd_cs  = Pin(10, Pin.OUT)
lcd_dc  = Pin(46, Pin.OUT)
lcd_bl  = Pin(45, Pin.OUT)

# Touch / áudio (mesmo I2C)
i2c = I2C(0, scl=Pin(15), sda=Pin(16), freq=400_000)
touch_rst = Pin(18, Pin.OUT)
touch_int = Pin(17, Pin.IN)

# microSD (SDIO)
# Use machine.SDCard(slot=1, ...) conforme a porta.
```

---

## 8. Checklist rápido antes de codar

- [ ] O periférico usa GPIO26–37? **Pare** — é flash/PSRAM.
- [ ] Vai usar touch e áudio ao mesmo tempo? Compartilhe **um único I2C** em 15/16.
- [ ] Vai usar USB Serial/JTAG? Não mexa em 19/20.
- [ ] Vai usar SD 4-bit? Reserve 38–41 e 47–48.
- [ ] Vai usar áudio? Lembre de MCLK (4) e PA_EN (1, ativo baixo).
- [ ] Vai usar o header de expansão? Evite forçar GPIO3 no boot.
- [ ] Precisa de reset independente do LCD? **Não é possível**; o RST é compartilhado com CHIP_PU.
- [ ] Vai usar o backlight com PWM? GPIO45 via LEDC, HIGH = ligado.
- [ ] A bateria está no GPIO9? É entrada analógica; calibre o divisor.

---

## 9. Notas de fonte

- Pin allocation, interfaces e parâmetros básicos: `specs.pdf`, páginas 8–13 (documento LCDWiki V1.0).
- Driver do touch (**FT6336G**, 0x38), codec (**ES8311**, 0x18) e demais componentes: especificação oficial LCDWiki e documentação do fabricante.
- Este arquivo é um resumo operacional. Em caso de divergência, a especificação oficial e o schematic da placa prevalecem.
