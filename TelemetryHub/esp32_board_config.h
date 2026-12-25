#ifndef ESP32_PROJECTS_BOARD_CONFIG_H
#define ESP32_PROJECTS_BOARD_CONFIG_H

/*
 * esp32_board_config.h
 *
 * Canonical cross-chip hardware & Arduino-ESP32 v2.x/v3.x compatibility header
 * for the ESP32-Projects library.
 *
 * Supported targets:
 *   - Classic ESP32 (DevKit V1, WROOM, WROVER)
 *   - ESP32-S2      (Saola-1, S2 Mini): no Bluetooth
 *   - ESP32-S3      (DevKitC-1, XIAO ESP32-S3): avoids Octal PSRAM/USB pins
 *   - ESP32-C3      (DevKitM-1, SuperMini): compact GPIO budget
 *   - ESP32-C6      (DevKitC-1): WiFi 6 + BLE 5.3 + Thread/Zigbee
 *   - ESP32-H2      (DevKitM-1): BLE + Thread/Zigbee (no WiFi)
 *
 * Override any pin before #include "esp32_board_config.h" or via PlatformIO
 * build_flags (e.g. -DPIN_I2C_SDA=4 -DPIN_I2C_SCL=5 -DOLED_DRIVER_SH1106=1).
 *
 * IMPORTANT: Each Arduino sketch folder ships a synced copy of this header so
 * every .ino compiles standalone in Arduino IDE. Edit common/esp32_board_config.h
 * and run `python tools/sync_common.py --sync` to update all sketch copies.
 */

#include <Arduino.h>
#include <Wire.h>

// ---------------------------------------------------------------------------
// Arduino-ESP32 core version detection (v2.x vs v3.x+)
// ---------------------------------------------------------------------------
#if !defined(ESP_ARDUINO_VERSION_MAJOR)
	#if defined(ARDUINO_ESP32_RELEASE_2_0_0) || defined(ARDUINO_ESP32_DEV)
		#define ESP32_PROJECTS_CORE_MAJOR 2
	#else
		#define ESP32_PROJECTS_CORE_MAJOR 2
	#endif
#else
	#define ESP32_PROJECTS_CORE_MAJOR ESP_ARDUINO_VERSION_MAJOR
#endif

// Capability flags
#if defined(CONFIG_IDF_TARGET_ESP32H2)
	#define BOARD_HAS_WIFI 0
#else
	#define BOARD_HAS_WIFI 1
#endif

#if defined(CONFIG_IDF_TARGET_ESP32S2)
	#define BOARD_HAS_BLE 0
#else
	#define BOARD_HAS_BLE 1
#endif

#if defined(CONFIG_IDF_TARGET_ESP32)
	#define BOARD_HAS_CLASSIC_BT 1
#else
	#define BOARD_HAS_CLASSIC_BT 0
#endif

// ---------------------------------------------------------------------------
// Per-chip safe default pin mappings (no flash/PSRAM/USB D-/D+ conflicts)
// ---------------------------------------------------------------------------
#if defined(CONFIG_IDF_TARGET_ESP32)
	#define BOARD_TARGET_NAME   "ESP32"
	#define DEF_I2C_SDA         21
	#define DEF_I2C_SCL         22
	#define DEF_SPI_SCK         18
	#define DEF_SPI_MISO        19
	#define DEF_SPI_MOSI        23
	#define DEF_SD_CS           5
	#define DEF_KEY_ROW_0       26
	#define DEF_KEY_ROW_1       27
	#define DEF_KEY_COL_0       32
	#define DEF_KEY_COL_1       33
	#define DEF_BTN_UP          26
	#define DEF_BTN_DOWN        27
	#define DEF_BTN_LEFT        32
	#define DEF_BTN_RIGHT       33
	#define DEF_BTN_ACTION      0   // BOOT button (active LOW)
	#define DEF_BUZZER_PIN      25
	#define DEF_LED_PIN         2
	#define DEF_LED_ACTIVE_LOW  0
	#define DEF_BAT_ADC_PIN     34  // ADC1_CH6 (safe while WiFi active)
	#define DEF_SAFE_ADC_PIN    35  // ADC1_CH7

