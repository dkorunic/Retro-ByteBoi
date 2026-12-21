#pragma once // some emulators include config.h twice (nofrendo's nes.h)

// CircuitMess ByteBoi 1.1 and 2.x: original ESP32 with PSRAM and 4 MB flash, ST7789 320x240 LCD, buttons through a
// shift register, speaker on the internal DAC. Hardware revisions 2.0 and 2.6 differ in the SD card interface and the
// shift register's clock and load pins; 1.1 is 2.0 with its panel turned 180 degrees, another charging pin and
// battery divider, and an RGB LED. One firmware serves them all, reading the revision (byteboi_revision()). Pins from
// ByteBoi-Library PinDef.cpp (1.1: Pins2, 2.0: Pins3, 2.6: Pins4).

// Target definition
#define RG_TARGET_NAME             "BYTEBOI-2"

// The hardware revision, as ByteBoi-Library's initVer: eFuse, and an I2C probe for v1.0 against v1.1. Defined in
// rg_system.c (patch 17: read once; v1.0 is refused). No SoC headers here: every app includes this file, and
// soc/soc.h's BIT0..BIT31 macros broke snes9x's BIT16() function.
#define BYTEBOI_V1_0 10
#define BYTEBOI_V1_1 11
#define BYTEBOI_V2_0 20
#define BYTEBOI_V2_6 26
#ifdef __cplusplus
extern "C"
#endif
int byteboi_revision(void);
#define BYTEBOI_REV_2_6 (byteboi_revision() == BYTEBOI_V2_6)
#define BYTEBOI_REV_1_1 (byteboi_revision() == BYTEBOI_V1_1)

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
#define RG_SCREEN_ROTATION          (BYTEBOI_REV_1_1 ? 3 : 5) // MADCTL MV|MY: landscape, as ByteBoi-Library's: CircuitOS
    // Display::begin sets LovyanGFX rotation 3 and keeps it for its rotation 1; 2.x panels (offset_rotation 0) get MV|MY
    // (|ML, refresh order), as retro-go's byteboi-rev1 (v1.0, also offset 0) sends. 1.1's panel is turned 180 degrees
    // (offset_rotation 2): MV|MX
// RGB in MADCTL: LCMCTRL 0x2C below has XBGR, which inverts it: BGR on the panel, as LovyanGFX's (rgb_order = false:
// MADCTL BGR, LCMCTRL 0x0C) in ByteBoi-Library and retro-go's mrgc-g32 (same LCMCTRL, MADCTL RGB)
#define RG_SCREEN_RGB_BGR           0
#define RG_SCREEN_SPI_MODE          3   // as ByteBoi-Library's ST7789 panels (no CS line; patch 25)
#define RG_SCREEN_VISIBLE_AREA      {0, 0, 0, 0}
#define RG_SCREEN_SAFE_AREA         {0, 0, 0, 0}
// The panel's settings as ByteBoi-Library's LovyanGFX Panel_ST7789 sends them (gate, VCOM, power, RAM, gamma; PORCTRL
// and FRCTRL2 left at their reset values, as it does), but LCMCTRL (see RG_SCREEN_RGB_BGR)
#define RG_SCREEN_INIT()                                                                                   \
    ILI9341_CMD(0xB7, 0x35);                                                                               \
    ILI9341_CMD(0xBB, 0x28);                                                                               \
    ILI9341_CMD(0xC0, 0x2C);                                                                               \
    ILI9341_CMD(0xC2, 0x01, 0xFF);                                                                         \
    ILI9341_CMD(0xC3, 0x10);                                                                               \
    ILI9341_CMD(0xC4, 0x20);                                                                               \
    ILI9341_CMD(0xD0, 0xA4, 0xA1);                                                                         \
    ILI9341_CMD(0xB0, 0x00, 0xC0);                                                                         \
    ILI9341_CMD(0xE0, 0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x32, 0x44, 0x42, 0x06, 0x0E, 0x12, 0x14, 0x17); \
    ILI9341_CMD(0xE1, 0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x31, 0x54, 0x47, 0x0E, 0x1C, 0x17, 0x1B, 0x1E); \
    ILI9341_CMD(0x20); /* inversion off, as ByteBoi-Library (invert = false) */
#define RG_SCREEN_DEINIT()                                                                                 \
    lcd_set_backlight(0);                                                                                  \
    ILI9341_CMD(0x01);

// Input: a 74HC165-style shift register. retro-go reads 16 bits first-to-last into bits 15..0; ByteBoi-Library
// (ByteBoi2Input) reads 8 into states 7..0 and remaps them (7->UP, 6->RIGHT, 5->LEFT, 4->DOWN, 3->A, 2->B, 1->C,
// 0 unused): in read order UP, RIGHT, LEFT, DOWN, A, B, C, bits 15 down to 9.
// Pressed reads low. For Doom (prboom-go: A fire, B run/strafe, START use, SELECT next weapon, MENU Doom's menu or
// held retro-go's, OPTION retro-go's options), C is START: use, the most frequent action after fire, works while
// walking. A virtual key replaces exactly its source keys, so the rarer ones are C+A / C+B / C+UP (C alone first
// just uses briefly; with C as SELECT, every C+A would switch weapon first).
#define RG_GAMEPAD_SERIAL_MAP {\
    {RG_KEY_UP,     .num = 15, .level = 0},\
    {RG_KEY_RIGHT,  .num = 14, .level = 0},\
    {RG_KEY_LEFT,   .num = 13, .level = 0},\
    {RG_KEY_DOWN,   .num = 12, .level = 0},\
    {RG_KEY_A,      .num = 11, .level = 0},\
    {RG_KEY_B,      .num = 10, .level = 0},\
    {RG_KEY_START,  .num = 9,  .level = 0},\
}
#define RG_GAMEPAD_VIRT_MAP {\
    {RG_KEY_SELECT, .src = RG_KEY_START | RG_KEY_A },\
    {RG_KEY_MENU,   .src = RG_KEY_START | RG_KEY_B },\
    {RG_KEY_OPTION, .src = RG_KEY_START | RG_KEY_UP},\
}
#define RG_GPIO_GAMEPAD_DATA        GPIO_NUM_4
#define RG_GPIO_GAMEPAD_CLOCK       (BYTEBOI_REV_2_6 ? GPIO_NUM_22 : GPIO_NUM_15)
#define RG_GPIO_GAMEPAD_LATCH       (BYTEBOI_REV_2_6 ? GPIO_NUM_19 : GPIO_NUM_0)

