// Board wiring. The board is chosen in sdkconfig (main/Kconfig.projbuild): build.sh builds the DevKit by default
// and the JC3248W535 with `./build.sh jc3248`.
//
// ESP32-S3 N16R8 DevKit (the same wiring as np2 espresso):
//   LCD  ST7789 240x320 / ST7796 320x480, SPI3: MOSI 11, SCLK 12, CS 10, DC 9, RST 13 (ST7796 only; -1 = none)
//   SD   microSD over SPI2: CS 4, SCK 5, MISO 6, MOSI 7 (FAT32, 32GB or less)
//   I2S  MAX98357A: BCLK 38, LRCLK 39, DOUT 40
//   USB  the S3's own USB OTG port as host (keyboard / mouse through a self-powered hub)
//   BT   the S3's own BLE (keyboard / mouse)
//
// Guition JC3248W535 (ESP32-S3 N16R8, 3.5" 320x480 IPS):
//   LCD  AXS15231B over QSPI: CS 45, SCK 47, D0 21, D1 48, D2 40, D3 39 (TE 38 unused), backlight 1 (high = on)
//   TP   the AXS15231B's touch side over I2C at 0x3B: SDA 4, SCL 8 (INT 3 unused, polled)
//   SD   microSD over SPI: CS 10, MOSI 11, SCK 12, MISO 13
//   I2S  NS4168 amplifier: BCLK 42, LRCLK 2, DOUT 41
//   USB  the USB-C socket is the S3's own USB: the USB-Serial-JTAG console (and USB Mode); no keyboard host
//   BT   the S3's own BLE (keyboard / mouse)
#pragma once
#include "sdkconfig.h"

#if CONFIG_PC98S3_BOARD_JC3248W535

#define BRD_NAME            "JC3248W535"

// ---- LCD (lcd_spi.cpp) ------------------------------------------------------
#define BRD_LCD_AXS15231B   1
#define BRD_LCD_HOST        SPI2_HOST
#define BRD_LCD_CS          45
#define BRD_LCD_SCLK        47
#define BRD_LCD_D0          21
#define BRD_LCD_D1          48
#define BRD_LCD_D2          40
#define BRD_LCD_D3          39
#define BRD_LCD_BL          1

// ---- touch (touch_axs.cpp) ----------------------------------------------------
#define BRD_TOUCH           1
#define BRD_TP_SDA          4
#define BRD_TP_SCL          8
#define BRD_TP_ADDR         0x3B

// ---- microSD (sd_spi.cpp) ---------------------------------------------------
#define BRD_SD_HOST         SPI3_HOST
#define BRD_SD_CS           10
#define BRD_SD_SCK          12
#define BRD_SD_MISO         13
#define BRD_SD_MOSI         11

// ---- I2S amplifier (audio_codec.cpp) ----------------------------------------
#define BRD_I2S_BCLK        42
#define BRD_I2S_LRCLK       2
#define BRD_I2S_DOUT        41

// The USB-C socket is the only USB port and the only way to flash and reach the console: no keyboard host on it.
#define BRD_USB_HOST        0

#else   // ESP32-S3 N16R8 DevKit

#define BRD_NAME            "DevKit"

// ---- LCD (lcd_spi.cpp) ------------------------------------------------------
#define BRD_LCD_AXS15231B   0
#define BRD_LCD_HOST        SPI3_HOST
#define BRD_LCD_MOSI        11
#define BRD_LCD_SCLK        12
#define BRD_LCD_CS          10
#define BRD_LCD_DC          9
#define BRD_LCD_RST         13

#define BRD_TOUCH           0

// ---- microSD (sd_spi.cpp) ---------------------------------------------------
#define BRD_SD_HOST         SPI2_HOST
#define BRD_SD_CS           4
#define BRD_SD_SCK          5
#define BRD_SD_MISO         6
#define BRD_SD_MOSI         7

// ---- I2S amplifier (audio_codec.cpp) ----------------------------------------
#define BRD_I2S_BCLK        38
#define BRD_I2S_LRCLK       39
#define BRD_I2S_DOUT        40

#define BRD_USB_HOST        1

#endif

// ---- PC-98 screen -------------------------------------------------------------
#define BRD_PC98_W          640
#define BRD_PC98_H          400

// ---- Audio --------------------------------------------------------------------
#define BRD_AUDIO_RATE      22050

// ---- Emulated CPU speed --------------------------------------------------------
// The machine multiplies the base clock by g_settings.clock_mul. The S3 is far slower than the P4 the ladder was
// measured on; the steps are kept, and what it sustains in real time is to be measured on the board.
#define BRD_CPU_MULT_LADDER 1, 2, 3, 4, 5, 6, 8, 10
#define CPU_MULT_MAX        10
