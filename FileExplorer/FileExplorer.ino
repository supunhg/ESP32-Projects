/*
 * FileExplorer.ino - v2.0.0
 *
 * Cross-chip ESP32 SD Card File Browser & Hex/Text Viewer
 *
 * Features (v2.0):
 * - Multi-chip safe defaults via esp32_board_config.h (ESP32, S2, S3, C3, C6, H2)
 * - Auto-detects OLED I2C address (0x3C / 0x3D) and supports SSD1306 or SH1106
 * - Graceful headless fallback: works fully over USB Serial even with NO OLED!
 * - True subdirectory navigation with folders-first alphabetical sorting
 * - Scrollable text viewer + line-wrap toggle + binary HEX dump viewer
 * - File metadata panel (path, size, SD free/total), create note, delete w/ confirm
 * - Supports 2x2 matrix keypad, 4 push buttons, or Serial keyboard (u/d/r/l/h/i/n/x)
 * - Compatible with Arduino-ESP32 v2.x & v3.x
 *
 * Libraries required:
 * - Adafruit GFX Library
 * - Adafruit SSD1306 (or Adafruit SH110X when OLED_DRIVER_SH1106=1)
 * - Keypad (only when INPUT_MODE_BUTTONS == 0)
 */

#include "esp32_board_config.h"
#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>

#ifndef ENABLE_OLED
	#define ENABLE_OLED 1
#endif

#ifndef INPUT_MODE_BUTTONS
	#define INPUT_MODE_BUTTONS 0
#endif

#if ENABLE_OLED
	#if OLED_DRIVER_SH1106
		#include <Adafruit_SH110X.h>
		Adafruit_SH1106G display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET_PIN);
		#define OLED_COLOR_WHITE SH110X_WHITE
		#define OLED_COLOR_BLACK SH110X_BLACK
	#else
		#include <Adafruit_SSD1306.h>
		Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET_PIN);
		#define OLED_COLOR_WHITE SSD1306_WHITE
		#define OLED_COLOR_BLACK SSD1306_BLACK
	#endif
#endif

#if !INPUT_MODE_BUTTONS
	#include <Keypad.h>
	const byte KP_ROWS = 2;
	const byte KP_COLS = 2;
	char kpKeys[KP_ROWS][KP_COLS] = {
		{'U', 'D'},
		{'L', 'R'}
	};
	byte kpRowPins[KP_ROWS] = {PIN_KEY_ROW_0, PIN_KEY_ROW_1};
	byte kpColPins[KP_COLS] = {PIN_KEY_COL_0, PIN_KEY_COL_1};
	Keypad keypad = Keypad(makeKeymap(kpKeys), kpRowPins, kpColPins, KP_ROWS, KP_COLS);
#endif

#define FW_VERSION        "v2.0.0"
#define MAX_ENTRIES       64
#define VISIBLE_ROWS      4
#define VIEW_LINES        4
#define MAX_LINE_CHARS    21
#define HEX_BYTES_PER_ROW 4
#define HEX_VISIBLE_ROWS  4

struct FsEntry {
	String name;
	size_t size;
	bool isDir;
};

enum AppMode {
	MODE_BROWSE,
	MODE_VIEW_TEXT,
	MODE_VIEW_HEX,
	MODE_FILE_INFO,
	MODE_ACTIONS,
	MODE_CONFIRM_DELETE
};

FsEntry entries[MAX_ENTRIES];
int entryCount = 0;
int selectedIdx = 0;
int listOffset = 0;

String currentDir = "/";
String activeFilePath = "";
size_t activeFileSize = 0;

AppMode mode = MODE_BROWSE;
bool oledReady = false;
bool sdReady = false;
bool wrapLines = false;

uint32_t textLineOffset = 0;
uint32_t textTotalLines = 0;
uint32_t hexOffset = 0;

int actionIdx = 0;
const char* actionLabels[] = {
	"View Text",
	"View Hex",
	"File Info",
	"New Note",
	"Delete File",
	"Refresh SD"
};
const int ACTION_COUNT = sizeof(actionLabels) / sizeof(actionLabels[0]);

