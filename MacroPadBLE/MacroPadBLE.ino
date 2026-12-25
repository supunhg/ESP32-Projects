/*
 * MacroPadBLE.ino - v1.0.0
 *
 * Dependency-Free Wireless Bluetooth Low Energy (BLE) Macro Keypad & Media Deck
 *
 * Notes:
 * - Uses ESP32's built-in BLEHIDDevice directly (no third-party BLE keyboard
 *   library needed; avoids Arduino-ESP32 v3.x String/std::string breakage).
 * - Works on BOTH Arduino-ESP32 v2.x (std::string) AND v3.x (String)!
 * - 4 switchable profiles via BOOT button (or Serial 'p'), displayed on OLED:
 *     0: MEDIA    -> Play/Pause, Next, Vol+, Vol-
 *     1: CODING   -> Copy (Ctrl+C), Paste (Ctrl+V), Undo (Ctrl+Z), Comment (Ctrl+/)
 *     2: BROWSER  -> New Tab (Ctrl+T), Close Tab (Ctrl+W), Reload (Ctrl+R), DevTools (F12)
 *     3: STREAM   -> F13, F14, F15, F16 (clean OBS / global hotkeys!)
 * - Supports 2x2 Keypad, 4 Push Buttons, or Serial test keys ('1'..'4', 'p')
 * - Compatible with ESP32, ESP32-S3, ESP32-C3, ESP32-C6, ESP32-H2
 *   (ESP32-S2 has no Bluetooth hardware, guarded below.)
 */

#include "esp32_board_config.h"

#if !BOARD_HAS_BLE || !defined(CONFIG_BT_ENABLED) || !defined(CONFIG_BLUEDROID_ENABLED)
	#error "MacroPadBLE requires Bluetooth/BLE Bluedroid support (ESP32, S3, C3, C6, H2; not ESP32-S2)."
#endif

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <HIDTypes.h>

#ifndef ENABLE_OLED
	#define ENABLE_OLED 1
#endif
#ifndef INPUT_MODE_BUTTONS
	#define INPUT_MODE_BUTTONS 0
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

#if !INPUT_MODE_BUTTONS
	#include <Keypad.h>
	const byte KP_ROWS = 2;
	const byte KP_COLS = 2;
	char kpKeys[KP_ROWS][KP_COLS] = {
		{'1', '2'},
		{'3', '4'}
	};
	byte kpRowPins[KP_ROWS] = {PIN_KEY_ROW_0, PIN_KEY_ROW_1};
	byte kpColPins[KP_COLS] = {PIN_KEY_COL_0, PIN_KEY_COL_1};
	Keypad keypad = Keypad(makeKeymap(kpKeys), kpRowPins, kpColPins, KP_ROWS, KP_COLS);
#endif

// Arduino-ESP32 v2.x uses std::string; v3.x uses Arduino String in BLE APIs
#if ESP32_PROJECTS_CORE_MAJOR >= 3
	#define BLE_STR(s) String(s)
#else
	#define BLE_STR(s) std::string(s)
#endif

// Standard USB HID modifier bitmasks & keycodes
#define MOD_CTRL   0x01
#define MOD_SHIFT  0x02
#define MOD_ALT    0x04
#define MOD_GUI    0x08

#define KEY_C      0x06
#define KEY_R      0x15
#define KEY_T      0x17
#define KEY_V      0x19
#define KEY_W      0x1A
#define KEY_Z      0x1D
#define KEY_SLASH  0x38
#define KEY_F12    0x45
#define KEY_F13    0x68
#define KEY_F14    0x69
#define KEY_F15    0x6A
#define KEY_F16    0x6B

// Consumer Control media bitmasks (matches Report ID 2 below)
#define MEDIA_PLAY_PAUSE  0x01
#define MEDIA_NEXT        0x02
#define MEDIA_VOL_UP      0x04
#define MEDIA_VOL_DOWN    0x08