#elif defined(CONFIG_IDF_TARGET_ESP32S2)
	#define BOARD_TARGET_NAME   "ESP32-S2"
	#define DEF_I2C_SDA         8
	#define DEF_I2C_SCL         9
	#define DEF_SPI_SCK         36
	#define DEF_SPI_MISO        37
	#define DEF_SPI_MOSI        35
	#define DEF_SD_CS           34
	#define DEF_KEY_ROW_0       4
	#define DEF_KEY_ROW_1       5
	#define DEF_KEY_COL_0       6
	#define DEF_KEY_COL_1       7
	#define DEF_BTN_UP          4
	#define DEF_BTN_DOWN        5
	#define DEF_BTN_LEFT        6
	#define DEF_BTN_RIGHT       7
	#define DEF_BTN_ACTION      0
	#define DEF_BUZZER_PIN      16
	#define DEF_LED_PIN         15
	#define DEF_LED_ACTIVE_LOW  0
	#define DEF_BAT_ADC_PIN     1   // ADC1_CH0
	#define DEF_SAFE_ADC_PIN    2   // ADC1_CH1

#elif defined(CONFIG_IDF_TARGET_ESP32S3)
	// Avoids GPIO 19/20 (native USB) and GPIO 26-37 (Octal Flash/PSRAM variants)
	#define BOARD_TARGET_NAME   "ESP32-S3"
	#define DEF_I2C_SDA         8
	#define DEF_I2C_SCL         9
	#define DEF_SPI_SCK         12
	#define DEF_SPI_MISO        13
	#define DEF_SPI_MOSI        11
	#define DEF_SD_CS           10
	#define DEF_KEY_ROW_0       4
	#define DEF_KEY_ROW_1       5
	#define DEF_KEY_COL_0       6
	#define DEF_KEY_COL_1       7
	#define DEF_BTN_UP          4
	#define DEF_BTN_DOWN        5
	#define DEF_BTN_LEFT        6
	#define DEF_BTN_RIGHT       7
	#define DEF_BTN_ACTION      0
	#define DEF_BUZZER_PIN      14
	#define DEF_LED_PIN         -1  // DevKitC-1 uses RGB NeoPixel on GPIO 48/38
	#define DEF_LED_ACTIVE_LOW  0
	#define DEF_BAT_ADC_PIN     1   // ADC1_CH0
	#define DEF_SAFE_ADC_PIN    2   // ADC1_CH1

#elif defined(CONFIG_IDF_TARGET_ESP32C3)
	// Compact RISC-V pinout. Avoids GPIO 18/19 (USB) and 20/21 (UART0).
	// Note: GPIO 8 is often an active-low onboard LED & strapping pin.
	#define BOARD_TARGET_NAME   "ESP32-C3"
	#define DEF_I2C_SDA         4
	#define DEF_I2C_SCL         5
	#define DEF_SPI_SCK         6
	#define DEF_SPI_MISO        2   // High-Z when SD CS is deasserted
	#define DEF_SPI_MOSI        7
	#define DEF_SD_CS           10
	#define DEF_KEY_ROW_0       0
	#define DEF_KEY_ROW_1       1
	#define DEF_KEY_COL_0       3
	#define DEF_KEY_COL_1       8   // Shares strap pin; fine with open buttons
	#define DEF_BTN_UP          0
	#define DEF_BTN_DOWN        1
	#define DEF_BTN_LEFT        3
	#define DEF_BTN_RIGHT       8
	#define DEF_BTN_ACTION      9   // BOOT button (active LOW)
	#define DEF_BUZZER_PIN      -1  // Override to a free pin if no SD/keypad
	#define DEF_LED_PIN         8
	#define DEF_LED_ACTIVE_LOW  1
	#define DEF_BAT_ADC_PIN     0   // ADC1_CH0
	#define DEF_SAFE_ADC_PIN    1   // ADC1_CH1

#elif defined(CONFIG_IDF_TARGET_ESP32C6)
	// Avoids GPIO 12/13 (USB D-/D+) and 16/17 (UART0).
	#define BOARD_TARGET_NAME   "ESP32-C6"
	#define DEF_I2C_SDA         6
	#define DEF_I2C_SCL         7
	#define DEF_SPI_SCK         19
	#define DEF_SPI_MISO        20
	#define DEF_SPI_MOSI        18
	#define DEF_SD_CS           21
	#define DEF_KEY_ROW_0       2
	#define DEF_KEY_ROW_1       3
	#define DEF_KEY_COL_0       4
	#define DEF_KEY_COL_1       5
	#define DEF_BTN_UP          2
	#define DEF_BTN_DOWN        3
	#define DEF_BTN_LEFT        4
	#define DEF_BTN_RIGHT       5
	#define DEF_BTN_ACTION      9   // BOOT button (active LOW)
	#define DEF_BUZZER_PIN      15
	#define DEF_LED_PIN         -1  // DevKitC-1 uses RGB LED on GPIO 8
	#define DEF_LED_ACTIVE_LOW  0
	#define DEF_BAT_ADC_PIN     0   // ADC1_CH0
	#define DEF_SAFE_ADC_PIN    1   // ADC1_CH1

