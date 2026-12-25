/*
 * BoardDoctor.ino - v1.0.0
 *
 * Universal ESP32 Hardware Diagnostic, I2C Module Identifier & Benchmarker
 *
 * Runs with ZERO external hardware over USB Serial (115200 baud)!
 * Automatically mirrors live summaries onto an SSD1306/SH1106 OLED if detected.
 *
 * Commands (type in Serial Monitor):
 *   1 / info   - Chip, Flash, PSRAM, Heap, MAC, Core & Reset Reason report
 *   2 / i2c    - I2C bus scan (0x01-0x7F) with 30+ common module lookup
 *   3 / sd     - MicroSD mount & read/write throughput benchmark (16 KB temp)
 *   4 / wifi   - 2.4 GHz radio scan summary
 *   5 / adc    - ADC1 voltage stability & noise jitter check
 *   6 / bench  - Deterministic CPU micro-benchmark (int / float / CRC32 / mem)
 *   7 / all    - Run every diagnostic test sequentially
 *   8 / json   - Export clean JSON report ready to paste into GitHub Issues
 *   h / help   - Show command list
 */

#include "esp32_board_config.h"
#include <SPI.h>
#include <SD.h>
#include <esp_system.h>

#if BOARD_HAS_WIFI
	#include <WiFi.h>
#endif

#ifndef ENABLE_OLED
	#define ENABLE_OLED 1
#endif

#if ENABLE_OLED
	#include <Adafruit_GFX.h>
	#if OLED_DRIVER_SH1106
		#include <Adafruit_SH110X.h>
		Adafruit_SH1106G display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET_PIN);
		#define COL_WHITE SH110X_WHITE
	#else
		#include <Adafruit_SSD1306.h>
		Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET_PIN);
		#define COL_WHITE SSD1306_WHITE
	#endif
#endif

#define FW_VERSION "v1.0.0"

bool oledReady = false;
uint8_t oledAddr = 0;

struct I2CEntry {
	uint8_t addr;
	const char* name;
};

static const I2CEntry I2C_LOOKUP[] = {
	{0x1E, "HMC5883L Magnetometer"},
	{0x20, "PCF8574 / MCP23017 IO Exp"},
	{0x21, "PCF8574 / MCP23017 IO Exp"},
	{0x23, "BH1750 Light Sensor"},
	{0x24, "PN532 NFC/RFID"},
	{0x27, "LCD1602/2004 I2C Backpack"},
	{0x29, "VL53L0X ToF / TSL2561"},
	{0x38, "AHT10/AHT20 Temp+Hum"},
	{0x39, "APDS-9960 / TSL2561"},
	{0x3C, "SSD1306 / SH1106 OLED"},
	{0x3D, "SSD1306 / SH1106 OLED (alt)"},
	{0x3F, "LCD I2C Backpack (alt)"},
	{0x40, "INA219 Power / Si7021 / HTU21D"},
	{0x44, "SHT30/SHT31/SHT40 Temp+Hum"},
	{0x45, "SHT3x Temp+Hum (alt)"},
	{0x48, "ADS1115 ADC / TMP102"},
	{0x49, "ADS1115 ADC (alt)"},
	{0x50, "AT24C32 EEPROM"},
	{0x53, "ADXL345 Accelerometer"},
	{0x57, "MAX30102 Oximeter / EEPROM"},
	{0x5A, "MLX90614 IR / MPR121 Touch"},
	{0x5C, "BH1750 (alt)"},
	{0x60, "Si5351 Clock / ATECC608"},
	{0x68, "MPU6050 IMU / DS3231 RTC"},
	{0x69, "MPU6050 / ICM20948 (alt)"},
	{0x70, "TCA9548A I2C Mux / HT16K33"},
	{0x76, "BME280 / BMP280 / MS5611"},
	{0x77, "BME280 / BMP280 (alt)"}
};
static const int I2C_LOOKUP_COUNT = sizeof(I2C_LOOKUP) / sizeof(I2C_LOOKUP[0]);