unsigned long lastBtnMs[4] = {0, 0, 0, 0};

// ---------------------------------------------------------------------------
// Utility helpers
// ---------------------------------------------------------------------------
String fmtSize(uint64_t bytes) {
	if (bytes < 1024ULL) return String((uint32_t)bytes) + "B";
	if (bytes < 1024ULL * 1024ULL) return String((float)bytes / 1024.0f, 1) + "KB";
	if (bytes < 1024ULL * 1024ULL * 1024ULL) return String((float)bytes / (1024.0f * 1024.0f), 1) + "MB";
	return String((float)bytes / (1024.0f * 1024.0f * 1024.0f), 2) + "GB";
}

String joinPath(const String& dir, const String& name) {
	if (dir == "/") return "/" + name;
	return dir + "/" + name;
}

String parentDir(const String& dir) {
	if (dir == "/" || dir.length() <= 1) return "/";
	int lastSlash = dir.lastIndexOf('/');
	if (lastSlash <= 0) return "/";
	return dir.substring(0, lastSlash);
}

String truncate(const String& s, size_t maxLen) {
	if (s.length() <= maxLen) return s;
	if (maxLen <= 2) return s.substring(0, maxLen);
	return s.substring(0, maxLen - 2) + "..";
}

bool isBinarySample(const String& path) {
	File f = SD.open(path, FILE_READ);
	if (!f) return false;
	uint8_t buf[64];
	int n = f.read(buf, sizeof(buf));
	f.close();
	if (n <= 0) return false;
	int odd = 0;
	for (int i = 0; i < n; i++) {
		uint8_t c = buf[i];
		if (c == 0) return true;
		if (c < 0x09 || (c > 0x0D && c < 0x20)) odd++;
	}
	return odd > (n / 4);
}

// ---------------------------------------------------------------------------
// Input handling (Keypad / Push Buttons / USB Serial)
// ---------------------------------------------------------------------------
char readCommand() {
	// Serial keyboard fallback (great for headless testing!)
	if (Serial.available()) {
		char c = (char)Serial.read();
		if (c == 'u' || c == 'U' || c == 'w' || c == 'W') return 'U';
		if (c == 'd' || c == 'D' || c == 's' || c == 'S') return 'D';
		if (c == 'l' || c == 'L' || c == 'a' || c == 'A' || c == 'q' || c == 'Q') return 'L';
		if (c == 'r' || c == 'R' || c == '\n' || c == '\r') return 'R';
		if (c == 'i' || c == 'I') return 'I';
		if (c == 'h' || c == 'H') return 'H';
		if (c == 'n' || c == 'N') return 'N';
		if (c == 'x' || c == 'X') return 'X';
		if (c == 'm' || c == 'M') return 'M';
	}

#if INPUT_MODE_BUTTONS
	const int pins[4] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT};
	const char map[4] = {'U', 'D', 'L', 'R'};
	unsigned long now = millis();
	for (int i = 0; i < 4; i++) {
		if (digitalRead(pins[i]) == LOW && (now - lastBtnMs[i] > 170)) {
			lastBtnMs[i] = now;
			return map[i];
		}
	}
	return 0;
#else
	char k = keypad.getKey();
	if (k) return k;
	if (digitalRead(PIN_BTN_ACTION) == LOW && (millis() - lastBtnMs[0] > 260)) {
		lastBtnMs[0] = millis();
		return 'M'; // BOOT button opens quick Actions menu
	}
	return 0;
#endif
}

// ---------------------------------------------------------------------------
// SD scanning & sorting (folders first, case-insensitive alphabetical)
// ---------------------------------------------------------------------------
void sortEntries() {
	for (int i = 0; i < entryCount - 1; i++) {
		for (int j = i + 1; j < entryCount; j++) {
			bool swapIt = false;
			if (entries[i].isDir != entries[j].isDir) {
				swapIt = (!entries[i].isDir && entries[j].isDir);
			} else {
				String a = entries[i].name;
				String b = entries[j].name;
				a.toLowerCase();
				b.toLowerCase();
				if (a > b) swapIt = true;
			}
			if (swapIt) {
				FsEntry tmp = entries[i];
				entries[i] = entries[j];
				entries[j] = tmp;
			}
		}
	}
}

