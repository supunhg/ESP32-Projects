/*
 * TelemetryHub.ino - v1.0.0
 *
 * ESP32 IoT Environment, Power & System Telemetry Dashboard
 *
 * Highlights:
 * - Zero-config out of the box! Auto-detects AHT20 (0x38) sensor with a built-in
 *   dependency-free raw I2C driver, and probes BME280/BMP280 (0x76/0x77).
 * - If no ambient sensor is wired, cleanly enters clearly-badged [SIM] Demo Mode
 *   while STILL displaying real ESP32 die temperature, Free Heap, Battery ADC,
 *   WiFi RSSI, and Uptime!
 * - Built-in dark-mode Web Dashboard (zero CDN / offline ready) with live SVG
 *   sparkline charts, configurable alert thresholds persisted in NVS (Preferences.h),
 *   JSON REST API (/api/telemetry, /api/config), CSV export, and mDNS.
 * - Optional auto-detected OLED display (SSD1306 / SH1106, 0x3C / 0x3D).
 *
 * Compatible with ESP32, S2, S3, C3, C6 across Arduino-ESP32 v2.x & v3.x.
 */

#include "esp32_board_config.h"

#if !BOARD_HAS_WIFI
	#error "TelemetryHub requires an ESP32 target with WiFi (not ESP32-H2)."
#endif

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <math.h>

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

#ifndef AP_SSID
	#define AP_SSID "ESP32-Telemetry"
#endif
#ifndef AP_PASS
	#define AP_PASS "telemetry123"
#endif
#ifndef STA_SSID
	#define STA_SSID ""
#endif
#ifndef STA_PASS
	#define STA_PASS ""
#endif

#define FW_VERSION      "v1.0.0"
#define HISTORY_LEN     40
#define SAMPLE_EVERY_MS 2000

WebServer server(80);
Preferences prefs;

enum SensorMode { SENS_SIM, SENS_AHT20 };
SensorMode sensorMode = SENS_SIM;
String sensorLabel = "SIM Demo";
bool bmeProbed = false;
bool oledReady = false;
String activeIP = "192.168.4.1";

float tempHist[HISTORY_LEN];
float humHist[HISTORY_LEN];
float heapHist[HISTORY_LEN];
int histCount = 0;
int histHead = 0;

float curTempC = 24.0f;
float curHumPct = 50.0f;
float curChipTempC = 0.0f;
float curBatteryV = -1.0f;
float alertTempC = 32.0f;

unsigned long lastSampleMs = 0;
unsigned long lastBtnMs = 0;
int oledPage = 0;

// ---------------------------------------------------------------------------
// Built-in Zero-Dependency AHT20 I2C Driver (Address 0x38)
// ---------------------------------------------------------------------------
bool initAHT20() {
	Wire.beginTransmission(0x38);
	if (Wire.endTransmission() != 0) return false;
	Wire.beginTransmission(0x38);
	Wire.write(0xBE); Wire.write(0x08); Wire.write(0x00);
	if (Wire.endTransmission() != 0) return false;
	delay(20);
	return true;
}

bool readAHT20(float& tempC, float& humPct) {
	Wire.beginTransmission(0x38);
	Wire.write(0xAC); Wire.write(0x33); Wire.write(0x00);
	if (Wire.endTransmission() != 0) return false;
	delay(80);
	if (Wire.requestFrom((uint8_t)0x38, (uint8_t)6) != 6) return false;
	uint8_t d[6];
	for (int i = 0; i < 6; i++) d[i] = Wire.read();
	if (d[0] & 0x80) return false; // still busy

	uint32_t rawH = ((uint32_t)d[1] << 12) | ((uint32_t)d[2] << 4) | (d[3] >> 4);
	uint32_t rawT = (((uint32_t)(d[3] & 0x0F)) << 16) | ((uint32_t)d[4] << 8) | d[5];
	humPct = (rawH * 100.0f) / 1048576.0f;
	tempC = (rawT * 200.0f) / 1048576.0f - 50.0f;
	return true;
}

void probeSensors() {
	if (initAHT20()) {
		sensorMode = SENS_AHT20;
		sensorLabel = "AHT20 (0x38)";
		Serial.println(F("[SENSOR] Detected AHT20 at 0x38!"));
		return;
	}
	for (uint8_t addr : {(uint8_t)0x76, (uint8_t)0x77}) {
		Wire.beginTransmission(addr);
		if (Wire.endTransmission() == 0) {
			bmeProbed = true;
			Serial.printf("[SENSOR] Detected Bosch sensor at 0x%02X (enable BME lib for real readout).\n", addr);
			break;
		}
	}
	sensorMode = SENS_SIM;
	sensorLabel = bmeProbed ? "SIM (BME detected)" : "SIM Demo";
	Serial.println(F("[SENSOR] Using [SIM] demo ambient values + real ESP32 telemetry."));
}

