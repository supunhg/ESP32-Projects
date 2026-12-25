/*
 * PocketArcade.ino - v1.0.0
 *
 * Retro 5-in-1 OLED Mini-Game Console for ESP32!
 *
 * Games included:
 *   1. SNAKE      - Classic growing snake with score & high score
 *   2. PONG       - Smart AI opponent, paddle-angle physics, first to 5
 *   3. FLAPPY FOX - Tap to flap through scrolling pipes
 *   4. BREAKOUT   - 4x8 brick breaker with spin bounce & 3 lives
 *   5. ASTRO RUN  - Dodge asteroids & fire lasers across the starfield
 *
 * Features:
 * - Persistent high scores saved to NVS flash via Preferences.h (no SD needed!)
 * - Optional passive piezo buzzer chiptune SFX (gracefully silent if unwired)
 * - Smooth hold-key polling on 2x2 Keypad, 4 Push Buttons, OR Serial WASD!
 * - Auto-detects I2C OLED (0x3C / 0x3D) and supports SSD1306 or SH1106
 * - Cross-chip compatible via esp32_board_config.h (ESP32, S2, S3, C3, C6, H2)
 */

#include "esp32_board_config.h"
#include <Preferences.h>
#include <Adafruit_GFX.h>

#ifndef INPUT_MODE_BUTTONS
	#define INPUT_MODE_BUTTONS 0
#endif

#if OLED_DRIVER_SH1106
	#include <Adafruit_SH110X.h>
	Adafruit_SH1106G display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET_PIN);
	#define COL_WHITE SH110X_WHITE
	#define COL_BLACK SH110X_BLACK
#else
	#include <Adafruit_SSD1306.h>
	Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET_PIN);
	#define COL_WHITE SSD1306_WHITE
	#define COL_BLACK SSD1306_BLACK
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

// ---------------------------------------------------------------------------
// Input state (supports simultaneous presses, holds & Serial WASD!)
// ---------------------------------------------------------------------------
struct InputState {
	bool up, down, left, right, action;
	bool upEdge, downEdge, leftEdge, rightEdge, actionEdge;
};

InputState inp = {};
InputState prevInp = {};
unsigned long serialHoldMs[5] = {0, 0, 0, 0, 0};

void pollInput() {
	prevInp = inp;
	inp.up = inp.down = inp.left = inp.right = inp.action = false;

	unsigned long now = millis();
	while (Serial.available()) {
		char c = (char)Serial.read();
		if (c == 'w' || c == 'W' || c == 'u' || c == 'U') serialHoldMs[0] = now + 180;
		else if (c == 's' || c == 'S' || c == 'd' || c == 'D') serialHoldMs[1] = now + 180;
		else if (c == 'a' || c == 'A' || c == 'l' || c == 'L') serialHoldMs[2] = now + 180;
		else if (c == 'e' || c == 'E' || c == 'r' || c == 'R') serialHoldMs[3] = now + 180;
		else if (c == ' ' || c == 'f' || c == 'F') serialHoldMs[4] = now + 180;
	}
	if (now < serialHoldMs[0]) inp.up = true;
	if (now < serialHoldMs[1]) inp.down = true;
	if (now < serialHoldMs[2]) inp.left = true;
	if (now < serialHoldMs[3]) inp.right = true;
	if (now < serialHoldMs[4]) inp.action = true;

	if (digitalRead(PIN_BTN_ACTION) == LOW) inp.action = true;

#if INPUT_MODE_BUTTONS
	if (digitalRead(PIN_BTN_UP) == LOW) inp.up = true;
	if (digitalRead(PIN_BTN_DOWN) == LOW) inp.down = true;
	if (digitalRead(PIN_BTN_LEFT) == LOW) inp.left = true;
	if (digitalRead(PIN_BTN_RIGHT) == LOW) inp.right = true;
#else
	if (keypad.getKeys()) {
		// Handled by keypad.key list below
	}
	for (int i = 0; i < LIST_MAX; i++) {
		if (keypad.key[i].kstate == PRESSED || keypad.key[i].kstate == HOLD) {
			char k = keypad.key[i].kchar;
			if (k == 'U') inp.up = true;
			else if (k == 'D') inp.down = true;
			else if (k == 'L') inp.left = true;
			else if (k == 'R') inp.right = true;
		}
	}
#endif

	inp.upEdge = inp.up && !prevInp.up;
	inp.downEdge = inp.down && !prevInp.down;
	inp.leftEdge = inp.left && !prevInp.left;
	inp.rightEdge = inp.right && !prevInp.right;
	inp.actionEdge = inp.action && !prevInp.action;
}