void scanDirectory(const String& path) {
	entryCount = 0;
	selectedIdx = 0;
	listOffset = 0;

	if (!sdReady) return;
	File dir = SD.open(path);
	if (!dir || !dir.isDirectory()) {
		if (dir) dir.close();
		Serial.println(F("[SD] Cannot open directory."));
		return;
	}

	if (path != "/") {
		entries[entryCount++] = {"..", 0, true};
	}

	File entry = dir.openNextFile();
	while (entry && entryCount < MAX_ENTRIES) {
		String name = baseFileName(entry.name());
		if (name.length() > 0 && name != "." && name != "..") {
			entries[entryCount].name = name;
			entries[entryCount].isDir = entry.isDirectory();
			entries[entryCount].size = entry.isDirectory() ? 0 : (size_t)entry.size();
			entryCount++;
		}
		entry.close();
		entry = dir.openNextFile();
	}
	dir.close();

	// Keep ".." pinned at index 0
	if (path != "/" && entryCount > 2) {
		for (int i = 1; i < entryCount - 1; i++) {
			for (int j = i + 1; j < entryCount; j++) {
				bool swapIt = false;
				if (entries[i].isDir != entries[j].isDir) {
					swapIt = (!entries[i].isDir && entries[j].isDir);
				} else {
					String a = entries[i].name;
					String b = entries[j].name;
					a.toLowerCase();
					b.toLowerCase();
					if (a > b) swapIt = true;
				}
				if (swapIt) {
					FsEntry tmp = entries[i];
					entries[i] = entries[j];
					entries[j] = tmp;
				}
			}
		}
	} else {
		sortEntries();
	}
}

uint32_t countFileLines(const String& path) {
	File f = SD.open(path, FILE_READ);
	if (!f) return 0;
	uint32_t lines = 0;
	while (f.available()) {
		if (f.read() == '\n') lines++;
	}
	f.close();
	return lines + 1;
}

void createSampleNote() {
	if (!sdReady) return;
	int idx = 1;
	String path;
	do {
		path = joinPath(currentDir, "note_" + String(idx) + ".txt");
		idx++;
	} while (SD.exists(path) && idx < 99);

	File f = SD.open(path, FILE_WRITE);
	if (f) {
		f.println("ESP32 FileExplorer " FW_VERSION);
		f.print("Board: ");
		f.println(BOARD_TARGET_NAME);
		f.print("Uptime(ms): ");
		f.println(millis());
		f.print("Free Heap: ");
		f.println(ESP.getFreeHeap());
		f.println("Line 5: Scroll with U/D!");
		f.println("Line 6: Press L to exit.");
		f.close();
		Serial.print(F("[SD] Created "));
		Serial.println(path);
	}
	scanDirectory(currentDir);
}

// ---------------------------------------------------------------------------
// Rendering (OLED + Serial mirror)
// ---------------------------------------------------------------------------
void oledHeader(const String& title) {
#if ENABLE_OLED
	if (!oledReady) return;
	display.clearDisplay();
	display.setTextSize(1);
	display.setTextColor(OLED_COLOR_WHITE);
	display.setCursor(0, 0);
	display.print(truncate(title, 21));
	display.drawLine(0, 9, OLED_WIDTH - 1, 9, OLED_COLOR_WHITE);
#else
	(void)title;
#endif
}

void oledFooter(const String& hint) {
#if ENABLE_OLED
	if (!oledReady) return;
	display.drawLine(0, 54, OLED_WIDTH - 1, 54, OLED_COLOR_WHITE);
	display.setTextColor(OLED_COLOR_WHITE);
	display.setCursor(0, 56);
	display.print(truncate(hint, 21));
	display.display();
#else
	(void)hint;
#endif
}