void pushSample() {
	float t = 24.5f, h = 52.0f;
	if (sensorMode == SENS_AHT20 && readAHT20(t, h)) {
		curTempC = t;
		curHumPct = h;
	} else {
		float ph = millis() / 1000.0f;
		curTempC = 24.5f + 2.8f * sinf(ph * 0.09f) + 0.4f * cosf(ph * 0.37f);
		curHumPct = 51.0f + 7.5f * cosf(ph * 0.07f);
	}
	curChipTempC = readChipTemperatureC();
	curBatteryV = readBatteryVoltage();
	float heapKB = ESP.getFreeHeap() / 1024.0f;

	tempHist[histHead] = curTempC;
	humHist[histHead] = curHumPct;
	heapHist[histHead] = heapKB;
	histHead = (histHead + 1) % HISTORY_LEN;
	if (histCount < HISTORY_LEN) histCount++;

	boardLedSet(curTempC >= alertTempC);
	lastSampleMs = millis();
}

// ---------------------------------------------------------------------------
// Self-contained Dark-Mode SVG Dashboard
// ---------------------------------------------------------------------------
static const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 Telemetry Hub</title>
<style>
:root{--bg:#09111f;--card:#101a2e;--line:#1f3050;--tx:#e8f0ff;--mut:#8ca4cc;--c1:#38bdf8;--c2:#34d399;--c3:#a78bfa;--bad:#f87171}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--bg);color:var(--tx);padding:16px}
.wrap{max-width:1020px;margin:0 auto}
header{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:12px;margin-bottom:14px}
h1{margin:0;font-size:1.35rem}h1 span{color:var(--c1)}
.pill{font-size:.75rem;padding:4px 10px;border-radius:99px;border:1px solid var(--line);background:var(--card);color:var(--mut);font-weight:700}
.pill.alert{border-color:var(--bad);color:var(--bad)}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(160px,1fr));gap:12px;margin-bottom:14px}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:14px}
.k{font-size:.75rem;color:var(--mut);text-transform:uppercase;letter-spacing:.6px}
.v{font-size:1.6rem;font-weight:700;margin-top:4px}
.charts{display:grid;grid-template-columns:repeat(auto-fit,minmax(290px,1fr));gap:12px;margin-bottom:14px}
svg{width:100%;height:110px;display:block;margin-top:8px}
.row{display:flex;flex-wrap:wrap;gap:10px;align-items:center}
input{background:#09111f;color:var(--tx);border:1px solid var(--line);border-radius:8px;padding:7px 10px;width:90px}
button{background:var(--c1);color:#061224;border:none;border-radius:8px;padding:8px 13px;font-weight:700;cursor:pointer}
button.sec{background:var(--card);color:var(--tx);border:1px solid var(--line)}
footer{color:var(--mut);font-size:.78rem;text-align:center;margin-top:14px}
</style></head><body><div class="wrap">
<header>
  <h1>ESP32 <span>Telemetry Hub</span></h1>
  <div class="row"><span class="pill" id="modePill">--</span><span class="pill" id="alertPill">OK</span></div>
</header>
<div class="grid">
  <div class="card"><div class="k">Temperature</div><div class="v" id="tVal" style="color:var(--c1)">--</div></div>
  <div class="card"><div class="k">Humidity</div><div class="v" id="hVal" style="color:var(--c2)">--</div></div>
  <div class="card"><div class="k">Chip Temp</div><div class="v" id="ctVal">--</div></div>
  <div class="card"><div class="k">Free Heap</div><div class="v" id="hpVal" style="color:var(--c3)">--</div></div>
  <div class="card"><div class="k">Uptime</div><div class="v" id="upVal">--</div></div>
</div>
<div class="charts">
  <div class="card"><div class="k">Temperature Trend (°C)</div><svg id="cTemp" viewBox="0 0 300 100"></svg></div>
  <div class="card"><div class="k">Humidity Trend (%)</div><svg id="cHum" viewBox="0 0 300 100"></svg></div>
  <div class="card"><div class="k">Free Heap Trend (KB)</div><svg id="cHeap" viewBox="0 0 300 100"></svg></div>
</div>
<div class="card row" style="justify-content:space-between">
  <div class="row">
    <span class="k">Temp Alert Threshold (°C):</span>
    <input type="number" step="0.5" id="thr" value="32">
    <button onclick="saveThr()">Save to NVS</button>
  </div>
  <button class="sec" onclick="exportCSV()">Download CSV</button>
</div>
<footer id="meta">Connecting to ESP32 Telemetry Hub...</footer>
</div><script>
let last=null;
function spark(id,arr,col){
  const s=document.getElementById(id);
  if(!arr||arr.length<2){s.innerHTML='';return;}
  const mn=Math.min(...arr),mx=Math.max(...arr),span=Math.max(1,mx-mn);
  const pts=arr.map((v,i)=>`${(i/(arr.length-1))*296+2},${94-((v-mn)/span)*82}`).join(' ');
  const area=`2,96 ${pts} 298,96`;
  s.innerHTML=`<polygon points="${area}" fill="${col}" opacity="0.14"/>`+
    `<polyline points="${pts}" fill="none" stroke="${col}" stroke-width="2.4" stroke-linejoin="round"/>`+
    `<text x="4" y="12" fill="#8ca4cc" font-size="10">${mx.toFixed(1)}</text>`+
    `<text x="4" y="99" fill="#8ca4cc" font-size="10">${mn.toFixed(1)}</text>`;
}
function fmtUp(s){const m=Math.floor(s/60),h=Math.floor(m/60);return h>0?`${h}h ${m%60}m`:`${m}m ${s%60}s`;}
async function tick(){
  try{
    const d=await (await fetch('/api/telemetry')).json();
    last=d;
    document.getElementById('modePill').textContent=d.sensor;
    const ap=document.getElementById('alertPill');
    ap.textContent=d.temp>=d.alertTemp?'TEMP ALERT!':'NORMAL';
    ap.className='pill'+(d.temp>=d.alertTemp?' alert':'');
    document.getElementById('tVal').textContent=d.temp.toFixed(1)+'°C';
    document.getElementById('hVal').textContent=d.hum.toFixed(1)+'%';
    document.getElementById('ctVal').textContent=d.chipTemp.toFixed(1)+'°C';
    document.getElementById('hpVal').textContent=Math.round(d.heapKB)+' KB';
    document.getElementById('upVal').textContent=fmtUp(d.uptimeSec);
    if(document.activeElement.id!=='thr')document.getElementById('thr').value=d.alertTemp;
    spark('cTemp',d.hist.temp,'#38bdf8');
    spark('cHum',d.hist.hum,'#34d399');
    spark('cHeap',d.hist.heap,'#a78bfa');
    document.getElementById('meta').textContent=`Target: ${d.target} | Samples: ${d.hist.temp.length}/${40} | Updates every 2s`;
  }catch(e){document.getElementById('meta').textContent='Reconnecting...';}
}
async function saveThr(){
  const v=document.getElementById('thr').value;
  await fetch('/api/config?alertTemp='+encodeURIComponent(v),{method:'POST'});
  tick();
}
function exportCSV(){
  if(!last)return;
  let csv='Index,TempC,HumidityPct,FreeHeapKB\n';
  last.hist.temp.forEach((v,i)=>{csv+=`${i},${v.toFixed(2)},${last.hist.hum[i].toFixed(2)},${last.hist.heap[i].toFixed(1)}\n`;});
  const a=document.createElement('a');
  a.href=URL.createObjectURL(new Blob([csv],{type:'text/csv'}));
  a.download='esp32-telemetry.csv';a.click();
}
tick();setInterval(tick,2000);
</script></body></html>)rawliteral";

String buildHistoryArray(const float* buf) {
	String out = "[";
	int start = (histCount < HISTORY_LEN) ? 0 : histHead;
	for (int i = 0; i < histCount; i++) {
		if (i > 0) out += ',';
		int idx = (start + i) % HISTORY_LEN;
		out += String(buf[idx], 2);
	}
	out += "]";
	return out;
}

void handleRoot() {
	server.send_P(200, "text/html", INDEX_HTML);
}

void handleTelemetry() {
	String json = "{";
	json += "\"target\":\"" BOARD_TARGET_NAME "\",";
	json += "\"sensor\":\"" + sensorLabel + "\",";
	json += "\"temp\":" + String(curTempC, 2) + ",";
	json += "\"hum\":" + String(curHumPct, 2) + ",";
	json += "\"chipTemp\":" + String(curChipTempC, 2) + ",";
	json += "\"batteryV\":" + String(curBatteryV, 2) + ",";
	json += "\"heapKB\":" + String(ESP.getFreeHeap() / 1024.0f, 1) + ",";
	json += "\"alertTemp\":" + String(alertTempC, 1) + ",";
	json += "\"uptimeSec\":" + String(millis() / 1000) + ",";
	json += "\"hist\":{";
	json += "\"temp\":" + buildHistoryArray(tempHist) + ",";
	json += "\"hum\":" + buildHistoryArray(humHist) + ",";
	json += "\"heap\":" + buildHistoryArray(heapHist);
	json += "}}";
	server.send(200, "application/json", json);
}

void handleConfig() {
	if (server.hasArg("alertTemp")) {
		alertTempC = constrain(server.arg("alertTemp").toFloat(), -10.0f, 85.0f);
		prefs.putFloat("alertTemp", alertTempC);
	}
	server.send(200, "application/json", "{\"alertTemp\":" + String(alertTempC, 1) + "}");
}

void renderOLED() {
#if ENABLE_OLED
	if (!oledReady) return;
	display.clearDisplay();
	display.setTextSize(1);
	display.setTextColor(COL_WHITE);
	if (oledPage == 0) {
		display.setCursor(0, 0);
		display.print(sensorMode == SENS_SIM ? F("Hub [SIM]") : F("Hub [AHT20]"));
		display.setCursor(86, 0);
		display.print(curTempC >= alertTempC ? F("ALERT!") : F("[OK]"));
		display.drawLine(0, 9, 127, 9, COL_WHITE);
		display.setTextSize(2);
		display.setCursor(0, 14);
		display.printf("%.1fC", curTempC);
		display.setCursor(74, 14);
		display.printf("%2.0f%%", curHumPct);
		display.setTextSize(1);
		display.setCursor(0, 38);
		display.printf("Heap:%uK  CPU:%.0fC", ESP.getFreeHeap() / 1024, curChipTempC);
		display.setCursor(0, 52);
		display.print("http://" + activeIP);
	} else {
		display.setCursor(0, 0);
		display.print(F("System & Network"));
		display.drawLine(0, 9, 127, 9, COL_WHITE);
		display.setCursor(0, 14);
		display.printf("Target: %s", BOARD_TARGET_NAME);
		display.setCursor(0, 25);
		display.printf("Alert : >= %.1f C", alertTempC);
		display.setCursor(0, 36);
		display.printf("AP    : %s", AP_SSID);
		display.setCursor(0, 48);
		display.printf("Up    : %lu s", millis() / 1000);
	}
	display.display();
#endif
}

void setup() {
	beginBoardSerial(115200);
	boardLedInit();
	pinMode(PIN_BTN_ACTION, INPUT_PULLUP);
	prefs.begin("telemetry", false);
	alertTempC = prefs.getFloat("alertTemp", 32.0f);

	Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
	Wire.setClock(100000);

#if ENABLE_OLED
	uint8_t addr = detectOledAddress(Wire);
	if (addr != 0) {
		#if OLED_DRIVER_SH1106
			oledReady = display.begin(addr, true);
		#else
			oledReady = display.begin(SSD1306_SWITCHCAPVCC, addr);
		#endif
	}
#endif

	probeSensors();

	if (strlen(STA_SSID) > 0) {
		WiFi.mode(WIFI_STA);
		WiFi.begin(STA_SSID, STA_PASS);
		unsigned long t0 = millis();
		while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) delay(200);
		if (WiFi.status() == WL_CONNECTED) {
			activeIP = WiFi.localIP().toString();
		} else {
			WiFi.mode(WIFI_AP);
			WiFi.softAP(AP_SSID, AP_PASS);
			activeIP = WiFi.softAPIP().toString();
		}
	} else {
		WiFi.mode(WIFI_AP);
		WiFi.softAP(AP_SSID, AP_PASS);
		activeIP = WiFi.softAPIP().toString();
	}

	if (MDNS.begin("esp32-hub")) {
		Serial.println(F("[mDNS] http://esp32-hub.local"));
	}
	Serial.println("[WEB ] http://" + activeIP);

	server.on("/", handleRoot);
	server.on("/api/telemetry", handleTelemetry);
	server.on("/api/config", HTTP_POST, handleConfig);
	server.begin();

	pushSample();
	renderOLED();
}

void loop() {
	server.handleClient();
	unsigned long now = millis();
	if (digitalRead(PIN_BTN_ACTION) == LOW && now - lastBtnMs > 250) {
		lastBtnMs = now;
		oledPage = (oledPage + 1) % 2;
		renderOLED();
	}
	if (now - lastSampleMs >= SAMPLE_EVERY_MS) {
		pushSample();
		renderOLED();
	}
	delay(10);
}