// ---------------------------------------------------------------------------
// App State & High Scores (Preferences / NVS)
// ---------------------------------------------------------------------------
enum AppState { ST_MENU, ST_SNAKE, ST_PONG, ST_FLAPPY, ST_BREAKOUT, ST_ASTRO, ST_GAMEOVER };

const char* GAME_NAMES[] = {"SNAKE", "PONG", "FLAPPY FOX", "BREAKOUT", "ASTRO RUN"};
const char* SCORE_KEYS[] = {"snake", "pong", "flappy", "break", "astro"};
const int GAME_COUNT = 5;

Preferences prefs;
AppState appState = ST_MENU;
AppState lastGame = ST_SNAKE;
int menuIdx = 0;
int highScores[GAME_COUNT] = {0};
int score = 0;
bool newHigh = false;
bool oledReady = false;
unsigned long lastTick = 0;

void loadScores() {
	prefs.begin("arcade", false);
	for (int i = 0; i < GAME_COUNT; i++) {
		highScores[i] = prefs.getInt(SCORE_KEYS[i], 0);
	}
}

void triggerGameOver(int gameIndex, int finalScore) {
	score = finalScore;
	newHigh = false;
	if (finalScore > highScores[gameIndex]) {
		highScores[gameIndex] = finalScore;
		prefs.putInt(SCORE_KEYS[gameIndex], finalScore);
		newHigh = true;
		buzzerPlay(PIN_BUZZER, 988, 120);
	} else {
		buzzerPlay(PIN_BUZZER, 180, 220);
	}
	appState = ST_GAMEOVER;
}

// ---------------------------------------------------------------------------
// Game 1: SNAKE
// ---------------------------------------------------------------------------
const int SN_CELL = 4;
const int SN_W = 32; // 128/4
const int SN_H = 13; // 52/4 (below 12px HUD)
const int SN_MAX = 128;
int8_t snX[SN_MAX], snY[SN_MAX];
int snLen = 4, snDx = 1, snDy = 0, fx = 12, fy = 6;

void spawnFood() {
	fx = random(1, SN_W - 1);
	fy = random(1, SN_H - 1);
}

void initSnake() {
	snLen = 4; snDx = 1; snDy = 0; score = 0;
	for (int i = 0; i < snLen; i++) { snX[i] = 10 - i; snY[i] = 6; }
	spawnFood();
	lastTick = millis();
}

void updateSnake() {
	if (inp.up && snDy == 0) { snDx = 0; snDy = -1; }
	else if (inp.down && snDy == 0) { snDx = 0; snDy = 1; }
	else if (inp.left && snDx == 0) { snDx = -1; snDy = 0; }
	else if (inp.right && snDx == 0) { snDx = 1; snDy = 0; }
	if (inp.actionEdge) { appState = ST_MENU; return; }

	unsigned long interval = max(55, 130 - score * 4);
	if (millis() - lastTick >= interval) {
		lastTick = millis();
		int nx = snX[0] + snDx;
		int ny = snY[0] + snDy;
		if (nx < 0 || nx >= SN_W || ny < 0 || ny >= SN_H) {
			triggerGameOver(0, score);
			return;
		}
		for (int i = 0; i < snLen; i++) {
			if (snX[i] == nx && snY[i] == ny) { triggerGameOver(0, score); return; }
		}
		for (int i = min(snLen, SN_MAX - 1); i > 0; i--) {
			snX[i] = snX[i - 1];
			snY[i] = snY[i - 1];
		}
		snX[0] = nx; snY[0] = ny;
		if (nx == fx && ny == fy) {
			score++;
			if (snLen < SN_MAX - 1) snLen++;
			buzzerPlay(PIN_BUZZER, 740, 45);
			spawnFood();
		}
	}

	display.clearDisplay();
	display.setTextSize(1);
	display.setTextColor(COL_WHITE);
	display.setCursor(0, 0);
	display.printf("SNAKE  S:%d  HI:%d", score, highScores[0]);
	display.drawRect(0, 11, 128, 53, COL_WHITE);
	display.fillRect(fx * SN_CELL + 1, 12 + fy * SN_CELL + 1, 2, 2, COL_WHITE);
	for (int i = 0; i < snLen; i++) {
		display.fillRect(snX[i] * SN_CELL, 12 + snY[i] * SN_CELL, SN_CELL - 1, SN_CELL - 1, COL_WHITE);
	}
	display.display();
}