#elif defined(CONFIG_IDF_TARGET_ESP32H2)
	#define BOARD_TARGET_NAME   "ESP32-H2"
	#define DEF_I2C_SDA         12
	#define DEF_I2C_SCL         22
	#define DEF_SPI_SCK         4
	#define DEF_SPI_MISO        0
	#define DEF_SPI_MOSI        5
	#define DEF_SD_CS           1
	#define DEF_KEY_ROW_0       2
	#define DEF_KEY_ROW_1       3
	#define DEF_KEY_COL_0       10
	#define DEF_KEY_COL_1       11
	#define DEF_BTN_UP          2
	#define DEF_BTN_DOWN        3
	#define DEF_BTN_LEFT        10
	#define DEF_BTN_RIGHT       11
	#define DEF_BTN_ACTION      9
	#define DEF_BUZZER_PIN      25
	#define DEF_LED_PIN         -1
	#define DEF_LED_ACTIVE_LOW  0
	#define DEF_BAT_ADC_PIN     -1
	#define DEF_SAFE_ADC_PIN    -1

#else
	#define BOARD_TARGET_NAME   "ESP32-Generic"
	#define DEF_I2C_SDA         21
	#define DEF_I2C_SCL         22
	#define DEF_SPI_SCK         18
	#define DEF_SPI_MISO        19
	#define DEF_SPI_MOSI        23
	#define DEF_SD_CS           5
	#define DEF_KEY_ROW_0       26
	#define DEF_KEY_ROW_1       27
	#define DEF_KEY_COL_0       32
	#define DEF_KEY_COL_1       33
	#define DEF_BTN_UP          26
	#define DEF_BTN_DOWN        27
	#define DEF_BTN_LEFT        32
	#define DEF_BTN_RIGHT       33
	#define DEF_BTN_ACTION      0
	#define DEF_BUZZER_PIN      25
	#define DEF_LED_PIN         2
	#define DEF_LED_ACTIVE_LOW  0
	#define DEF_BAT_ADC_PIN     34
	#define DEF_SAFE_ADC_PIN    35
#endif

// ---------------------------------------------------------------------------
// User-overridable pin aliases
// ---------------------------------------------------------------------------
#ifndef PIN_I2C_SDA
	#define PIN_I2C_SDA DEF_I2C_SDA
#endif
#ifndef PIN_I2C_SCL
	#define PIN_I2C_SCL DEF_I2C_SCL
#endif
#ifndef PIN_SPI_SCK
	#define PIN_SPI_SCK DEF_SPI_SCK
#endif
#ifndef PIN_SPI_MISO
	#define PIN_SPI_MISO DEF_SPI_MISO
#endif
#ifndef PIN_SPI_MOSI
	#define PIN_SPI_MOSI DEF_SPI_MOSI
#endif
#ifndef PIN_SD_CS
	#define PIN_SD_CS DEF_SD_CS
#endif
#ifndef PIN_KEY_ROW_0
	#define PIN_KEY_ROW_0 DEF_KEY_ROW_0
#endif
#ifndef PIN_KEY_ROW_1
	#define PIN_KEY_ROW_1 DEF_KEY_ROW_1
#endif
#ifndef PIN_KEY_COL_0
	#define PIN_KEY_COL_0 DEF_KEY_COL_0
#endif
#ifndef PIN_KEY_COL_1
	#define PIN_KEY_COL_1 DEF_KEY_COL_1
#endif
#ifndef PIN_BTN_UP
	#define PIN_BTN_UP DEF_BTN_UP
#endif
#ifndef PIN_BTN_DOWN
	#define PIN_BTN_DOWN DEF_BTN_DOWN
#endif
#ifndef PIN_BTN_LEFT
	#define PIN_BTN_LEFT DEF_BTN_LEFT
#endif
#ifndef PIN_BTN_RIGHT
	#define PIN_BTN_RIGHT DEF_BTN_RIGHT
#endif
#ifndef PIN_BTN_ACTION
	#define PIN_BTN_ACTION DEF_BTN_ACTION
#endif
#ifndef PIN_BUZZER
	#define PIN_BUZZER DEF_BUZZER_PIN
#endif
#ifndef PIN_LED
	#define PIN_LED DEF_LED_PIN
#endif
#ifndef LED_ACTIVE_LOW
	#define LED_ACTIVE_LOW DEF_LED_ACTIVE_LOW
