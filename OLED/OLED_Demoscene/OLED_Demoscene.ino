/*
 * OLED_Demoscene.ino - v1.0.0
 *
 * C++ OLED graphics and math visualizer for ESP32 (SSD1306 / SH1106)
 *
 * 5 Real-Time Visual Modes (cycle with BOOT button or Serial 'n'):
 *   1. 4D Tesseract (inside-out rotating hypercube)
 *   2. 3D Morphing Octahedron + Cube
 *   3. Hyperspace Warp Starfield
 *   4. Trigonometric Plasma Interference
 *   5. Boids Flocking Simulation
 *
 * Features:
 * - Multi-chip compatible via esp32_board_config.h (ESP32, S2, S3, C3, C6, H2)
 * - Auto-detects I2C OLED address (0x3C / 0x3D) and supports SSD1306 or SH1106
 * - Real EMA-smoothed FPS counter
 * - Hold BOOT >1s (or send 'a' in Serial) to toggle Auto-Demo Reel
 */

#include "esp32_board_config.h"
#include <Adafruit_GFX.h>
#include <math.h>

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

// ---------------------------------------------------------------------------
// 4D Tesseract geometry (16 vertices, 32 edges)
// ---------------------------------------------------------------------------
static const int8_t TESS_V[16][4] = {
	{-1,-1,-1,-1}, {-1,-1,-1, 1}, {-1,-1, 1,-1}, {-1,-1, 1, 1},
	{-1, 1,-1,-1}, {-1, 1,-1, 1}, {-1, 1, 1,-1}, {-1, 1, 1, 1},
	{ 1,-1,-1,-1}, { 1,-1,-1, 1}, { 1,-1, 1,-1}, { 1,-1, 1, 1},
	{ 1, 1,-1,-1}, { 1, 1,-1, 1}, { 1, 1, 1,-1}, { 1, 1, 1, 1}
};

static const uint8_t TESS_E[32][2] = {
	{0,1},{0,2},{0,4},{0,8}, {1,3},{1,5},{1,9}, {2,3},{2,6},{2,10},
	{3,7},{3,11}, {4,5},{4,6},{4,12}, {5,7},{5,13}, {6,7},{6,14},
	{7,15}, {8,9},{8,10},{8,12}, {9,11},{9,13}, {10,11},{10,14},
	{11,15}, {12,13},{12,14}, {13,15}, {14,15}
};

// Octahedron (6 vertices, 12 edges)
static const float OCT_V[6][3] = {
	{ 1.3f, 0, 0}, {-1.3f, 0, 0},
	{0,  1.3f, 0}, {0, -1.3f, 0},
	{0, 0,  1.3f}, {0, 0, -1.3f}
};
static const uint8_t OCT_E[12][2] = {
	{0,2},{0,3},{0,4},{0,5},
	{1,2},{1,3},{1,4},{1,5},
	{2,4},{4,3},{3,5},{5,2}
};

// Starfield
struct Star { float x, y, z; };
static const int STAR_COUNT = 56;
Star stars[STAR_COUNT];

// Boids swarm
struct Boid { float x, y, vx, vy; };
static const int BOID_COUNT = 18;
Boid boids[BOID_COUNT];

const char* SCENE_NAMES[] = {"TESSERACT", "OCTA+CUBE", "STARFIELD", "PLASMA", "BOIDS"};
const int SCENE_COUNT = 5;
int currentScene = 0;
bool autoCycle = true;
bool oledReady = false;

float t = 0.0f;
float fpsEma = 0.0f;
unsigned long lastFrameMs = 0;
unsigned long sceneStartMs = 0;
unsigned long lastBtnMs = 0;

void initStars() {
	for (int i = 0; i < STAR_COUNT; i++) {
		stars[i].x = random(-64, 65);
		stars[i].y = random(-32, 33);
		stars[i].z = random(8, 65);
	}
}

void initBoids() {
	for (int i = 0; i < BOID_COUNT; i++) {
		boids[i].x = random(10, OLED_WIDTH - 10);
		boids[i].y = random(14, OLED_HEIGHT - 6);
		boids[i].vx = (random(-20, 21)) * 0.08f;
		boids[i].vy = (random(-20, 21)) * 0.08f;
	}
}