// ---------------------------------------------------------------------------
// Game 2: PONG
// ---------------------------------------------------------------------------
float pgBx, pgBy, pgVx, pgVy, pgP1, pgP2;
int pgS1, pgS2;

void resetBall(int dir) {
	pgBx = 64; pgBy = 35;
	pgVx = dir * 1.9f;
	pgVy = (random(-15, 16)) * 0.08f;
}

void initPong() {
	pgP1 = 26; pgP2 = 26; pgS1 = 0; pgS2 = 0; score = 0;
	resetBall(1);
}

void updatePong() {
	if (inp.actionEdge) { appState = ST_MENU; return; }
	if (inp.up) pgP1 -= 2.2f;
	if (inp.down) pgP1 += 2.2f;
	pgP1 = constrain(pgP1, 10.0f, 48.0f);

	// Balanced AI opponent
	float target = pgBy - 8.0f;
	if (pgP2 < target - 1.5f) pgP2 += 1.45f;
	else if (pgP2 > target + 1.5f) pgP2 -= 1.45f;
	pgP2 = constrain(pgP2, 10.0f, 48.0f);

	pgBx += pgVx;
	pgBy += pgVy;
	if (pgBy <= 12 || pgBy >= 61) { pgVy = -pgVy; buzzerPlay(PIN_BUZZER, 420, 20); }

	if (pgBx <= 7 && pgBy >= pgP1 && pgBy <= pgP1 + 16 && pgVx < 0) {
		pgVx = -pgVx * 1.05f;
		pgVy = ((pgBy - (pgP1 + 8.0f)) / 8.0f) * 2.0f;
		score++;
		buzzerPlay(PIN_BUZZER, 660, 25);
	}
	if (pgBx >= 120 && pgBy >= pgP2 && pgBy <= pgP2 + 16 && pgVx > 0) {
		pgVx = -pgVx * 1.05f;
		pgVy = ((pgBy - (pgP2 + 8.0f)) / 8.0f) * 2.0f;
		buzzerPlay(PIN_BUZZER, 520, 25);
	}
	pgVx = constrain(pgVx, -4.0f, 4.0f);

	if (pgBx < 0) {
		pgS2++;
		if (pgS2 >= 5) { triggerGameOver(1, score); return; }
		resetBall(1);
	} else if (pgBx > 127) {
		pgS1++; score += 3;
		if (pgS1 >= 5) { triggerGameOver(1, score); return; }
		resetBall(-1);
	}

	display.clearDisplay();
	display.setTextSize(1);
	display.setTextColor(COL_WHITE);
	display.setCursor(38, 0);
	display.printf("%d  PONG  %d", pgS1, pgS2);
	display.drawLine(0, 10, 127, 10, COL_WHITE);
	for (int y = 12; y < 64; y += 6) display.drawLine(64, y, 64, y + 2, COL_WHITE);
	display.fillRect(4, (int)pgP1, 3, 16, COL_WHITE);
	display.fillRect(121, (int)pgP2, 3, 16, COL_WHITE);
	display.fillCircle((int)pgBx, (int)pgBy, 2, COL_WHITE);
	display.display();
}

// ---------------------------------------------------------------------------
// Game 3: FLAPPY FOX
// ---------------------------------------------------------------------------
float flY, flV;
int flPipeX[2], flGapY[2];
bool flPassed[2];

void initFlappy() {
	flY = 30.0f; flV = 0.0f; score = 0;
	flPipeX[0] = 100; flGapY[0] = random(18, 44); flPassed[0] = false;
	flPipeX[1] = 172; flGapY[1] = random(18, 44); flPassed[1] = false;
}