void renderBrowse() {
	String header = (currentDir == "/") ? "SD:/" : "SD:" + currentDir;
	Serial.println("\n=== " + header + " (" + String(entryCount) + ") ===");
	for (int i = 0; i < entryCount; i++) {
		Serial.print(i == selectedIdx ? "> " : "  ");
		if (entries[i].isDir) {
			Serial.println("[" + entries[i].name + "]");
		} else {
			Serial.println(entries[i].name + "  (" + fmtSize(entries[i].size) + ")");
		}
	}
	if (entryCount == 0) {
		Serial.println(sdReady ? "  (empty directory)" : "  (SD not mounted)");
	}

#if ENABLE_OLED
	if (!oledReady) return;
	oledHeader(header);
	if (!sdReady) {
		display.setCursor(0, 18);
		display.println(F("SD Card Not Found"));
		display.setCursor(0, 30);
		display.println(F("Check FAT32 & SPI"));
		oledFooter("R:Retry  BOOT:Menu");
		return;
	}
	if (entryCount == 0) {
		display.setCursor(0, 24);
		display.println(F("(Empty folder)"));
		oledFooter("L:Up  BOOT:Menu");
		return;
	}

	for (int i = 0; i < VISIBLE_ROWS && (listOffset + i) < entryCount; i++) {
		int idx = listOffset + i;
		int y = 12 + i * 10;
		if (idx == selectedIdx) {
			display.fillRect(0, y - 1, OLED_WIDTH, 9, OLED_COLOR_WHITE);
			display.setTextColor(OLED_COLOR_BLACK);
		} else {
			display.setTextColor(OLED_COLOR_WHITE);
		}
		display.setCursor(1, y);
		String label = entries[idx].isDir ? ("/" + entries[idx].name) : entries[idx].name;
		if (entries[idx].isDir) {
			display.print(truncate(label, 20));
		} else {
			String sz = fmtSize(entries[idx].size);
			int nameW = 20 - (int)sz.length() - 1;
			if (nameW < 6) nameW = 6;
			display.print(truncate(label, nameW));
			int xPos = OLED_WIDTH - (int)sz.length() * 6 - 1;
			display.setCursor(xPos, y);
			display.print(sz);
		}
		display.setTextColor(OLED_COLOR_WHITE);
	}
	oledFooter("U/D R:Open BOOT:Act");
#endif
}

void renderTextView() {
	File f = SD.open(activeFilePath, FILE_READ);
	if (!f) {
		mode = MODE_BROWSE;
		renderBrowse();
		return;
	}

	uint32_t curLine = 0;
	while (curLine < textLineOffset && f.available()) {
		if (f.read() == '\n') curLine++;
	}

	String shown[VIEW_LINES];
	int count = 0;
	while (f.available() && count < VIEW_LINES) {
		String line = f.readStringUntil('\n');
		line.replace("\r", "");
		shown[count++] = line;
	}
	f.close();

	Serial.println("\n--- TEXT: " + activeFilePath + " (L" + String(textLineOffset + 1) + "/" + String(textTotalLines) + ") ---");
	for (int i = 0; i < count; i++) Serial.println(shown[i]);

#if ENABLE_OLED
	if (!oledReady) return;
	oledHeader(baseFileName(activeFilePath.c_str()));
	display.setTextColor(OLED_COLOR_WHITE);
	for (int i = 0; i < count; i++) {
		display.setCursor(0, 12 + i * 10);
		display.print(truncate(shown[i], MAX_LINE_CHARS));
	}
	String foot = "L:" + String(textLineOffset + 1) + "/" + String(textTotalLines) + " R:Hex Lft:Bk";
	oledFooter(foot);
#endif
}