// Combined Keyboard (ID 1) + Consumer Control (ID 2) HID Report Descriptor
static const uint8_t REPORT_MAP[] = {
	// Keyboard (Report ID 1)
	USAGE_PAGE(1),      0x01,       // Generic Desktop
	USAGE(1),           0x06,       // Keyboard
	COLLECTION(1),      0x01,       // Application
	REPORT_ID(1),       0x01,
	USAGE_PAGE(1),      0x07,       // Key Codes
	USAGE_MINIMUM(1),   0xE0,
	USAGE_MAXIMUM(1),   0xE7,
	LOGICAL_MINIMUM(1), 0x00,
	LOGICAL_MAXIMUM(1), 0x01,
	REPORT_SIZE(1),     0x01,
	REPORT_COUNT(1),    0x08,
	HIDINPUT(1),        0x02,       // Modifier byte
	REPORT_COUNT(1),    0x01,
	REPORT_SIZE(1),     0x08,
	HIDINPUT(1),        0x01,       // Reserved byte
	REPORT_COUNT(1),    0x06,
	REPORT_SIZE(1),     0x08,
	LOGICAL_MINIMUM(1), 0x00,
	LOGICAL_MAXIMUM(1), 0x6F,
	USAGE_PAGE(1),      0x07,
	USAGE_MINIMUM(1),   0x00,
	USAGE_MAXIMUM(1),   0x6F,
	HIDINPUT(1),        0x00,       // 6 key slots
	END_COLLECTION(0),

	// Consumer Media Keys (Report ID 2)
	USAGE_PAGE(1),      0x0C,       // Consumer Devices
	USAGE(1),           0x01,       // Consumer Control
	COLLECTION(1),      0x01,       // Application
	REPORT_ID(1),       0x02,
	LOGICAL_MINIMUM(1), 0x00,
	LOGICAL_MAXIMUM(1), 0x01,
	REPORT_SIZE(1),     0x01,
	REPORT_COUNT(1),    0x04,
	USAGE(1),           0xCD,       // Play/Pause
	USAGE(1),           0xB5,       // Scan Next Track
	USAGE(1),           0xE9,       // Volume Up
	USAGE(1),           0xEA,       // Volume Down
	HIDINPUT(1),        0x02,
	REPORT_COUNT(1),    0x04,       // 4-bit padding
	HIDINPUT(1),        0x01,
	END_COLLECTION(0)
};

struct MacroKey {
	const char* label;
	bool isMedia;
	uint8_t mod;
	uint8_t code;
};

struct MacroProfile {
	const char* name;
	MacroKey keys[4];
};

static const MacroProfile PROFILES[4] = {
	{"MEDIA", {
		{"Play/P", true,  0, MEDIA_PLAY_PAUSE},
		{"Next",   true,  0, MEDIA_NEXT},
		{"Vol +",  true,  0, MEDIA_VOL_UP},
		{"Vol -",  true,  0, MEDIA_VOL_DOWN}
	}},
	{"CODING", {
		{"Copy",   false, MOD_CTRL, KEY_C},
		{"Paste",  false, MOD_CTRL, KEY_V},
		{"Undo",   false, MOD_CTRL, KEY_Z},
		{"Cmnt",   false, MOD_CTRL, KEY_SLASH}
	}},
	{"BROWSER", {
		{"NewTab", false, MOD_CTRL, KEY_T},
		{"Close",  false, MOD_CTRL, KEY_W},
		{"Reload", false, MOD_CTRL, KEY_R},
		{"DevTls", false, 0,        KEY_F12}
	}},
	{"STREAM", {
		{"F13",    false, 0, KEY_F13},
		{"F14",    false, 0, KEY_F14},
		{"F15",    false, 0, KEY_F15},
		{"F16",    false, 0, KEY_F16}
	}}
};

BLEHIDDevice* hid = nullptr;
BLECharacteristic* inputKbd = nullptr;
BLECharacteristic* inputMedia = nullptr;
bool bleConnected = false;
bool oledReady = false;
int profileIdx = 0;
String lastSent = "Ready";
unsigned long lastBtnMs[5] = {0, 0, 0, 0, 0};

class ServerCB : public BLEServerCallbacks {
	void onConnect(BLEServer* s) override {
		(void)s;
		bleConnected = true;
		Serial.println(F("[BLE] Host connected!"));
	}
	void onDisconnect(BLEServer* s) override {
		bleConnected = false;
		Serial.println(F("[BLE] Disconnected, restarting advertising."));
		s->getAdvertising()->start();
	}
};

void sendKeyboardTap(uint8_t mod, uint8_t keycode) {
	uint8_t report[8] = {mod, 0x00, keycode, 0, 0, 0, 0, 0};
	inputKbd->setValue(report, sizeof(report));
	inputKbd->notify();
	delay(18);
	uint8_t empty[8] = {0};
	inputKbd->setValue(empty, sizeof(empty));
	inputKbd->notify();
}

void sendMediaTap(uint8_t mask) {
	uint8_t report[1] = {mask};
	inputMedia->setValue(report, 1);
	inputMedia->notify();
	delay(20);
	uint8_t empty[1] = {0};
	inputMedia->setValue(empty, 1);
	inputMedia->notify();
}