const char* lookupI2C(uint8_t addr) {
	for (int i = 0; i < I2C_LOOKUP_COUNT; i++) {
		if (I2C_LOOKUP[i].addr == addr) return I2C_LOOKUP[i].name;
	}
	return "Unknown I2C device";
}

const char* resetReasonStr(esp_reset_reason_t r) {
	switch (r) {
		case ESP_RST_POWERON:   return "Power-On";
		case ESP_RST_EXT:       return "External Pin";
		case ESP_RST_SW:        return "Software Reset";
		case ESP_RST_PANIC:     return "Exception/Panic";
		case ESP_RST_INT_WDT:   return "Interrupt Watchdog";
		case ESP_RST_TASK_WDT:  return "Task Watchdog";
		case ESP_RST_WDT:       return "Other Watchdog";
		case ESP_RST_DEEPSLEEP: return "Deep Sleep Wake";
		case ESP_RST_BROWNOUT:  return "BROWNOUT! (check PSU)";
		case ESP_RST_SDIO:      return "SDIO";
		default:                return "Unknown";
	}
}

void oledStatus(const String& l1, const String& l2 = "", const String& l3 = "", const String& l4 = "") {
#if ENABLE_OLED
	if (!oledReady) return;
	display.clearDisplay();
	display.setTextSize(1);
	display.setTextColor(COL_WHITE);
	display.setCursor(0, 0);
	display.print(F("BoardDoctor " FW_VERSION));
	display.drawLine(0, 9, OLED_WIDTH - 1, 9, COL_WHITE);
	display.setCursor(0, 14); display.println(l1);
	display.setCursor(0, 26); display.println(l2);
	display.setCursor(0, 38); display.println(l3);
	display.setCursor(0, 50); display.println(l4);
	display.display();
#else
	(void)l1; (void)l2; (void)l3; (void)l4;
#endif
}

// ---------------------------------------------------------------------------
// 1. Chip & Memory Report
// ---------------------------------------------------------------------------
void cmdInfo() {
	Serial.println(F("\n=== [1] CHIP & SYSTEM INFO ==="));
	Serial.printf("Target Macro  : %s\n", BOARD_TARGET_NAME);
	Serial.printf("Chip Model    : %s (rev %d, %d core%s)\n",
		ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores(),
		ESP.getChipCores() == 1 ? "" : "s");
	Serial.printf("CPU Freq      : %u MHz\n", ESP.getCpuFreqMHz());
	Serial.printf("Flash Size    : %u MB @ %u MHz\n",
		ESP.getFlashChipSize() / (1024 * 1024), ESP.getFlashChipSpeed() / 1000000);
	Serial.printf("Sketch Size   : %u KB (Free OTA: %u KB)\n",
		ESP.getSketchSize() / 1024, ESP.getFreeSketchSpace() / 1024);
	Serial.printf("Heap Free/Tot : %u / %u KB (Min: %u KB, MaxBlk: %u KB)\n",
		ESP.getFreeHeap() / 1024, ESP.getHeapSize() / 1024,
		ESP.getMinFreeHeap() / 1024, ESP.getMaxAllocHeap() / 1024);
	Serial.printf("PSRAM         : %s (%u KB free / %u KB total)\n",
		psramFound() ? "YES" : "NO", ESP.getFreePsram() / 1024, ESP.getPsramSize() / 1024);
	Serial.printf("Chip Temp     : %.1f C (internal silicon)\n", readChipTemperatureC());
	Serial.printf("Reset Reason  : %s\n", resetReasonStr(esp_reset_reason()));
	Serial.printf("ESP-IDF Ver   : %s\n", esp_get_idf_version());
#ifdef ESP_ARDUINO_VERSION_MAJOR
	Serial.printf("Arduino Core  : v%d.%d.%d\n",
		ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);
#endif
	uint64_t efuse = ESP.getEfuseMac();
	Serial.printf("eFuse Base MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
		(uint8_t)(efuse >> 0), (uint8_t)(efuse >> 8), (uint8_t)(efuse >> 16),
		(uint8_t)(efuse >> 24), (uint8_t)(efuse >> 32), (uint8_t)(efuse >> 40));
	Serial.printf("Default Pins  : SDA=%d SCL=%d SCK=%d MISO=%d MOSI=%d CS=%d\n",
		PIN_I2C_SDA, PIN_I2C_SCL, PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, PIN_SD_CS);

	oledStatus(
		String(ESP.getChipModel()) + " r" + String(ESP.getChipRevision()),
		"CPU:" + String(ESP.getCpuFreqMHz()) + "MHz FL:" + String(ESP.getFlashChipSize() / (1024 * 1024)) + "MB",
		"Heap:" + String(ESP.getFreeHeap() / 1024) + "/" + String(ESP.getHeapSize() / 1024) + "K",
		"PSRAM:" + String(psramFound() ? String(ESP.getPsramSize() / 1024) + "K" : "None")
	);
}

