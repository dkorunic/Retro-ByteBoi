#pragma once // some emulators include config.h twice (nofrendo's nes.h)

// CircuitMess ByteBoi 2.x: original ESP32 with PSRAM and 4 MB flash, ST7789 320x240 LCD, buttons through a
// shift register, speaker on the internal DAC. Hardware revisions 2.0 and 2.6 differ only in the SD card interface
// and the shift register's clock and load pins; one firmware serves both, reading the revision CircuitMess burns
// into eFuse block 3 (as CircuitOS HWRevision::get(): 1 = v2.0, 2 = v2.6). Pins from ByteBoi-Library PinDef.cpp.

// Target definition
#define RG_TARGET_NAME             "BYTEBOI-2"

// As CircuitOS HWRevision::get(): REG_GET_FIELD(EFUSE_BLK3_RDATA0_REG, EFUSE_ADC1_TP_LOW), bits 0-6 of BLK3 word 0.
// ByteBoi-Library's initVer: 1 = v2.0, 2 = v2.6, anything else v1.x (refused at boot, patch 17).
// EFUSE_BLK3_RDATA0_REG by its address (DR_REG_EFUSE_BASE 0x3FF5A000 + 0x78): soc/efuse_reg.h would define BIT0..BIT31
// in every file including retro-go, and snes9x has a function named BIT16
static inline int byteboi_revision(void) { return *(volatile const unsigned *)0x3FF5A078 & 0x7F; }
#define BYTEBOI_REV_2_6 (byteboi_revision() == 2)

// Apps: retro-go's launcher (its default RG_APP_LAUNCHER), retro-core, prboom-go and gwenesis (partitions.csv)
#define RG_UPDATER_ENABLE           0

// Storage: v2.0 has the SD card on SPI (CS on GPIO2), v2.6 on the native SDMMC slot 1 in 1-bit mode (CLK GPIO14,
// CMD GPIO15, D0 GPIO2: fixed pins; its DAT3/CS isn't connected, so SPI is impossible there)
#define RG_STORAGE_ROOT             "/sd"
#define RG_STORAGE_SDSPI_HOST       SPI3_HOST
#define RG_STORAGE_SDSPI_SPEED      SDMMC_FREQ_DEFAULT
#define RG_STORAGE_SDSPI_HOLD_CS    // the SD card has its own SPI bus
#define RG_STORAGE_SDMMC_HOST       SDMMC_HOST_SLOT_1
#define RG_STORAGE_SDMMC_SPEED      SDMMC_FREQ_DEFAULT
#define RG_STORAGE_USE_SDMMC()      BYTEBOI_REV_2_6 // patches/02-storage-runtime-sd.diff

// Audio
#define RG_AUDIO_USE_INT_DAC        1   // 0 = Disable, 1 = GPIO25, 2 = GPIO26, 3 = Both
#define RG_AUDIO_USE_EXT_DAC        0   // 0 = Disable, 1 = Enable

// Video: ST7789 portrait panel (240x320) used in landscape, no CS line
#define RG_SCREEN_DRIVER            0   // 0 = ILI9341/ST7789
#define RG_SCREEN_HOST              SPI2_HOST
#define RG_SCREEN_SPEED             SPI_MASTER_FREQ_40M
#define RG_SCREEN_BACKLIGHT         1
#define RG_SCREEN_WIDTH             320
#define RG_SCREEN_HEIGHT            240
#define RG_SCREEN_ROTATE            0
#define RG_SCREEN_ROTATION          3   // MADCTL MV|MX: landscape (the driver's "try 0-7" knob)
#define RG_SCREEN_RGB_BGR           1   // as LovyanGFX's rgb_order = false in ByteBoi-Library
#define RG_SCREEN_VISIBLE_AREA      {0, 0, 0, 0}
#define RG_SCREEN_SAFE_AREA         {0, 0, 0, 0}
#define RG_SCREEN_INIT()                                                                                   \
    ILI9341_CMD(0xB1, 0x00, 0x10);                                                                         \
    ILI9341_CMD(0xB2, 0x0c, 0x0c, 0x00, 0x33, 0x33);                                                       \
    ILI9341_CMD(0xB7, 0x35);                                                                               \
    ILI9341_CMD(0xBB, 0x24);                                                                               \
    ILI9341_CMD(0xC0, 0x2C);                                                                               \
    ILI9341_CMD(0xC2, 0x01, 0xFF);                                                                         \
    ILI9341_CMD(0xC3, 0x11);                                                                               \
    ILI9341_CMD(0xC4, 0x20);                                                                               \
    ILI9341_CMD(0xC6, 0x0f);                                                                               \
    ILI9341_CMD(0xD0, 0xA4, 0xA1);                                                                         \
    ILI9341_CMD(0xE0, 0xD0, 0x00, 0x03, 0x09, 0x13, 0x1C, 0x3A, 0x55, 0x48, 0x18, 0x12, 0x0E, 0x19, 0x1E); \
    ILI9341_CMD(0xE1, 0xD0, 0x00, 0x03, 0x09, 0x05, 0x25, 0x3A, 0x55, 0x50, 0x3D, 0x1C, 0x1D, 0x1D, 0x1E); \
    ILI9341_CMD(0x20); /* inversion off, as ByteBoi-Library (invert = false) */