void renderOLED() {
#if ENABLE_OLED
	if (!oledReady) return;
	const MacroProfile& p = PROFILES[profileIdx];
	display.clearDisplay();
	display.setTextSize(1);
	display.setTextColor(COL_WHITE);
	display.setCursor(0, 0);
	display.printf("Macro:%-7s %s", p.name, bleConnected ? "[BLE]" : "[WAIT]");
	display.drawLine(0, 9, 127, 9, COL_WHITE);

	// 2x2 visual button grid matching physical keypad!
	for (int i = 0; i < 4; i++) {
		int col = i % 2;
		int row = i / 2;
		int x = col * 64 + 2;
		int y = 13 + row * 19;
		display.drawRoundRect(x, y, 60, 16, 3, COL_WHITE);
		display.setCursor(x + 6, y + 4);
		display.print(p.keys[i].label);
	}
	display.setCursor(0, 55);
	display.print("Last:" + lastSent.substring(0, 10) + " BOOT:P");
	display.display();
#endif
}

void fireMacro(int idx) {
	if (idx < 0 || idx > 3) return;
	const MacroKey& mk = PROFILES[profileIdx].keys[idx];
	lastSent = mk.label;
	buzzerPlay(PIN_BUZZER, 720 + idx * 70, 20);
	if (!bleConnected) {
		Serial.printf("[KEY %d] %s (BLE not paired yet)\n", idx + 1, mk.label);
		renderOLED();
		return;
	}
	if (mk.isMedia) sendMediaTap(mk.code);
	else sendKeyboardTap(mk.mod, mk.code);
	Serial.printf("[BLE TX] %s (%s)\n", mk.label, PROFILES[profileIdx].name);
	renderOLED();
}

void initBLE() {
	BLEDevice::init(BLE_STR("ESP32-MacroPad"));
	BLEServer* server = BLEDevice::createServer();
	server->setCallbacks(new ServerCB());

	hid = new BLEHIDDevice(server);
	inputKbd = hid->inputReport(1);
	inputMedia = hid->inputReport(2);

	hid->manufacturer()->setValue(BLE_STR("ESP32-Projects"));
	hid->pnp(0x02, 0xE502, 0xA111, 0x0210);
	hid->hidInfo(0x00, 0x01);

	BLESecurity* sec = new BLESecurity();
	sec->setAuthenticationMode(ESP_LE_AUTH_BOND);

	hid->reportMap((uint8_t*)REPORT_MAP, sizeof(REPORT_MAP));
	hid->startServices();
	hid->setBatteryLevel(100);

	BLEAdvertising* adv = server->getAdvertising();
	adv->setAppearance(HID_KEYBOARD);
	adv->addServiceUUID(hid->hidService()->getUUID());
	adv->start();

	Serial.println(F("[BLE] Advertising as 'ESP32-MacroPad'. Pair from Bluetooth settings!"));
}

void setup() {
	beginBoardSerial(115200);
	pinMode(PIN_BTN_ACTION, INPUT_PULLUP);
#if INPUT_MODE_BUTTONS
	pinMode(PIN_BTN_UP, INPUT_PULLUP);
	pinMode(PIN_BTN_DOWN, INPUT_PULLUP);
	pinMode(PIN_BTN_LEFT, INPUT_PULLUP);
	pinMode(PIN_BTN_RIGHT, INPUT_PULLUP);
#endif

#if ENABLE_OLED
	Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
	Wire.setClock(OLED_I2C_FREQ);
	uint8_t addr = detectOledAddress(Wire);
	if (addr != 0) {
		#if OLED_DRIVER_SH1106
			oledReady = display.begin(addr, true);
		#else
			oledReady = display.begin(SSD1306_SWITCHCAPVCC, addr);
		#endif
	}
#endif

	initBLE();
	renderOLED();
}

void loop() {
	unsigned long now = millis();
	static bool lastConn = false;
	if (lastConn != bleConnected) {
		lastConn = bleConnected;
		renderOLED();
	}

	// Serial shortcuts ('1'..'4' fire keys, 'p' switches profile)
	if (Serial.available()) {
		char c = (char)Serial.read();
		if (c >= '1' && c <= '4') fireMacro(c - '1');
		else if (c == 'p' || c == 'P') {
			profileIdx = (profileIdx + 1) % 4;
			Serial.printf("[PROFILE] %s\n", PROFILES[profileIdx].name);
			renderOLED();
		}
	}

	// BOOT button cycles profile
	if (digitalRead(PIN_BTN_ACTION) == LOW && (now - lastBtnMs[4] > 280)) {
		lastBtnMs[4] = now;
		profileIdx = (profileIdx + 1) % 4;
		buzzerPlay(PIN_BUZZER, 500, 30);
		renderOLED();
	}

#if INPUT_MODE_BUTTONS
	const int pins[4] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT};
	for (int i = 0; i < 4; i++) {
		if (digitalRead(pins[i]) == LOW && (now - lastBtnMs[i] > 220)) {
			lastBtnMs[i] = now;
			fireMacro(i);
		}
	}
#else
	char k = keypad.getKey();
	if (k >= '1' && k <= '4') fireMacro(k - '1');
#endif

	delay(15);
}