// ---------------------------------------------------------------------------
// 2. I2C Bus Scanner
// ---------------------------------------------------------------------------
int cmdI2C() {
	Serial.printf("\n=== [2] I2C SCAN (SDA=%d, SCL=%d) ===\n", PIN_I2C_SDA, PIN_I2C_SCL);
	int found = 0;
	String firstLine = "None";
	for (uint8_t addr = 1; addr < 127; addr++) {
		Wire.beginTransmission(addr);
		uint8_t err = Wire.endTransmission();
		if (err == 0) {
			const char* guess = lookupI2C(addr);
			Serial.printf("  [FOUND] 0x%02X -> %s\n", addr, guess);
			if (found == 0) {
				char buf[24];
				snprintf(buf, sizeof(buf), "0x%02X %.15s", addr, guess);
				firstLine = String(buf);
			}
			found++;
		}
	}
	if (found == 0) {
		Serial.println(F("  No I2C devices responded. Check VCC/GND/SDA/SCL & pull-ups."));
	} else {
		Serial.printf("Total I2C devices found: %d\n", found);
	}
	oledStatus("I2C Scan Done", "Found: " + String(found), firstLine, "SDA:" + String(PIN_I2C_SDA) + " SCL:" + String(PIN_I2C_SCL));
	return found;
}

// ---------------------------------------------------------------------------
// 3. SPI MicroSD Test & Throughput
// ---------------------------------------------------------------------------
void cmdSD() {
	Serial.printf("\n=== [3] SPI MICROSD BENCHMARK (CS=%d SCK=%d MISO=%d MOSI=%d) ===\n",
		PIN_SD_CS, PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
	SPI.end();
	SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, PIN_SD_CS);
	if (!SD.begin(PIN_SD_CS, SPI, 4000000)) {
		Serial.println(F("  [FAIL] SD card not detected. Format FAT32 (<=32GB) & verify wiring."));
		oledStatus("SD Benchmark", "Status: NOT FOUND", "Check FAT32 & SPI", "CS=" + String(PIN_SD_CS));
		return;
	}

	uint8_t ct = SD.cardType();
	const char* ctStr = (ct == CARD_MMC) ? "MMC" : (ct == CARD_SD) ? "SD" : (ct == CARD_SDHC) ? "SDHC/SDXC" : "Unknown";
	uint64_t totalMB = SD.cardSize() / (1024ULL * 1024ULL);
	uint64_t usedMB = SD.usedBytes() / (1024ULL * 1024ULL);
	Serial.printf("  Card Type : %s\n", ctStr);
	Serial.printf("  Size/Used : %llu MB total, %llu MB used\n", totalMB, usedMB);

	// 16 KB temporary write + read benchmark
	const size_t BLOCK = 512;
	const int BLOCKS = 32; // 16 KB total
	uint8_t buf[BLOCK];
	for (size_t i = 0; i < BLOCK; i++) buf[i] = (uint8_t)(i & 0xFF);

	const char* tmpPath = "/_bdoc_tmp.bin";
	SD.remove(tmpPath);

	unsigned long t0 = micros();
	File f = SD.open(tmpPath, FILE_WRITE);
	float writeKBs = 0, readKBs = 0;
	bool ok = false;
	if (f) {
		for (int i = 0; i < BLOCKS; i++) f.write(buf, BLOCK);
		f.flush();
		f.close();
		unsigned long tw = micros() - t0;
		writeKBs = (BLOCKS * BLOCK / 1024.0f) / (tw / 1000000.0f);

		unsigned long t1 = micros();
		File fr = SD.open(tmpPath, FILE_READ);
		size_t totalRead = 0;
		if (fr) {
			while (fr.available()) {
				totalRead += fr.read(buf, BLOCK);
			}
			fr.close();
		}
		unsigned long tr = micros() - t1;
		readKBs = (totalRead / 1024.0f) / (tr / 1000000.0f);
		ok = (totalRead == BLOCKS * BLOCK);
		SD.remove(tmpPath);
	}

	Serial.printf("  R/W Check : %s | Write: %.1f KB/s | Read: %.1f KB/s\n",
		ok ? "PASS" : "FAIL", writeKBs, readKBs);
	oledStatus(
		"SD: " + String(ctStr) + " " + String((uint32_t)totalMB) + "MB",
		"Verify: " + String(ok ? "PASS" : "FAIL"),
		"W: " + String(writeKBs, 1) + " KB/s",
		"R: " + String(readKBs, 1) + " KB/s"
	);
}