void renderHexView() {
	File f = SD.open(activeFilePath, FILE_READ);
	if (!f) {
		mode = MODE_BROWSE;
		renderBrowse();
		return;
	}

	f.seek(hexOffset);
	Serial.println("\n--- HEX: " + activeFilePath + " @0x" + String(hexOffset, HEX) + " ---");

#if ENABLE_OLED
	if (oledReady) {
		oledHeader("HEX " + baseFileName(activeFilePath.c_str()));
		display.setTextColor(OLED_COLOR_WHITE);
	}
#endif

	for (int r = 0; r < HEX_VISIBLE_ROWS; r++) {
		uint32_t addr = hexOffset + r * HEX_BYTES_PER_ROW;
		if (addr >= activeFileSize) break;
		uint8_t buf[HEX_BYTES_PER_ROW];
		int n = f.read(buf, HEX_BYTES_PER_ROW);
		if (n <= 0) break;

		char line[32];
		int pos = snprintf(line, sizeof(line), "%04lX:", (unsigned long)(addr & 0xFFFF));
		for (int b = 0; b < HEX_BYTES_PER_ROW && pos < (int)sizeof(line) - 4; b++) {
			if (b < n) pos += snprintf(line + pos, sizeof(line) - pos, "%02X ", buf[b]);
			else pos += snprintf(line + pos, sizeof(line) - pos, "   ");
		}
		char asc[HEX_BYTES_PER_ROW + 1];
		for (int b = 0; b < n; b++) {
			asc[b] = (buf[b] >= 32 && buf[b] <= 126) ? (char)buf[b] : '.';
		}
		asc[n] = '\0';
		Serial.print(line);
		Serial.println(asc);

#if ENABLE_OLED
		if (oledReady) {
			display.setCursor(0, 12 + r * 10);
			String rowStr = String(line) + String(asc);
			display.print(truncate(rowStr, 21));
		}
#endif
	}
	f.close();

#if ENABLE_OLED
	if (oledReady) {
		oledFooter("U/D:Pg R:Txt L:Back");
	}
#endif
}

void renderFileInfo() {
	Serial.println("\n--- FILE INFO ---");
	Serial.println("Path: " + activeFilePath);
	Serial.println("Size: " + String(activeFileSize) + " bytes (" + fmtSize(activeFileSize) + ")");
	Serial.println("SD Used: " + fmtSize(SD.usedBytes()) + " / " + fmtSize(SD.totalBytes()));

#if ENABLE_OLED
	if (!oledReady) return;
	oledHeader("File Info");
	display.setCursor(0, 12);
	display.print(truncate(baseFileName(activeFilePath.c_str()), 21));
	display.setCursor(0, 22);
	display.print("Size: " + fmtSize(activeFileSize));
	display.setCursor(0, 32);
	display.print("Type: " + String(isBinarySample(activeFilePath) ? "Binary" : "Text"));
	display.setCursor(0, 42);
	display.print("SD:" + fmtSize(SD.usedBytes()) + "/" + fmtSize(SD.totalBytes()));
	oledFooter("L:Back  R:Open");
#endif
}

void renderActions() {
	Serial.println("\n--- ACTIONS ---");
	for (int i = 0; i < ACTION_COUNT; i++) {
		Serial.println(String(i == actionIdx ? "> " : "  ") + actionLabels[i]);
	}
#if ENABLE_OLED
	if (!oledReady) return;
	oledHeader("Quick Actions");
	int start = (actionIdx >= VISIBLE_ROWS) ? actionIdx - VISIBLE_ROWS + 1 : 0;
	for (int i = 0; i < VISIBLE_ROWS && (start + i) < ACTION_COUNT; i++) {
		int idx = start + i;
		int y = 12 + i * 10;
		if (idx == actionIdx) {
			display.fillRect(0, y - 1, OLED_WIDTH, 9, OLED_COLOR_WHITE);
			display.setTextColor(OLED_COLOR_BLACK);
		} else {
			display.setTextColor(OLED_COLOR_WHITE);
		}
		display.setCursor(2, y);
		display.print(actionLabels[idx]);
		display.setTextColor(OLED_COLOR_WHITE);
	}
	oledFooter("U/D  R:Run  L:Back");
#endif
}

void renderConfirmDelete() {
	Serial.println("\nConfirm delete: " + activeFilePath + " (R=YES, L=NO)");
#if ENABLE_OLED
	if (!oledReady) return;
	oledHeader("Confirm Delete?");
	display.setCursor(0, 18);
	display.print(truncate(baseFileName(activeFilePath.c_str()), 21));
	display.setCursor(0, 34);
	display.print(F("This cannot be undone"));
	oledFooter("R:DELETE   L:Cancel");
#endif
}

