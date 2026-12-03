#pragma once

/**
 * es3c28p_pins.h
 * ----------------------------------------------------------------------------
 * Pinagem do modulo ESP32-S3 2.8" IPS 240x320 com touch capacitivo (ES3C28P).
 *
 * Placa base : ES3C28P (com touch FT6336G) / ES3N28P (sem touch)
 * Display    : ILI9341V, SPI 4 fios, 240x320, RGB565
 * Touch      : FT6336G, I2C, endereco 0x38
 * Audio      : ES8311 (I2C 0x18) + FM8002E
 * Fonte      : specs.pdf (LCDWiki ES3C28P&ES3N28P Specification V1.0)
 * Referencia : ES3C28P_PINOUT.md
 *
 * ATENCAO
 * - GPIO26..GPIO37 sao usados por flash/PSRAM interna. NAO USE.
 * - GPIO45 e GPIO46 sao strapping pins e ja sao usados pelo LCD.
 * - GPIO15/16 formam um unico barramento I2C compartilhado por
 *   touch, codec ES8311 e header I2C.
 * - O reset do LCD e compartilhado com CHIP_PU do ESP32-S3.
 * ----------------------------------------------------------------------------
 */

#include <stdint.h>

/* Valor sentinela para "sem GPIO dedicado". */
#define ES3C28P_PIN_NONE (-1)

/* -------------------------------------------------------------------------- */
/* Display ILI9341V (SPI)                                                     */
/* -------------------------------------------------------------------------- */
#define ES3C28P_LCD_WIDTH              240
#define ES3C28P_LCD_HEIGHT             320

#define ES3C28P_LCD_CS                 10
#define ES3C28P_LCD_DC                 46
#define ES3C28P_LCD_SCK                12
#define ES3C28P_LCD_MOSI               11
#define ES3C28P_LCD_MISO               13
#define ES3C28P_LCD_RST                ES3C28P_PIN_NONE  /* compartilhado com CHIP_PU */
#define ES3C28P_LCD_BL                 45

#define ES3C28P_LCD_BL_ON              1   /* HIGH = backlight ligado */
#define ES3C28P_LCD_BL_OFF             0

#define ES3C28P_LCD_SPI_FREQ_HZ        40000000
#define ES3C28P_LCD_SPI_READ_FREQ_HZ   16000000
#define ES3C28P_LCD_SPI_MODE           0   /* CPOL=0, CPHA=0 */
#define ES3C28P_LCD_COLOR_FORMAT_RGB565 1

/* Rotacao inicial sugerida (0 = retrato 240x320). */
#define ES3C28P_LCD_ROTATION           0

/* -------------------------------------------------------------------------- */
/* Touch capacitivo FT6336G (I2C)                                             */
/* -------------------------------------------------------------------------- */
#define ES3C28P_TOUCH_SDA              16
#define ES3C28P_TOUCH_SCL              15
#define ES3C28P_TOUCH_RST              18
#define ES3C28P_TOUCH_INT              17

#define ES3C28P_TOUCH_I2C_ADDR         0x38  /* endereco de 7 bits */
#define ES3C28P_I2C_FREQ_HZ            400000

#define ES3C28P_TOUCH_RST_ACTIVE_LOW   1
#define ES3C28P_TOUCH_INT_ACTIVE_LOW   1

/* -------------------------------------------------------------------------- */
/* Audio ES8311 + FM8002E (I2S + I2C)                                         */
/* -------------------------------------------------------------------------- */
#define ES3C28P_I2S_MCLK               4
#define ES3C28P_I2S_BCLK               5
#define ES3C28P_I2S_WS                 7
#define ES3C28P_I2S_DOUT               8   /* ESP32 -> codec */
#define ES3C28P_I2S_DIN                6   /* codec -> ESP32 */
#define ES3C28P_PA_EN                  1

#define ES3C28P_PA_EN_ON               0   /* ativo em nivel baixo */
#define ES3C28P_PA_EN_OFF              1

#define ES3C28P_ES8311_I2C_ADDR        0x18  /* endereco de 7 bits */

/* -------------------------------------------------------------------------- */
/* microSD (SDIO 4-bit)                                                       */
/* -------------------------------------------------------------------------- */
#define ES3C28P_SD_CLK                 38
#define ES3C28P_SD_CMD                 40
#define ES3C28P_SD_D0                  39
#define ES3C28P_SD_D1                  41
#define ES3C28P_SD_D2                  48
#define ES3C28P_SD_D3                  47

/* -------------------------------------------------------------------------- */
/* LED RGB enderecavel                                                        */
/* -------------------------------------------------------------------------- */
#define ES3C28P_RGB_LED                42

/* -------------------------------------------------------------------------- */
/* Botoes / reset                                                             */
/* -------------------------------------------------------------------------- */
#define ES3C28P_BOOT_BTN               0
#define ES3C28P_RESET_PIN              ES3C28P_PIN_NONE  /* CHIP_PU */

/* -------------------------------------------------------------------------- */
/* USB nativo e UART0                                                         */
/* -------------------------------------------------------------------------- */
#define ES3C28P_USB_D_MINUS            19
#define ES3C28P_USB_D_PLUS             20
#define ES3C28P_UART0_TX               43
#define ES3C28P_UART0_RX               44

/* -------------------------------------------------------------------------- */
/* Bateria                                                                    */
/* -------------------------------------------------------------------------- */
#define ES3C28P_BATTERY_ADC           9
#define ES3C28P_BATTERY_ADC_CHANNEL   8   /* ADC1_CH8 */

/* -------------------------------------------------------------------------- */
/* Header de expansao 1,25 mm 4P                                              */
/* -------------------------------------------------------------------------- */
#define ES3C28P_EXP_1                  2
#define ES3C28P_EXP_2                  3   /* strapping (JTAG): cuidado no boot */
#define ES3C28P_EXP_3                  14
#define ES3C28P_EXP_4                  21

/* -------------------------------------------------------------------------- */
/* Pinos que NAO devem ser usados                                             */
/* -------------------------------------------------------------------------- */
#define ES3C28P_GPIO_RESERVED_MIN      26
#define ES3C28P_GPIO_RESERVED_MAX      37