// ---------------------------------------------------------------------------
// 4. WiFi Radio Check
// ---------------------------------------------------------------------------
void cmdWiFi() {
	Serial.println(F("\n=== [4] WIFI 2.4GHz RADIO CHECK ==="));
#if !BOARD_HAS_WIFI
	Serial.println(F("  Skipped: target chip has no WiFi radio."));
	oledStatus("WiFi Check", "Not supported", "on " BOARD_TARGET_NAME);
#else
	WiFi.mode(WIFI_STA);
	WiFi.disconnect();
	delay(80);
	unsigned long t0 = millis();
	int n = WiFi.scanNetworks(false, true);
	unsigned long ms = millis() - t0;
	Serial.printf("  Scan completed in %lu ms, %d AP(s) found.\n", ms, n);

	int bestIdx = -1;
	int bestRssi = -999;
	for (int i = 0; i < n; i++) {
		int r = WiFi.RSSI(i);
		if (r > bestRssi) { bestRssi = r; bestIdx = i; }
		if (i < 8) {
			Serial.printf("    Ch %2d | %4d dBm | %s\n",
				WiFi.channel(i), r,
				WiFi.SSID(i).length() ? WiFi.SSID(i).c_str() : "<hidden>");
		}
	}
	if (bestIdx >= 0) {
		oledStatus(
			"WiFi: " + String(n) + " APs",
			"Top: " + WiFi.SSID(bestIdx).substring(0, 14),
			String(bestRssi) + " dBm Ch " + String(WiFi.channel(bestIdx)),
			"Scan: " + String(ms) + " ms"
		);
	} else {
		oledStatus("WiFi Scan", "0 APs found", "Scan: " + String(ms) + " ms");
	}
	WiFi.scanDelete();
#endif
}

// ---------------------------------------------------------------------------
// 5. ADC1 Stability / Noise Check
// ---------------------------------------------------------------------------
void cmdADC() {
	Serial.println(F("\n=== [5] ADC1 STABILITY CHECK ==="));
#if PIN_SAFE_ADC < 0
	Serial.println(F("  Skipped: no default safe ADC pin for this target."));
	oledStatus("ADC Check", "N/A on target");
#else
	uint32_t sum = 0, minV = 99999, maxV = 0;
	const int N = 64;
	for (int i = 0; i < N; i++) {
		uint32_t mv = analogReadMilliVolts(PIN_SAFE_ADC);
		sum += mv;
		if (mv < minV) minV = mv;
		if (mv > maxV) maxV = mv;
		delay(2);
	}
	float avg = sum / (float)N;
	uint32_t jitter = maxV - minV;
	Serial.printf("  Pin GPIO%d (floating if unwired): avg=%.1f mV  min=%u  max=%u  jitter=%u mV\n",
		PIN_SAFE_ADC, avg, minV, maxV, jitter);
	oledStatus(
		"ADC1 GPIO" + String(PIN_SAFE_ADC),
		"Avg: " + String(avg, 0) + " mV",
		"Min/Max: " + String(minV) + "/" + String(maxV),
		"Jitter: " + String(jitter) + " mV"
	);
#endif
}