void drawTesseract(float ang) {
	float s1 = sinf(ang), c1 = cosf(ang);
	float s2 = sinf(ang * 0.7f), c2 = cosf(ang * 0.7f);
	float s3 = sinf(ang * 0.5f), c3 = cosf(ang * 0.5f);

	int px[16], py[16];
	for (int i = 0; i < 16; i++) {
		float x = TESS_V[i][0], y = TESS_V[i][1];
		float z = TESS_V[i][2], w = TESS_V[i][3];

		float nx = x * c1 - y * s1;
		float ny = x * s1 + y * c1;
		x = nx; y = ny;

		nx = x * c2 - w * s2;
		float nw = x * s2 + w * c2;
		x = nx; w = nw;

		float nz = z * c3 - w * s3;
		nw = z * s3 + w * c3;
		z = nz; w = nw;

		float d4 = 2.8f / (2.8f - w);
		float x3 = x * d4, y3 = y * d4, z3 = z * d4;
		float d3 = 3.5f / (3.5f - z3);
		px[i] = 64 + (int)(x3 * d3 * 22.0f);
		py[i] = 35 + (int)(y3 * d3 * 22.0f);
	}
	for (int i = 0; i < 32; i++) {
		display.drawLine(px[TESS_E[i][0]], py[TESS_E[i][0]], px[TESS_E[i][1]], py[TESS_E[i][1]], COL_WHITE);
	}
}

void drawOctaCube(float ang) {
	float sY = sinf(ang), cY = cosf(ang);
	float sX = sinf(ang * 0.65f), cX = cosf(ang * 0.65f);
	float s = 18.0f + 5.0f * sinf(ang * 1.4f);

	// Outer octahedron
	int ox[6], oy[6];
	for (int i = 0; i < 6; i++) {
		float x = OCT_V[i][0], y = OCT_V[i][1], z = OCT_V[i][2];
		float rx = x * cY - z * sY;
		float rz = x * sY + z * cY;
		float ry = y * cX - rz * sX;
		rz = y * sX + rz * cX;
		float d = 3.8f / (3.8f - rz);
		ox[i] = 64 + (int)(rx * d * s);
		oy[i] = 35 + (int)(ry * d * s);
	}
	for (int i = 0; i < 12; i++) {
		display.drawLine(ox[OCT_E[i][0]], oy[OCT_E[i][0]], ox[OCT_E[i][1]], oy[OCT_E[i][1]], COL_WHITE);
	}

	// Inner counter-rotating cube
	float sC = sinf(-ang * 1.3f), cC = cosf(-ang * 1.3f);
	int cx[8], cy[8];
	for (int i = 0; i < 8; i++) {
		float x = (i & 1) ? 0.55f : -0.55f;
		float y = (i & 2) ? 0.55f : -0.55f;
		float z = (i & 4) ? 0.55f : -0.55f;
		float rx = x * cC - z * sC;
		float rz = x * sC + z * cC;
		float ry = y * cX - rz * sX;
		rz = y * sX + rz * cX;
		float d = 3.2f / (3.2f - rz);
		cx[i] = 64 + (int)(rx * d * 22.0f);
		cy[i] = 35 + (int)(ry * d * 22.0f);
	}
	const uint8_t ce[12][2] = {{0,1},{0,2},{0,4},{1,3},{1,5},{2,3},{2,6},{3,7},{4,5},{4,6},{5,7},{6,7}};
	for (int i = 0; i < 12; i++) {
		display.drawLine(cx[ce[i][0]], cy[ce[i][0]], cx[ce[i][1]], cy[ce[i][1]], COL_WHITE);
	}
}

void drawStarfield() {
	for (int i = 0; i < STAR_COUNT; i++) {
		int ox = 64 + (int)((stars[i].x / stars[i].z) * 48.0f);
		int oy = 35 + (int)((stars[i].y / stars[i].z) * 48.0f);
		stars[i].z -= 1.4f;
		if (stars[i].z < 2.0f) {
			stars[i].x = random(-64, 65);
			stars[i].y = random(-32, 33);
			stars[i].z = 64.0f;
			continue;
		}
		int nx = 64 + (int)((stars[i].x / stars[i].z) * 48.0f);
		int ny = 35 + (int)((stars[i].y / stars[i].z) * 48.0f);
		display.drawLine(ox, oy, nx, ny, COL_WHITE);
	}
}

void drawPlasma(float tt) {
	for (int y = 10; y < OLED_HEIGHT; y += 2) {
		float sy = sinf(y * 0.14f + tt * 1.6f);
		for (int x = 0; x < OLED_WIDTH; x += 2) {
			float v = sy + sinf(x * 0.10f - tt * 1.3f) + sinf((x + y) * 0.08f + tt);
			if (v > 0.75f) {
				display.fillRect(x, y, 2, 2, COL_WHITE);
			} else if (v > 0.0f && ((x + y) & 2) == 0) {
				display.drawPixel(x, y, COL_WHITE);
			}
		}
	}
}