// Battery: GPIO36 (ADC1 channel 0), read as ByteBoi-Library's BatteryService and the stock firmware read it
// (byteboi_battery_mv, rg_input.c, patch 32): 2.x at 2.5 dB (the pin's ~0.9-1.05 V behind a 4:1 divider), the
// eFuse-calibrated millivolts times 4, or without eFuse calibration the library's fit to the counts (1.0683 * counts
// - 197); 1.1 at 11 dB, its fit (0.587 * counts + 1694). The value the macros below get is the battery's mV; 0-100%
// as the library's: 3650-4100 mV (1.1: 3650-4000).
#ifdef __cplusplus
extern "C"
#endif
int byteboi_battery_mv(int counts, const void *adc_chars);
#define RG_BATTERY_DRIVER           1
#define RG_BATTERY_ADC_UNIT         ADC_UNIT_1
#define RG_BATTERY_ADC_CHANNEL      ADC_CHANNEL_0
#define RG_BATTERY_ADC_ATTEN        (BYTEBOI_REV_1_1 ? ADC_ATTEN_DB_11 : ADC_ATTEN_DB_2_5)
#define RG_BATTERY_ADC_VALUE(counts, chars) byteboi_battery_mv(counts, chars)
#define RG_BATTERY_CALC_PERCENT(mv) (((mv) - 3650.f) / ((BYTEBOI_REV_1_1 ? 4000.f : 4100.f) - 3650.f) * 100.f)
#define RG_BATTERY_CALC_VOLTAGE(mv) ((mv) * 0.001f)
#define RG_BATTERY_UPDATE_THRESHOLD 0.f // every reading, as the library: retro-go's 1% held a falling level up to 1% high
#define BYTEBOI_GPIO_CHARGING       (BYTEBOI_REV_1_1 ? GPIO_NUM_35 : GPIO_NUM_39) // high while charging (ByteBoi-Library
                                                                                // Pin::DetChrg); for patch 11
// Doom, Duke and the games/common apps have their own auto-sleep and empty-battery power-off (they save the game to
// resume); the other apps get rg_system.c's (patch 38). RG_PROJECT_APP: the app's name, defined for retro-go's own
// sources. An app setting byteboi_app_power_tick must be listed (patch 40 panics otherwise).
#define BYTEBOI_APP_OWN_POWER                                                                                          \
    (!strcmp(RG_PROJECT_APP, "prboom-go") || !strcmp(RG_PROJECT_APP, "duke3d") ||                                     \
     !strcmp(RG_PROJECT_APP, "opentyrian") || !strcmp(RG_PROJECT_APP, "celeste") ||                                   \
     !strcmp(RG_PROJECT_APP, "wolf3d") || !strcmp(RG_PROJECT_APP, "cavestory"))
// Their power tick, which they set: rg_system_tick runs it, in retro-go's menus too (patch 40)
#ifdef __cplusplus
extern "C" {
#endif
extern void (*byteboi_app_power_tick)(void);
#ifdef __cplusplus
}
#endif

// v2.6: GPIO32 switches a reference voltage onto the battery pin for calibration (ByteBoi-Library Pin::RefEn, low in
// BatteryService::begin); undriven it may float on, and GPIO36 reads the reference, not the battery. On v2.0 GPIO32
// is the SD card's MOSI (its RefEn, GPIO35, is input-only). Run by rg_system_init before the peripherals.
// Also releases the backlight and amplifier pins Doom's power-off holds through deep sleep (latched after a reset
// otherwise), in every app: the next boot may be the launcher's. 1.1: its RGB LED (R GPIO22, G GPIO23, B GPIO19,
// active high, ByteBoi-Library Pins2) off, not left floating.
#define RG_CUSTOM_PLATFORM_INIT()                     \
    gpio_hold_dis(RG_GPIO_LCD_BCKL);                  \
    gpio_hold_dis(RG_GPIO_SND_AMP_ENABLE);            \
    gpio_deep_sleep_hold_dis();                       \
    if (BYTEBOI_REV_2_6)                              \
    {                                                 \
        gpio_set_direction(GPIO_NUM_32, GPIO_MODE_OUTPUT);\
        gpio_set_level(GPIO_NUM_32, 0);               \
    }                                                 \
    if (BYTEBOI_REV_1_1)                              \
    {                                                 \
        const gpio_num_t led[] = {GPIO_NUM_22, GPIO_NUM_23, GPIO_NUM_19};\
        for (int i = 0; i < 3; i++)                   \
        {                                             \
            gpio_set_direction(led[i], GPIO_MODE_OUTPUT);\
            gpio_set_level(led[i], 0);                \
        }                                             \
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