void render() {
	switch (mode) {
		case MODE_BROWSE:         renderBrowse(); break;
		case MODE_VIEW_TEXT:      renderTextView(); break;
		case MODE_VIEW_HEX:       renderHexView(); break;
		case MODE_FILE_INFO:      renderFileInfo(); break;
		case MODE_ACTIONS:        renderActions(); break;
		case MODE_CONFIRM_DELETE: renderConfirmDelete(); break;
	}
}

void openSelectedEntry() {
	if (!sdReady || entryCount == 0) return;
	FsEntry& e = entries[selectedIdx];
	if (e.isDir) {
		if (e.name == "..") {
			currentDir = parentDir(currentDir);
		} else {
			currentDir = joinPath(currentDir, e.name);
		}
		scanDirectory(currentDir);
		return;
	}
	activeFilePath = joinPath(currentDir, e.name);
	activeFileSize = e.size;
	textLineOffset = 0;
	hexOffset = 0;
	if (isBinarySample(activeFilePath)) {
		mode = MODE_VIEW_HEX;
	} else {
		textTotalLines = countFileLines(activeFilePath);
		mode = MODE_VIEW_TEXT;
	}
}

bool mountSD() {
	SPI.end();
	SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, PIN_SD_CS);
	sdReady = SD.begin(PIN_SD_CS, SPI, 4000000);
	if (sdReady) {
		Serial.print(F("[SD] Mounted. Card size: "));
		Serial.println(fmtSize(SD.cardSize()));
		scanDirectory(currentDir);
	} else {
		Serial.println(F("[SD] Mount failed. Format FAT32 and verify SPI pins."));
	}
	return sdReady;
}