void updateFlappy() {
	if (inp.leftEdge) { appState = ST_MENU; return; }
	if (inp.upEdge || inp.rightEdge || inp.actionEdge) {
		flV = -2.45f;
		buzzerPlay(PIN_BUZZER, 620, 28);
	}
	flV += 0.17f;
	flY += flV;
	if (flY < 10 || flY > 61) { triggerGameOver(2, score); return; }

	int spd = 1 + (score / 10);
	for (int i = 0; i < 2; i++) {
		flPipeX[i] -= spd;
		if (flPipeX[i] < -12) {
			flPipeX[i] = 132;
			flGapY[i] = random(18, 46);
			flPassed[i] = false;
		}
		if (!flPassed[i] && flPipeX[i] + 10 < 24) {
			flPassed[i] = true;
			score++;
			buzzerPlay(PIN_BUZZER, 880, 30);
		}
		if (28 > flPipeX[i] && 20 < flPipeX[i] + 10) {
			if (flY - 3 < flGapY[i] - 11 || flY + 3 > flGapY[i] + 11) {
				triggerGameOver(2, score);
				return;
			}
		}
	}

	display.clearDisplay();
	display.setTextSize(1);
	display.setTextColor(COL_WHITE);
	display.setCursor(0, 0);
	display.printf("FLAPPY FOX  S:%d HI:%d", score, highScores[2]);
	display.drawLine(0, 9, 127, 9, COL_WHITE);
	for (int i = 0; i < 2; i++) {
		display.fillRect(flPipeX[i], 10, 10, max(0, flGapY[i] - 21), COL_WHITE);
		display.fillRect(flPipeX[i], flGapY[i] + 11, 10, 64 - (flGapY[i] + 11), COL_WHITE);
	}
	// Small fox head sprite
	int fxPx = 22, fyPx = (int)flY;
	display.fillRect(fxPx - 2, fyPx - 2, 6, 5, COL_WHITE);
	display.drawPixel(fxPx - 2, fyPx - 3, COL_WHITE); // left ear
	display.drawPixel(fxPx + 3, fyPx - 3, COL_WHITE); // right ear
	display.drawPixel(fxPx + 4, fyPx, COL_WHITE);     // snout
	display.drawPixel(fxPx + 2, fyPx - 1, COL_BLACK); // eye
	display.display();
}

// ---------------------------------------------------------------------------
// Game 4: BREAKOUT
// ---------------------------------------------------------------------------
const int BR_ROWS = 4, BR_COLS = 8;
bool bricks[BR_ROWS][BR_COLS];
float brPx, brBx, brBy, brVx, brVy;
int brLives;

void resetBricks() {
	for (int r = 0; r < BR_ROWS; r++)
		for (int c = 0; c < BR_COLS; c++)
			bricks[r][c] = true;
}

void initBreakout() {
	brPx = 52; brLives = 3; score = 0;
	brBx = 64; brBy = 46; brVx = 1.6f; brVy = -1.6f;
	resetBricks();
}

void updateBreakout() {
	if (inp.actionEdge) { appState = ST_MENU; return; }
	if (inp.left) brPx -= 3.0f;
	if (inp.right) brPx += 3.0f;
	brPx = constrain(brPx, 0.0f, 104.0f);

	brBx += brVx; brBy += brVy;
	if (brBx <= 2 || brBx >= 125) { brVx = -brVx; buzzerPlay(PIN_BUZZER, 350, 15); }
	if (brBy <= 12) { brVy = -brVy; buzzerPlay(PIN_BUZZER, 420, 15); }

	if (brBy >= 57 && brBy <= 61 && brBx >= brPx - 1 && brBx <= brPx + 25 && brVy > 0) {
		brVy = -fabsf(brVy);
		brVx = ((brBx - (brPx + 12.0f)) / 12.0f) * 2.2f;
		buzzerPlay(PIN_BUZZER, 580, 22);
	}
	if (brBy > 64) {
		brLives--;
		if (brLives <= 0) { triggerGameOver(3, score); return; }
		brBx = 64; brBy = 46; brVx = 1.5f; brVy = -1.6f;
	}

	int remaining = 0;
	for (int r = 0; r < BR_ROWS; r++) {
		for (int c = 0; c < BR_COLS; c++) {
			if (!bricks[r][c]) continue;
			remaining++;
			int x = 4 + c * 15;
			int y = 13 + r * 6;
			if (brBx >= x - 1 && brBx <= x + 14 && brBy >= y - 1 && brBy <= y + 5) {
				bricks[r][c] = false;
				brVy = -brVy;
				score += 10;
				buzzerPlay(PIN_BUZZER, 760 + r * 80, 22);
			}
		}
	}
	if (remaining == 0) {
		resetBricks();
		brVx *= 1.1f; brVy *= 1.1f;
	}

	display.clearDisplay();
	display.setTextSize(1);
	display.setTextColor(COL_WHITE);
	display.setCursor(0, 0);
	display.printf("BRK S:%d  L:%d  HI:%d", score, brLives, highScores[3]);
	for (int r = 0; r < BR_ROWS; r++) {
		for (int c = 0; c < BR_COLS; c++) {
			if (bricks[r][c]) display.fillRect(4 + c * 15, 13 + r * 6, 13, 4, COL_WHITE);
		}
	}
	display.fillRect((int)brPx, 59, 24, 3, COL_WHITE);
	display.fillCircle((int)brBx, (int)brBy, 2, COL_WHITE);
	display.display();
}