#endif
#ifndef PIN_BAT_ADC
	#define PIN_BAT_ADC DEF_BAT_ADC_PIN
#endif
#ifndef PIN_SAFE_ADC
	#define PIN_SAFE_ADC DEF_SAFE_ADC_PIN
#endif

// ---------------------------------------------------------------------------
// OLED configuration (0.96" SSD1306 default; set OLED_DRIVER_SH1106=1 for 1.3")
// ---------------------------------------------------------------------------
#ifndef OLED_WIDTH
	#define OLED_WIDTH 128
#endif
#ifndef OLED_HEIGHT
	#define OLED_HEIGHT 64
#endif
#ifndef OLED_RESET_PIN
	#define OLED_RESET_PIN -1
#endif
#ifndef OLED_DRIVER_SH1106
	#define OLED_DRIVER_SH1106 0
#endif
#ifndef OLED_I2C_FREQ
	#define OLED_I2C_FREQ 400000UL
#endif

// ---------------------------------------------------------------------------
// Helper: Auto-detect I2C OLED address (0x3C or 0x3D) without hanging
// ---------------------------------------------------------------------------
static inline uint8_t detectOledAddress(TwoWire& bus = Wire) {
	const uint8_t candidates[] = {0x3C, 0x3D};
	for (uint8_t addr : candidates) {
		bus.beginTransmission(addr);
		if (bus.endTransmission() == 0) {
			return addr;
		}
	}
	return 0;
}

// ---------------------------------------------------------------------------
// Helper: Safe Serial wait for USB-CDC boards (ESP32-S2/S3/C3/C6)
// ---------------------------------------------------------------------------
static inline void beginBoardSerial(unsigned long baud = 115200, unsigned long waitMs = 1500) {
	Serial.begin(baud);
#if defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
	unsigned long start = millis();
	while (!Serial && (millis() - start < waitMs)) {
		delay(10);
	}
#else
	(void)waitMs;
	delay(100);
#endif
}

// ---------------------------------------------------------------------------
// Helper: Cross-version PWM tone buzzer (Arduino-ESP32 v2.x & v3.x safe)
// ---------------------------------------------------------------------------
static inline void buzzerPlay(int pin, unsigned int freqHz, unsigned long durationMs) {
	if (pin < 0 || freqHz == 0) return;
	tone(pin, freqHz, durationMs);
}

static inline void buzzerStop(int pin) {
	if (pin < 0) return;
	noTone(pin);
}

// ---------------------------------------------------------------------------
// Helper: Safe status LED write (respects active-low boards like C3 SuperMini)
// ---------------------------------------------------------------------------
static inline void boardLedInit() {
#if PIN_LED >= 0
	pinMode(PIN_LED, OUTPUT);
	digitalWrite(PIN_LED, LED_ACTIVE_LOW ? HIGH : LOW);
#endif
}

static inline void boardLedSet(bool on) {
#if PIN_LED >= 0
	digitalWrite(PIN_LED, (on ^ (bool)LED_ACTIVE_LOW) ? HIGH : LOW);
#else
	(void)on;
#endif
}

// ---------------------------------------------------------------------------
// Helper: Safe battery divider voltage reader (returns -1.0f if unavailable)
// Assumes 2:1 resistor divider connected to an ADC1 pin.
// ---------------------------------------------------------------------------
static inline float readBatteryVoltage(float dividerRatio = 2.0f) {
#if PIN_BAT_ADC >= 0
	uint32_t sumMv = 0;
	for (int i = 0; i < 8; i++) {
		sumMv += analogReadMilliVolts(PIN_BAT_ADC);
	}
	return (sumMv / 8000.0f) * dividerRatio;
#else
	(void)dividerRatio;
	return -1.0f;
#endif
}

// ---------------------------------------------------------------------------
// Helper: Safe internal die temperature read (ESP32 / S2 / S3 / C3 / C6 / H2)
// Returns NAN if unavailable. Note: measures silicon temp, not ambient air.
// ---------------------------------------------------------------------------
static inline float readChipTemperatureC() {
	return temperatureRead();
}

// ---------------------------------------------------------------------------
// Helper: Normalize SD entry name across Arduino-ESP32 v1/v2/v3
// ---------------------------------------------------------------------------
static inline String baseFileName(const char* rawName) {
	if (!rawName) return String("");
	String s(rawName);
	int slash = s.lastIndexOf('/');
	if (slash >= 0 && slash < (int)s.length() - 1) {
		return s.substring(slash + 1);
	}
	return s;
}

#endif // ESP32_PROJECTS_BOARD_CONFIG_H