void handleCommand(char cmd) {
	if (mode == MODE_BROWSE) {
		if (cmd == 'U' && entryCount > 0) {
			if (selectedIdx > 0) selectedIdx--;
			if (selectedIdx < listOffset) listOffset = selectedIdx;
		} else if (cmd == 'D' && entryCount > 0) {
			if (selectedIdx < entryCount - 1) selectedIdx++;
			if (selectedIdx >= listOffset + VISIBLE_ROWS) listOffset = selectedIdx - VISIBLE_ROWS + 1;
		} else if (cmd == 'R') {
			if (!sdReady) mountSD();
			else openSelectedEntry();
		} else if (cmd == 'L') {
			if (currentDir != "/") {
				currentDir = parentDir(currentDir);
				scanDirectory(currentDir);
			}
		} else if (cmd == 'M' || cmd == 'I') {
			if (sdReady && entryCount > 0 && !entries[selectedIdx].isDir) {
				activeFilePath = joinPath(currentDir, entries[selectedIdx].name);
				activeFileSize = entries[selectedIdx].size;
			}
			actionIdx = 0;
			mode = MODE_ACTIONS;
		} else if (cmd == 'N') {
			createSampleNote();
		} else if (cmd == 'H' && sdReady && entryCount > 0 && !entries[selectedIdx].isDir) {
			activeFilePath = joinPath(currentDir, entries[selectedIdx].name);
			activeFileSize = entries[selectedIdx].size;
			hexOffset = 0;
			mode = MODE_VIEW_HEX;
		} else if (cmd == 'X' && sdReady && entryCount > 0 && !entries[selectedIdx].isDir) {
			activeFilePath = joinPath(currentDir, entries[selectedIdx].name);
			activeFileSize = entries[selectedIdx].size;
			mode = MODE_CONFIRM_DELETE;
		}
	} else if (mode == MODE_VIEW_TEXT) {
		if (cmd == 'L') mode = MODE_BROWSE;
		else if (cmd == 'U' && textLineOffset > 0) textLineOffset--;
		else if (cmd == 'D' && textLineOffset + 1 < textTotalLines) textLineOffset++;
		else if (cmd == 'R' || cmd == 'H') { hexOffset = 0; mode = MODE_VIEW_HEX; }
	} else if (mode == MODE_VIEW_HEX) {
		if (cmd == 'L') mode = MODE_BROWSE;
		else if (cmd == 'U') {
			if (hexOffset >= HEX_BYTES_PER_ROW * HEX_VISIBLE_ROWS)
				hexOffset -= HEX_BYTES_PER_ROW * HEX_VISIBLE_ROWS;
			else hexOffset = 0;
		} else if (cmd == 'D') {
			uint32_t next = hexOffset + HEX_BYTES_PER_ROW * HEX_VISIBLE_ROWS;
			if (next < activeFileSize) hexOffset = next;
		} else if (cmd == 'R') {
			textLineOffset = 0;
			textTotalLines = countFileLines(activeFilePath);
			mode = MODE_VIEW_TEXT;
		}
	} else if (mode == MODE_FILE_INFO) {
		if (cmd == 'L') mode = MODE_BROWSE;
		else if (cmd == 'R') {
			textLineOffset = 0;
			textTotalLines = countFileLines(activeFilePath);
			mode = MODE_VIEW_TEXT;
		}
	} else if (mode == MODE_ACTIONS) {
		if (cmd == 'L' || cmd == 'M') mode = MODE_BROWSE;
		else if (cmd == 'U' && actionIdx > 0) actionIdx--;
		else if (cmd == 'D' && actionIdx < ACTION_COUNT - 1) actionIdx++;
		else if (cmd == 'R') {
			bool hasFile = sdReady && activeFilePath.length() > 0 && SD.exists(activeFilePath);
			if (actionIdx == 0 && hasFile) {
				textLineOffset = 0;
				textTotalLines = countFileLines(activeFilePath);
				mode = MODE_VIEW_TEXT;
			} else if (actionIdx == 1 && hasFile) {
				hexOffset = 0;
				mode = MODE_VIEW_HEX;
			} else if (actionIdx == 2 && hasFile) {
				mode = MODE_FILE_INFO;
			} else if (actionIdx == 3) {
				createSampleNote();
				mode = MODE_BROWSE;
			} else if (actionIdx == 4 && hasFile) {
				mode = MODE_CONFIRM_DELETE;
			} else if (actionIdx == 5) {
				mountSD();
				mode = MODE_BROWSE;
			} else {
				mode = MODE_BROWSE;
			}
		}
	} else if (mode == MODE_CONFIRM_DELETE) {
		if (cmd == 'L') mode = MODE_BROWSE;
		else if (cmd == 'R') {
			if (SD.remove(activeFilePath)) {
				Serial.println(F("[SD] File deleted."));
			} else {
				Serial.println(F("[SD] Delete failed."));
			}
			activeFilePath = "";
			scanDirectory(currentDir);
			mode = MODE_BROWSE;
		}
	}

	render();
}

void setup() {
	beginBoardSerial(115200);
	Serial.println();
	Serial.println(F("===================================="));
	Serial.println(F("  ESP32 FileExplorer " FW_VERSION));
	Serial.print(F("  Target: "));
	Serial.println(BOARD_TARGET_NAME);
	Serial.println(F("  Keys: U/D/L/R  M:Actions  N:Note"));
	Serial.println(F("===================================="));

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
		if (oledReady) {
			Serial.printf("[OLED] Ready at 0x%02X (%s)\n", addr, OLED_DRIVER_SH1106 ? "SH1106" : "SSD1306");
			oledHeader("FileExplorer " FW_VERSION);
			display.setCursor(0, 20);
			display.print("Target: ");
			display.println(BOARD_TARGET_NAME);
			display.setCursor(0, 32);
			display.println(F("Mounting SD..."));
			display.display();
		}
	} else {
		Serial.println(F("[OLED] Not detected, running in Serial mode."));
	}
#endif

	mountSD();
	delay(400);
	render();
}

void loop() {
	char cmd = readCommand();
	if (cmd) {
		handleCommand(cmd);
	}
	delay(15);
}