// ---------------------------------------------------------------------------
// Game 5: ASTRO RUN
// ---------------------------------------------------------------------------
struct Rock { float x, y, spd; bool active; };
struct Laser { int x, y; bool active; };
Rock rocks[8];
Laser lasers[4];
int shipX = 64;

void initAstro() {
	shipX = 64; score = 0;
	for (int i = 0; i < 8; i++) {
		rocks[i] = {(float)random(6, 122), (float)random(-60, 0), 0.9f + random(0, 10) * 0.1f, true};
	}
	for (int i = 0; i < 4; i++) lasers[i].active = false;
}

void updateAstro() {
	if (inp.downEdge && inp.action) { appState = ST_MENU; return; }
	if (inp.left) shipX -= 3;
	if (inp.right) shipX += 3;
	shipX = constrain(shipX, 5, 122);

	if (inp.upEdge || inp.actionEdge) {
		for (int i = 0; i < 4; i++) {
			if (!lasers[i].active) {
				lasers[i] = {shipX, 54, true};
				buzzerPlay(PIN_BUZZER, 980, 20);
				break;
			}
		}
	}

	for (int i = 0; i < 4; i++) {
		if (!lasers[i].active) continue;
		lasers[i].y -= 4;
		if (lasers[i].y < 10) lasers[i].active = false;
	}

	for (int i = 0; i < 8; i++) {
		rocks[i].y += rocks[i].spd + min(1.8f, score * 0.01f);
		if (rocks[i].y > 66) {
			rocks[i].x = random(6, 122);
			rocks[i].y = random(-18, -4);
			score++;
		}
		for (int j = 0; j < 4; j++) {
			if (lasers[j].active && abs(lasers[j].x - (int)rocks[i].x) < 6 && abs(lasers[j].y - (int)rocks[i].y) < 6) {
				lasers[j].active = false;
				rocks[i].y = random(-30, -8);
				rocks[i].x = random(6, 122);
				score += 5;
				buzzerPlay(PIN_BUZZER, 300, 35);
			}
		}
		if (rocks[i].y > 51 && abs((int)rocks[i].x - shipX) < 6) {
			triggerGameOver(4, score);
			return;
		}
	}

	display.clearDisplay();
	display.setTextSize(1);
	display.setTextColor(COL_WHITE);
	display.setCursor(0, 0);
	display.printf("ASTRO  S:%d  HI:%d", score, highScores[4]);
	display.drawLine(0, 9, 127, 9, COL_WHITE);
	// Player ship triangle
	display.fillTriangle(shipX, 54, shipX - 4, 62, shipX + 4, 62, COL_WHITE);
	for (int i = 0; i < 4; i++) {
		if (lasers[i].active) display.drawLine(lasers[i].x, lasers[i].y, lasers[i].x, lasers[i].y + 4, COL_WHITE);
	}
	for (int i = 0; i < 8; i++) {
		if (rocks[i].y >= 10) display.drawCircle((int)rocks[i].x, (int)rocks[i].y, 3, COL_WHITE);
	}
	display.display();
}