void drawBoids() {
	for (int i = 0; i < BOID_COUNT; i++) {
		float cx = 0, cy = 0, avx = 0, avy = 0, sx = 0, sy = 0;
		int neighbors = 0;
		for (int j = 0; j < BOID_COUNT; j++) {
			if (i == j) continue;
			float dx = boids[j].x - boids[i].x;
			float dy = boids[j].y - boids[i].y;
			float d2 = dx * dx + dy * dy;
			if (d2 < 484.0f && d2 > 0.1f) {
				cx += boids[j].x;
				cy += boids[j].y;
				avx += boids[j].vx;
				avy += boids[j].vy;
				neighbors++;
				if (d2 < 64.0f) {
					sx -= dx * 0.04f;
					sy -= dy * 0.04f;
				}
			}
		}
		if (neighbors > 0) {
			cx /= neighbors; cy /= neighbors;
			avx /= neighbors; avy /= neighbors;
			boids[i].vx += (cx - boids[i].x) * 0.008f + (avx - boids[i].vx) * 0.06f + sx;
			boids[i].vy += (cy - boids[i].y) * 0.008f + (avy - boids[i].vy) * 0.06f + sy;
		}
		float spd = sqrtf(boids[i].vx * boids[i].vx + boids[i].vy * boids[i].vy);
		if (spd > 2.2f) {
			boids[i].vx = (boids[i].vx / spd) * 2.2f;
			boids[i].vy = (boids[i].vy / spd) * 2.2f;
		} else if (spd < 0.7f) {
			boids[i].vx *= 1.1f;
			boids[i].vy *= 1.1f;
		}

		boids[i].x += boids[i].vx;
		boids[i].y += boids[i].vy;
		if (boids[i].x < 0) boids[i].x = OLED_WIDTH - 1;
		if (boids[i].x >= OLED_WIDTH) boids[i].x = 0;
		if (boids[i].y < 10) boids[i].y = OLED_HEIGHT - 1;
		if (boids[i].y >= OLED_HEIGHT) boids[i].y = 10;

		int bx = (int)boids[i].x;
		int by = (int)boids[i].y;
		int tx = bx - (int)(boids[i].vx * 2.6f);
		int ty = by - (int)(boids[i].vy * 2.6f);
		display.drawLine(tx, ty, bx, by, COL_WHITE);
		display.fillCircle(bx, by, 1, COL_WHITE);
	}
}

void setup() {
	beginBoardSerial(115200);
	pinMode(PIN_BTN_ACTION, INPUT_PULLUP);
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
		Serial.println(F("[OLED] No display found at 0x3C/0x3D. Check wiring!"));
	} else {
		Serial.printf("[OLED] Demoscene ready on %s @ 0x%02X\n", BOARD_TARGET_NAME, addr);
	}

	initStars();
	initBoids();
	lastFrameMs = millis();
	sceneStartMs = lastFrameMs;
}

void loop() {
	if (!oledReady) {
		delay(500);
		return;
	}

	unsigned long now = millis();
	unsigned long dt = now - lastFrameMs;
	lastFrameMs = now;
	if (dt > 0) {
		float inst = 1000.0f / (float)dt;
		fpsEma = (fpsEma <= 0.1f) ? inst : (fpsEma * 0.88f + inst * 0.12f);
	}

	// Serial controls
	if (Serial.available()) {
		char c = (char)Serial.read();
		if (c == 'n' || c == 'N') {
			currentScene = (currentScene + 1) % SCENE_COUNT;
			sceneStartMs = now;
		} else if (c == 'a' || c == 'A') {
			autoCycle = !autoCycle;
		}
	}

	// BOOT button: short press = next scene, long press = toggle auto-cycle
	if (digitalRead(PIN_BTN_ACTION) == LOW && (now - lastBtnMs > 260)) {
		unsigned long pressStart = now;
		while (digitalRead(PIN_BTN_ACTION) == LOW && (millis() - pressStart < 1200)) {
			delay(10);
		}
		lastBtnMs = millis();
		if (millis() - pressStart >= 900) {
			autoCycle = !autoCycle;
		} else {
			currentScene = (currentScene + 1) % SCENE_COUNT;
		}
		sceneStartMs = lastBtnMs;
	}

	if (autoCycle && (now - sceneStartMs > 8000)) {
		currentScene = (currentScene + 1) % SCENE_COUNT;
		sceneStartMs = now;
	}

	display.clearDisplay();
	t += 0.045f;

	switch (currentScene) {
		case 0: drawTesseract(t); break;
		case 1: drawOctaCube(t); break;
		case 2: drawStarfield(); break;
		case 3: drawPlasma(t); break;
		case 4: drawBoids(); break;
	}

	// HUD bar
	display.fillRect(0, 0, OLED_WIDTH, 9, COL_BLACK);
	display.setTextSize(1);
	display.setTextColor(COL_WHITE);
	display.setCursor(0, 0);
	if (autoCycle) display.print('*');
	display.print(SCENE_NAMES[currentScene]);
	display.setCursor(92, 0);
	display.printf("%2dFPS", (int)fpsEma);
	display.drawLine(0, 9, OLED_WIDTH - 1, 9, COL_WHITE);
	display.display();
}