// ---------------------------------------------------------------------------
// 6. CPU Micro-Benchmark
// ---------------------------------------------------------------------------
static uint32_t crc32Update(uint32_t crc, const uint8_t* data, size_t len) {
	crc = ~crc;
	for (size_t i = 0; i < len; i++) {
		crc ^= data[i];
		for (int b = 0; b < 8; b++) {
			crc = (crc & 1) ? ((crc >> 1) ^ 0xEDB88320UL) : (crc >> 1);
		}
	}
	return ~crc;
}

void cmdBench() {
	Serial.println(F("\n=== [6] CPU MICRO-BENCHMARK ==="));

	// Integer mix loop
	volatile uint32_t acc = 0x12345678UL;
	unsigned long t0 = micros();
	for (uint32_t i = 0; i < 200000; i++) {
		acc = acc * 1664525UL + 1013904223UL + i;
	}
	unsigned long tInt = micros() - t0;

	// Floating-point loop
	volatile float f = 1.2345f;
	unsigned long t1 = micros();
	for (uint32_t i = 0; i < 100000; i++) {
		f = f * 1.00013f + 0.0007f;
		if (f > 1000.0f) f *= 0.001f;
	}
	unsigned long tFlt = micros() - t1;

	// CRC32 over 8 KB buffer
	static uint8_t blk[8192];
	for (size_t i = 0; i < sizeof(blk); i++) blk[i] = (uint8_t)(i * 37);
	unsigned long t2 = micros();
	volatile uint32_t crc = crc32Update(0, blk, sizeof(blk));
	unsigned long tCrc = micros() - t2;

	// Score (higher = faster, baseline normalized ~1000 for 240 MHz ESP32)
	float score = (1000000.0f / (float)(tInt + tFlt + tCrc)) * 50.0f;

	Serial.printf("  Int  (200k LCG) : %lu us  (chk=%08lX)\n", tInt, (unsigned long)acc);
	Serial.printf("  Flt  (100k MAC) : %lu us  (chk=%.2f)\n", tFlt, (float)f);
	Serial.printf("  CRC32 (8 KB)    : %lu us  (crc=%08lX)\n", tCrc, (unsigned long)crc);
	Serial.printf("  Composite Score : %.0f pts\n", score);

	oledStatus(
		"Bench: " + String((int)score) + " pts",
		"Int: " + String(tInt / 1000.0f, 1) + " ms",
		"Flt: " + String(tFlt / 1000.0f, 1) + " ms",
		"CRC: " + String(tCrc / 1000.0f, 1) + " ms"
	);
}