// ---------------------------------------------------------------------------
// Menu & Game Over
// ---------------------------------------------------------------------------
void launchGame(int idx) {
	lastGame = (AppState)(ST_SNAKE + idx);
	appState = lastGame;
	buzzerPlay(PIN_BUZZER, 660, 40);
	switch (idx) {
		case 0: initSnake(); break;
		case 1: initPong(); break;
		case 2: initFlappy(); break;
		case 3: initBreakout(); break;
		case 4: initAstro(); break;
	}
}

void updateMenu() {
	if (inp.upEdge && menuIdx > 0) { menuIdx--; buzzerPlay(PIN_BUZZER, 420, 15); }
	if (inp.downEdge && menuIdx < GAME_COUNT - 1) { menuIdx++; buzzerPlay(PIN_BUZZER, 420, 15); }
	if (inp.rightEdge || inp.actionEdge) { launchGame(menuIdx); return; }

	display.clearDisplay();
	display.setTextSize(1);
	display.setTextColor(COL_WHITE);
	display.setCursor(0, 0);
	display.print(F("POCKET ARCADE  5-in-1"));
	display.drawLine(0, 9, 127, 9, COL_WHITE);

	int start = (menuIdx >= 4) ? menuIdx - 3 : 0;
	for (int i = 0; i < 4 && start + i < GAME_COUNT; i++) {
		int idx = start + i;
		int y = 13 + i * 10;
		if (idx == menuIdx) {
			display.fillRect(0, y - 1, 128, 9, COL_WHITE);
			display.setTextColor(COL_BLACK);
		} else {
			display.setTextColor(COL_WHITE);
		}
		display.setCursor(2, y);
		display.printf("%-11s HI:%3d", GAME_NAMES[idx], highScores[idx]);
		display.setTextColor(COL_WHITE);
	}
	display.drawLine(0, 54, 127, 54, COL_WHITE);
	display.setCursor(0, 56);
	display.print(F("U/D:Pick  R/BOOT:Play"));
	display.display();
}

void updateGameOver() {
	if (inp.rightEdge || inp.actionEdge) { launchGame(menuIdx); return; }
	if (inp.leftEdge) { appState = ST_MENU; return; }

	display.clearDisplay();
	display.setTextSize(2);
	display.setTextColor(COL_WHITE);
	display.setCursor(10, 6);
	display.print(F("GAME OVER"));
	display.setTextSize(1);
	display.setCursor(24, 28);
	display.printf("Score: %d %s", score, newHigh ? "NEW!" : "");
	display.setCursor(24, 40);
	display.printf("Best : %d", highScores[menuIdx]);
	display.setCursor(4, 54);
	display.print(F("R:Retry   L:Main Menu"));
	display.display();
}

void setup() {
	beginBoardSerial(115200);
	randomSeed((uint32_t)esp_random());
	loadScores();

	pinMode(PIN_BTN_ACTION, INPUT_PULLUP);
#if INPUT_MODE_BUTTONS
	pinMode(PIN_BTN_UP, INPUT_PULLUP);
	pinMode(PIN_BTN_DOWN, INPUT_PULLUP);
	pinMode(PIN_BTN_LEFT, INPUT_PULLUP);
	pinMode(PIN_BTN_RIGHT, INPUT_PULLUP);
#endif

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
	if (!oledReady) {
		Serial.println(F("[OLED] Not detected! Connect SSD1306/SH1106 OLED."));
	} else {
		Serial.printf("[ARCADE] Ready on %s (OLED @ 0x%02X). Serial keys: WASD + Space\n", BOARD_TARGET_NAME, addr);
		buzzerPlay(PIN_BUZZER, 523, 60);
		delay(70);
		buzzerPlay(PIN_BUZZER, 659, 60);
		delay(70);
		buzzerPlay(PIN_BUZZER, 784, 90);
	}
}

void loop() {
	if (!oledReady) { delay(500); return; }
	pollInput();
	switch (appState) {
		case ST_MENU:     updateMenu(); break;
		case ST_SNAKE:    updateSnake(); break;
		case ST_PONG:     updatePong(); break;
		case ST_FLAPPY:   updateFlappy(); break;
		case ST_BREAKOUT: updateBreakout(); break;
		case ST_ASTRO:    updateAstro(); break;
		case ST_GAMEOVER: updateGameOver(); break;
	}
	delay(22);
}
