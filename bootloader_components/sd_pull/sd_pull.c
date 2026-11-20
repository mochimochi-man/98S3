// Pull the SD card's CS, MISO and MOSI up as early as the chip can. Powered from the S3's USB port alone, a card
// left with these lines floating at power-up answers with another identity and blank sectors until its power goes
// off, whatever the firmware sends it afterwards.
//
// Both boards' card pins, whichever this is built for: a pull-up is harmless on the other board's pins (on the
// DevKit 10, 11 and 13 are the panel's CS, MOSI and RESET; on the JC3248W535 4 is the touch I2C's SDA, which has
// its own pull-up, and 6 and 7 are free).
#include "esp_rom_gpio.h"

void bootloader_hooks_include(void) {}

void bootloader_before_init(void) {
    esp_rom_gpio_pad_pullup_only(4);    // DevKit: CS
    esp_rom_gpio_pad_pullup_only(6);    // DevKit: MISO
    esp_rom_gpio_pad_pullup_only(7);    // DevKit: MOSI
    esp_rom_gpio_pad_pullup_only(10);   // JC3248W535: CS
    esp_rom_gpio_pad_pullup_only(13);   // JC3248W535: MISO
    esp_rom_gpio_pad_pullup_only(11);   // JC3248W535: MOSI
}