#define RG_SCREEN_DEINIT()                                                                                 \
    lcd_set_backlight(0);                                                                                  \
    ILI9341_CMD(0x01);

// Input: a 74HC165-style shift register. ByteBoi-Library reads its 8 bits first-to-last into buttons 7..0;
// retro-go reads 16 bits into bits 15..0, so button n is bit 8 + n (UP 0, LEFT 1, RIGHT 2, DOWN 3, C 4, B 5, A 6).
// Pressed reads low. For Doom (prboom-go: A fire, B run/strafe, START use, SELECT next weapon, MENU Doom's menu or
// held retro-go's, OPTION retro-go's options), C is START: use, the most frequent action after fire, works while
// walking. A virtual key replaces exactly its source keys, so the rarer ones are C+A / C+B / C+UP (C alone first
// just uses briefly; with C as SELECT, every C+A would switch weapon first).
#define RG_GAMEPAD_SERIAL_MAP {\
    {RG_KEY_UP,     .num = 8 + 0, .level = 0},\
    {RG_KEY_LEFT,   .num = 8 + 1, .level = 0},\
    {RG_KEY_RIGHT,  .num = 8 + 2, .level = 0},\
    {RG_KEY_DOWN,   .num = 8 + 3, .level = 0},\
    {RG_KEY_START,  .num = 8 + 4, .level = 0},\
    {RG_KEY_B,      .num = 8 + 5, .level = 0},\
    {RG_KEY_A,      .num = 8 + 6, .level = 0},\
}
#define RG_GAMEPAD_VIRT_MAP {\
    {RG_KEY_SELECT, .src = RG_KEY_START | RG_KEY_A },\
    {RG_KEY_MENU,   .src = RG_KEY_START | RG_KEY_B },\
    {RG_KEY_OPTION, .src = RG_KEY_START | RG_KEY_UP},\
}
#define RG_GPIO_GAMEPAD_DATA        GPIO_NUM_4
#define RG_GPIO_GAMEPAD_CLOCK       (BYTEBOI_REV_2_6 ? GPIO_NUM_22 : GPIO_NUM_15)
#define RG_GPIO_GAMEPAD_LATCH       (BYTEBOI_REV_2_6 ? GPIO_NUM_19 : GPIO_NUM_0)

// Battery: GPIO36 (ADC1 channel 0) through a 4:1 divider; ByteBoi-Library maps 3650-4100 mV to 0-100%.
// retro-go passes the calibrated millivolts at the pin.
#define RG_BATTERY_DRIVER           1
#define RG_BATTERY_ADC_UNIT         ADC_UNIT_1
#define RG_BATTERY_ADC_CHANNEL      ADC_CHANNEL_0
#define RG_BATTERY_CALC_PERCENT(raw) (((raw) * 4.f - 3650.f) / (4100.f - 3650.f) * 100.f)
#define RG_BATTERY_CALC_VOLTAGE(raw) ((raw) * 4.f * 0.001f)
#define BYTEBOI_GPIO_CHARGING       GPIO_NUM_39 // high while charging (ByteBoi-Library Pin::DetChrg); for patch 11

// v2.6: GPIO32 switches a reference voltage onto the battery pin for calibration (ByteBoi-Library Pin::RefEn, low in
// BatteryService::begin); undriven it may float on, and GPIO36 reads the reference, not the battery. On v2.0 GPIO32
// is the SD card's MOSI (its RefEn, GPIO35, is input-only). Run by rg_system_init before the peripherals.
// Also releases the backlight and amplifier pins Doom's power-off holds through deep sleep (latched after a reset
// otherwise), in every app: the next boot may be the launcher's.
#define RG_CUSTOM_PLATFORM_INIT()                     \
    gpio_hold_dis(RG_GPIO_LCD_BCKL);                  \
    gpio_hold_dis(RG_GPIO_SND_AMP_ENABLE);            \
    gpio_deep_sleep_hold_dis();                       \
    if (BYTEBOI_REV_2_6)                              \
    {                                                 \
        gpio_set_direction(GPIO_NUM_32, GPIO_MODE_OUTPUT);\
        gpio_set_level(GPIO_NUM_32, 0);               \
    }

// SPI Display
#define RG_GPIO_LCD_MISO            GPIO_NUM_NC
#define RG_GPIO_LCD_MOSI            GPIO_NUM_33
#define RG_GPIO_LCD_CLK             GPIO_NUM_26
#define RG_GPIO_LCD_CS              GPIO_NUM_NC
#define RG_GPIO_LCD_DC              GPIO_NUM_21
#define RG_GPIO_LCD_BCKL            GPIO_NUM_18
#define RG_GPIO_LCD_BCKL_INVERT     // ByteBoi-Library drives it low for on
#define RG_GPIO_LCD_RST             GPIO_NUM_27

// SPI SD Card (v2.0)
#define RG_GPIO_SDSPI_MISO          GPIO_NUM_5
#define RG_GPIO_SDSPI_MOSI          GPIO_NUM_32
#define RG_GPIO_SDSPI_CLK           GPIO_NUM_14
#define RG_GPIO_SDSPI_CS            GPIO_NUM_2

// Speaker amplifier: shut down while HIGH (as the byteboi-rev1 target)
#define RG_GPIO_SND_AMP_ENABLE      GPIO_NUM_13
#define RG_GPIO_SND_AMP_ENABLE_INVERT