// ---------------------------------------------------------------------------
// 8. Export JSON Report (ready for GitHub issues!)
// ---------------------------------------------------------------------------
void cmdJSON() {
	Serial.println(F("\n--- COPY JSON BELOW FOR GITHUB ISSUES ---"));
	Serial.print(F("{"));
	Serial.printf("\"target\":\"%s\",", BOARD_TARGET_NAME);
	Serial.printf("\"chip\":\"%s\",", ESP.getChipModel());
	Serial.printf("\"rev\":%d,", ESP.getChipRevision());
	Serial.printf("\"cores\":%d,", ESP.getChipCores());
	Serial.printf("\"cpu_mhz\":%u,", ESP.getCpuFreqMHz());
	Serial.printf("\"flash_mb\":%u,", ESP.getFlashChipSize() / (1024 * 1024));
	Serial.printf("\"psram_kb\":%u,", ESP.getPsramSize() / 1024);
	Serial.printf("\"heap_free_kb\":%u,", ESP.getFreeHeap() / 1024);
	Serial.printf("\"heap_total_kb\":%u,", ESP.getHeapSize() / 1024);
	Serial.printf("\"idf\":\"%s\",", esp_get_idf_version());
#ifdef ESP_ARDUINO_VERSION_MAJOR
	Serial.printf("\"arduino_core\":\"%d.%d.%d\",",
		ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);
#endif
	Serial.printf("\"reset_reason\":\"%s\",", resetReasonStr(esp_reset_reason()));
	Serial.printf("\"oled_addr\":\"0x%02X\",", oledAddr);
	Serial.print(F("\"i2c_found\":["));
	bool first = true;
	for (uint8_t addr = 1; addr < 127; addr++) {
		Wire.beginTransmission(addr);
		if (Wire.endTransmission() == 0) {
			if (!first) Serial.print(',');
			Serial.printf("\"0x%02X\"", addr);
			first = false;
		}
	}
	Serial.println(F("]}"));
	Serial.println(F("-----------------------------------------"));
}

void printHelp() {
	Serial.println(F("\n=== BoardDoctor " FW_VERSION " Commands ==="));
	Serial.println(F("  1 / info   - Chip, flash, PSRAM, heap, MAC"));
	Serial.println(F("  2 / i2c    - I2C scanner + 30+ module lookup"));
	Serial.println(F("  3 / sd     - MicroSD R/W benchmark"));
	Serial.println(F("  4 / wifi   - 2.4 GHz WiFi radio test"));
	Serial.println(F("  5 / adc    - ADC1 voltage & noise check"));
	Serial.println(F("  6 / bench  - CPU micro-benchmark score"));
	Serial.println(F("  7 / all    - Run all diagnostics"));
	Serial.println(F("  8 / json   - Issue-ready JSON report"));
	Serial.println(F("  h / help   - Show this help"));
}

void runCommand(String cmd) {
	cmd.trim();
	cmd.toLowerCase();
	if (cmd.length() == 0) return;

	if (cmd == "1" || cmd == "info") cmdInfo();
	else if (cmd == "2" || cmd == "i2c") cmdI2C();
	else if (cmd == "3" || cmd == "sd") cmdSD();
	else if (cmd == "4" || cmd == "wifi") cmdWiFi();
	else if (cmd == "5" || cmd == "adc") cmdADC();
	else if (cmd == "6" || cmd == "bench") cmdBench();
	else if (cmd == "7" || cmd == "all") {
		cmdInfo();
		cmdI2C();
		cmdSD();
		cmdWiFi();
		cmdADC();
		cmdBench();
		cmdJSON();
	} else if (cmd == "8" || cmd == "json") cmdJSON();
	else if (cmd == "h" || cmd == "help" || cmd == "?") printHelp();
	else Serial.println("Unknown command: " + cmd + " (type 'help')");
}

void setup() {
	beginBoardSerial(115200);
	Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
	Wire.setClock(100000); // Conservative 100 kHz for reliable bus scanning

#if ENABLE_OLED
	oledAddr = detectOledAddress(Wire);
	if (oledAddr != 0) {
		#if OLED_DRIVER_SH1106
			oledReady = display.begin(oledAddr, true);
		#else
			oledReady = display.begin(SSD1306_SWITCHCAPVCC, oledAddr);
		#endif
	}
#endif

	Serial.println(F("\n==========================================="));
	Serial.println(F("   ESP32 BoardDoctor " FW_VERSION));
	Serial.println(F("   Serial/OLED Hardware Diagnostics"));
	Serial.println(F("==========================================="));
	cmdInfo();
	cmdI2C();
	printHelp();
}

void loop() {
	if (Serial.available()) {
		String line = Serial.readStringUntil('\n');
		runCommand(line);
	}
	delay(20);
}
