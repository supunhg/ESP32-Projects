/*
 * WiFiSpectrumAnalyzer.ino - v1.0.0
 *
 * Defensive 2.4 GHz WiFi Channel Congestion Radar, Security Auditor & Web UI
 *
 * Highlights:
 * - Zero external hardware required! Hosts a live offline dark-mode Web Dashboard
 *   on http://192.168.4.1 (self-contained HTML/Canvas served from flash).
 * - Optional OLED auto-detect (SSD1306 / SH1106, 0x3C / 0x3D) with 3 live screens:
 *     0: Channel Congestion Bar Chart (Ch 1-13) + Best Channel hint
 *     1: Strongest Networks list (SSID, RSSI, Ch)
 *     2: Security Posture Score + AP IP address
 * - Computes recommended least-congested channel among non-overlapping 1, 6, 11
 * - Security audit scores Open / WEP / WPA / WPA2 / WPA3 posture
 * - JSON API (/api/scan, /api/system) & CSV export button built into the dashboard
 * - Passive AP discovery only (WiFi.scanNetworks).
 *
 * Compatible with ESP32, S2, S3, C3, C6 across Arduino-ESP32 v2.x & v3.x.
 */

#include "esp32_board_config.h"

#if !BOARD_HAS_WIFI
	#error "WiFiSpectrumAnalyzer requires an ESP32 target with WiFi (not ESP32-H2)."
#endif

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>

#ifndef ENABLE_OLED
	#define ENABLE_OLED 1
#endif

#if ENABLE_OLED
	#include <Adafruit_GFX.h>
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
#endif

// Access Point defaults (no router needed!). Set STA_SSID to join home WiFi instead.
#ifndef AP_SSID
	#define AP_SSID "ESP32-Spectrum"
#endif
#ifndef AP_PASS
	#define AP_PASS "spectrum123"
#endif
#ifndef STA_SSID
	#define STA_SSID ""
#endif
#ifndef STA_PASS
	#define STA_PASS ""
#endif

#define FW_VERSION   "v1.0.0"
#define MAX_APS      36
#define SCAN_EVERY_MS 6000

struct ApInfo {
	String ssid;
	String bssid;
	int rssi;
	int channel;
	int authCode;
	bool hidden;
};

WebServer server(80);
ApInfo aps[MAX_APS];
int apCount = 0;
float chScore[15]; // 1..14 congestion energy
int bestChannel = 1;
int securityScore = 100;
int countOpen = 0, countWeak = 0, countModern = 0, countHidden = 0;

bool oledReady = false;
int oledPage = 0;
unsigned long lastScanMs = 0;
unsigned long lastBtnMs = 0;
unsigned long lastScanDurMs = 0;
String activeIP = "192.168.4.1";

const char* authName(int code) {
	switch (code) {
		case WIFI_AUTH_OPEN:            return "OPEN";
		case WIFI_AUTH_WEP:             return "WEP";
		case WIFI_AUTH_WPA_PSK:         return "WPA";
		case WIFI_AUTH_WPA2_PSK:        return "WPA2";
		case WIFI_AUTH_WPA_WPA2_PSK:    return "WPA/WPA2";
#ifdef WIFI_AUTH_WPA2_ENTERPRISE
		case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-ENT";
#endif
#ifdef WIFI_AUTH_WPA3_PSK
		case WIFI_AUTH_WPA3_PSK:        return "WPA3";
#endif
#ifdef WIFI_AUTH_WPA2_WPA3_PSK
		case WIFI_AUTH_WPA2_WPA3_PSK:   return "WPA2/WPA3";
#endif
		default:                        return "OTHER";
	}
}

int authStrength(int code) {
	if (code == WIFI_AUTH_OPEN) return 0;
	if (code == WIFI_AUTH_WEP) return 1;
	if (code == WIFI_AUTH_WPA_PSK) return 2;
#ifdef WIFI_AUTH_WPA3_PSK
	if (code == WIFI_AUTH_WPA3_PSK) return 4;
#endif
#ifdef WIFI_AUTH_WPA2_WPA3_PSK
	if (code == WIFI_AUTH_WPA2_WPA3_PSK) return 4;
#endif
	return 3; // WPA2 / Enterprise
}

String jsonEscape(const String& s) {
	String out;
	out.reserve(s.length() + 4);
	for (size_t i = 0; i < s.length(); i++) {
		char c = s[i];
		if (c == '\\') out += "\\\\";
		else if (c == '"') out += "\\\"";
		else if (c == '\n') out += "\\n";
		else if (c == '\r') out += "\\r";
		else if ((uint8_t)c >= 0x20) out += c;
	}
	return out;
}

void computeAnalytics() {
	for (int c = 0; c <= 14; c++) chScore[c] = 0.0f;
	countOpen = countWeak = countModern = countHidden = 0;

	for (int i = 0; i < apCount; i++) {
		int ch = aps[i].channel;
		if (ch >= 1 && ch <= 14) {
			// Signal power proxy in linear-ish scale (RSSI -100.. -30 -> 0..70)
			float p = (float)constrain(aps[i].rssi + 100, 1, 70);
			// Spread overlapping 20 MHz 802.11 energy across adjacent channels
			for (int d = -2; d <= 2; d++) {
				int tc = ch + d;
				if (tc >= 1 && tc <= 14) {
					float w = (d == 0) ? 1.0f : (abs(d) == 1 ? 0.65f : 0.30f);
					chScore[tc] += p * w;
				}
			}
		}

		int s = authStrength(aps[i].authCode);
		if (s == 0) countOpen++;
		else if (s <= 2) countWeak++;
		else countModern++;
		if (aps[i].hidden) countHidden++;
	}

	// Best non-overlapping channel among 1, 6, 11
	int candidates[3] = {1, 6, 11};
	bestChannel = 1;
	float minScore = chScore[1];
	for (int k = 1; k < 3; k++) {
		if (chScore[candidates[k]] < minScore) {
			minScore = chScore[candidates[k]];
			bestChannel = candidates[k];
		}
	}

	// Overall neighborhood security hygiene score (0..100)
	if (apCount == 0) {
		securityScore = 100;
	} else {
		int penalty = countOpen * 18 + countWeak * 10;
		securityScore = constrain(100 - (penalty * 100) / (apCount * 20 + 20), 0, 100);
	}
}

void runScan() {
	unsigned long t0 = millis();
	int n = WiFi.scanNetworks(false, true);
	lastScanDurMs = millis() - t0;

	if (n < 0) n = 0;
	apCount = min(n, MAX_APS);

	// Copy and sort strongest-first
	for (int i = 0; i < apCount; i++) {
		aps[i].ssid = WiFi.SSID(i);
		aps[i].hidden = (aps[i].ssid.length() == 0);
		if (aps[i].hidden) aps[i].ssid = "<Hidden Network>";
		aps[i].bssid = WiFi.BSSIDstr(i);
		aps[i].rssi = WiFi.RSSI(i);
		aps[i].channel = WiFi.channel(i);
		aps[i].authCode = (int)WiFi.encryptionType(i);
	}
	WiFi.scanDelete();

	for (int i = 0; i < apCount - 1; i++) {
		for (int j = i + 1; j < apCount; j++) {
			if (aps[j].rssi > aps[i].rssi) {
				ApInfo tmp = aps[i];
				aps[i] = aps[j];
				aps[j] = tmp;
			}
		}
	}

	computeAnalytics();
	lastScanMs = millis();
	Serial.printf("[SCAN] %d APs in %lu ms | Best Ch: %d | SecScore: %d\n",
		apCount, lastScanDurMs, bestChannel, securityScore);
}

// ---------------------------------------------------------------------------
// Self-contained Dark-Mode Web Dashboard (Zero CDN / Offline Ready)
// ---------------------------------------------------------------------------
static const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 WiFi Spectrum Analyzer</title>
<style>
:root{--bg:#0b1020;--card:#121931;--line:#22305a;--tx:#e8eefc;--mut:#8fa2cf;--acc:#38bdf8;--ok:#34d399;--warn:#fbbf24;--bad:#f87171}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--bg);color:var(--tx);padding:16px}
.wrap{max-width:1040px;margin:0 auto}
header{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:12px;margin-bottom:16px}
h1{margin:0;font-size:1.35rem;letter-spacing:.3px}h1 span{color:var(--acc)}
.btns{display:flex;gap:8px}
button{background:var(--card);color:var(--tx);border:1px solid var(--line);border-radius:8px;padding:8px 13px;cursor:pointer;font-weight:600}
button:hover{border-color:var(--acc)}button.pri{background:var(--acc);color:#061224;border-color:var(--acc)}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:12px;margin-bottom:14px}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:14px}
.k{color:var(--mut);font-size:.78rem;text-transform:uppercase;letter-spacing:.6px}
.v{font-size:1.6rem;font-weight:700;margin-top:4px}
canvas{width:100%;height:260px;display:block;border-radius:8px;background:#080d1a}
table{width:100%;border-collapse:collapse;font-size:.86rem}
th,td{padding:8px 10px;border-bottom:1px solid var(--line);text-align:left}
th{color:var(--mut);font-weight:600}
.badge{padding:2px 8px;border-radius:99px;font-size:.75rem;font-weight:700}
.b-ok{background:#064e3b;color:var(--ok)}.b-warn{background:#78350f;color:var(--warn)}.b-bad{background:#7f1d1d;color:var(--bad)}
.bar{height:8px;border-radius:99px;background:#1e2948;overflow:hidden;min-width:65px}
.fill{height:100%;border-radius:99px}
footer{color:var(--mut);font-size:.78rem;margin-top:16px;text-align:center}
.tbl-wrap{overflow-x:auto}
</style></head><body><div class="wrap">
<header>
  <h1>ESP32 <span>WiFi Spectrum Analyzer</span></h1>
  <div class="btns">
    <button class="pri" onclick="refresh()">Scan Now</button>
    <button onclick="exportCSV()">Export CSV</button>
  </div>
</header>
<div class="grid">
  <div class="card"><div class="k">Networks Found</div><div class="v" id="sTotal">--</div></div>
  <div class="card"><div class="k">Best Channel</div><div class="v" id="sBest" style="color:var(--ok)">--</div></div>
  <div class="card"><div class="k">Security Score</div><div class="v" id="sSec">--</div></div>
  <div class="card"><div class="k">Open / Weak APs</div><div class="v" id="sWeak" style="color:var(--warn)">--</div></div>
</div>
<div class="card" style="margin-bottom:14px">
  <div class="k" style="margin-bottom:8px">2.4 GHz Channel Overlap Spectrum (Channels 1-14)</div>
  <canvas id="spec" width="960" height="260"></canvas>
</div>
<div class="card">
  <div class="k" style="margin-bottom:8px">Detected Access Points (Strongest First)</div>
  <div class="tbl-wrap"><table><thead><tr>
    <th>SSID</th><th>BSSID</th><th>Ch</th><th>Signal</th><th>Security</th>
  </tr></thead><tbody id="rows"></tbody></table></div>
</div>
<footer id="meta">Loading live spectrum data...</footer>
</div><script>
let lastData=null;
function secClass(s){if(s==='OPEN'||s==='WEP')return 'b-bad';if(s==='WPA')return 'b-warn';return 'b-ok';}
function drawSpectrum(d){
  const c=document.getElementById('spec'),ctx=c.getContext('2d');
  const W=c.width,H=c.height,padL=42,padR=20,padT=18,padB=30;
  ctx.clearRect(0,0,W,H);
  ctx.strokeStyle='#1d2948';ctx.lineWidth=1;ctx.font='12px system-ui';ctx.fillStyle='#8fa2cf';
  for(let r=-100;r<=-30;r+=10){
    const y=padT+(H-padT-padB)*((-30-r)/70);
    ctx.beginPath();ctx.moveTo(padL,y);ctx.lineTo(W-padR,y);ctx.stroke();
    ctx.fillText(r+'',6,y+4);
  }
  const chX=ch=>padL+(W-padL-padR)*((ch-0.5)/14);
  for(let ch=1;ch<=14;ch++){
    const x=chX(ch);
    ctx.fillStyle=(ch===d.bestChannel)?'#34d399':'#8fa2cf';
    ctx.fillText(String(ch),x-(ch>9?7:4),H-10);
  }
  const palette=['#38bdf8','#34d399','#a78bfa','#fbbf24','#f472b6','#60a5fa','#fb923c'];
  d.aps.forEach((ap,idx)=>{
    const col=(ap.auth==='OPEN'||ap.auth==='WEP')?'#f87171':palette[idx%palette.length];
    const center=ap.channel,topRssi=Math.max(-98,Math.min(-30,ap.rssi));
    const peakY=padT+(H-padT-padB)*((-30-topRssi)/70);
    const baseY=H-padB;
    ctx.beginPath();
    for(let s=-2.2;s<=2.21;s+=0.15){
      const x=chX(center+s);
      const gain=Math.cos((s/2.2)*Math.PI/2);
      const y=baseY-(baseY-peakY)*(gain*gain);
      if(s===-2.2)ctx.moveTo(x,y);else ctx.lineTo(x,y);
    }
    ctx.strokeStyle=col;ctx.lineWidth=2;ctx.stroke();
    ctx.globalAlpha=0.14;ctx.lineTo(chX(center+2.2),baseY);ctx.lineTo(chX(center-2.2),baseY);ctx.closePath();
    ctx.fillStyle=col;ctx.fill();ctx.globalAlpha=1;
    if(idx<8){ctx.fillStyle=col;ctx.fillText(ap.ssid.slice(0,12),chX(center)-26,Math.max(14,peakY-5));}
  });
}
function render(d){
  lastData=d;
  document.getElementById('sTotal').textContent=d.aps.length;
  document.getElementById('sBest').textContent='Ch '+d.bestChannel;
  const se=document.getElementById('sSec');
  se.textContent=d.securityScore+'/100';
  se.style.color=d.securityScore>=80?'var(--ok)':d.securityScore>=55?'var(--warn)':'var(--bad)';
  document.getElementById('sWeak').textContent=d.open+' / '+d.weak;
  drawSpectrum(d);
  const tb=document.getElementById('rows');tb.innerHTML='';
  d.aps.forEach(ap=>{
    const pct=Math.max(4,Math.min(100,(ap.rssi+100)*1.45));
    const col=ap.rssi>-55?'#34d399':ap.rssi>-75?'#fbbf24':'#f87171';
    const tr=document.createElement('tr');
    tr.innerHTML=`<td>${ap.ssid.replace(/[<>&]/g,'')}</td><td>${ap.bssid}</td><td>${ap.channel}</td>`+
      `<td><div style="display:flex;align-items:center;gap:8px"><div class="bar"><div class="fill" style="width:${pct}%;background:${col}"></div></div><span>${ap.rssi} dBm</span></div></td>`+
      `<td><span class="badge ${secClass(ap.auth)}">${ap.auth}</span></td>`;
    tb.appendChild(tr);
  });
  document.getElementById('meta').textContent=`Target: ${d.target} | Free Heap: ${d.heapKB} KB | Scan: ${d.scanMs} ms | Auto-refreshes every 6s`;
}
async function refresh(){
  try{const r=await fetch('/api/scan');render(await r.json());}
  catch(e){document.getElementById('meta').textContent='Connection lost, retrying...';}
}
function exportCSV(){
  if(!lastData)return;
  let csv='SSID,BSSID,Channel,RSSI,Security\n';
  lastData.aps.forEach(a=>{csv+=`"${a.ssid.replace(/"/g,'""')}",${a.bssid},${a.channel},${a.rssi},${a.auth}\n`;});
  const blob=new Blob([csv],{type:'text/csv'});
  const u=URL.createObjectURL(blob);const a=document.createElement('a');
  a.href=u;a.download='esp32-wifi-spectrum.csv';a.click();URL.revokeObjectURL(u);
}
refresh();setInterval(refresh,6000);
</script></body></html>)rawliteral";

void handleRoot() {
	server.send_P(200, "text/html", INDEX_HTML);
}

void handleApiScan() {
	String json;
	json.reserve(2048);
	json += F("{\"target\":\"");
	json += BOARD_TARGET_NAME;
	json += F("\",\"bestChannel\":");
	json += bestChannel;
	json += F(",\"securityScore\":");
	json += securityScore;
	json += F(",\"open\":");
	json += countOpen;
	json += F(",\"weak\":");
	json += countWeak;
	json += F(",\"hidden\":");
	json += countHidden;
	json += F(",\"heapKB\":");
	json += ESP.getFreeHeap() / 1024;
	json += F(",\"scanMs\":");
	json += lastScanDurMs;
	json += F(",\"channels\":[");
	for (int c = 1; c <= 14; c++) {
		if (c > 1) json += ',';
		json += String(chScore[c], 1);
	}
	json += F("],\"aps\":[");
	for (int i = 0; i < apCount; i++) {
		if (i > 0) json += ',';
		json += F("{\"ssid\":\"");
		json += jsonEscape(aps[i].ssid);
		json += F("\",\"bssid\":\"");
		json += aps[i].bssid;
		json += F("\",\"channel\":");
		json += aps[i].channel;
		json += F(",\"rssi\":");
		json += aps[i].rssi;
		json += F(",\"auth\":\"");
		json += authName(aps[i].authCode);
		json += F("\"}");
	}
	json += F("]}");
	server.send(200, "application/json", json);
}

void handleApiSystem() {
	String json = "{\"version\":\"" FW_VERSION "\",\"target\":\"" BOARD_TARGET_NAME "\",\"ip\":\"" + activeIP +
		"\",\"freeHeap\":" + String(ESP.getFreeHeap()) +
		",\"uptimeSec\":" + String(millis() / 1000) + "}";
	server.send(200, "application/json", json);
}

// ---------------------------------------------------------------------------
// OLED Rendering (3 pages cycled via BOOT button)
// ---------------------------------------------------------------------------
void renderOLED() {
#if ENABLE_OLED
	if (!oledReady) return;
	display.clearDisplay();
	display.setTextSize(1);
	display.setTextColor(COL_WHITE);

	if (oledPage == 0) {
		display.setCursor(0, 0);
		display.printf("Ch Radar   Best:%2d", bestChannel);
		display.drawLine(0, 9, OLED_WIDTH - 1, 9, COL_WHITE);
		float maxE = 10.0f;
		for (int c = 1; c <= 13; c++) if (chScore[c] > maxE) maxE = chScore[c];
		for (int c = 1; c <= 13; c++) {
			int x = (c - 1) * 9 + 5;
			int h = (int)((chScore[c] / maxE) * 40.0f);
			if (h < 1 && chScore[c] > 0) h = 1;
			display.fillRect(x, 52 - h, 6, h, COL_WHITE);
		}
		display.setCursor(0, 56);
		display.printf("1   5   9   13  (%dAP)", apCount);
	} else if (oledPage == 1) {
		display.setCursor(0, 0);
		display.printf("Strongest APs (%d)", apCount);
		display.drawLine(0, 9, OLED_WIDTH - 1, 9, COL_WHITE);
		for (int i = 0; i < 4 && i < apCount; i++) {
			display.setCursor(0, 13 + i * 10);
			String s = aps[i].ssid;
			if (s.length() > 11) s = s.substring(0, 11);
			display.printf("%-11s %3d C%d", s.c_str(), aps[i].rssi, aps[i].channel);
		}
		display.setCursor(0, 56);
		display.print(F("BOOT: Next screen"));
	} else {
		display.setCursor(0, 0);
		display.print(F("Audit & Web UI"));
		display.drawLine(0, 9, OLED_WIDTH - 1, 9, COL_WHITE);
		display.setCursor(0, 13);
		display.printf("Sec Score: %d/100", securityScore);
		display.setCursor(0, 24);
		display.printf("Open:%d Wk:%d Mod:%d", countOpen, countWeak, countModern);
		display.setCursor(0, 36);
		display.print(F("AP: " AP_SSID));
		display.setCursor(0, 48);
		display.print("http://" + activeIP);
	}
	display.display();
#endif
}

void setup() {
	beginBoardSerial(115200);
	pinMode(PIN_BTN_ACTION, INPUT_PULLUP);
	Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
	Wire.setClock(OLED_I2C_FREQ);

#if ENABLE_OLED
	uint8_t addr = detectOledAddress(Wire);
	if (addr != 0) {
		#if OLED_DRIVER_SH1106
			oledReady = display.begin(addr, true);
		#else
			oledReady = display.begin(SSD1306_SWITCHCAPVCC, addr);
		#endif
		if (oledReady) {
			display.clearDisplay();
			display.setTextSize(1);
			display.setTextColor(COL_WHITE);
			display.setCursor(0, 16);
			display.println(F("WiFi Spectrum " FW_VERSION));
			display.setCursor(0, 30);
			display.println(F("Starting radar..."));
			display.display();
		}
	}
#endif

	if (strlen(STA_SSID) > 0) {
		WiFi.mode(WIFI_STA);
		WiFi.begin(STA_SSID, STA_PASS);
		unsigned long t0 = millis();
		while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) delay(200);
		if (WiFi.status() == WL_CONNECTED) {
			activeIP = WiFi.localIP().toString();
			Serial.println("[WIFI] Connected STA IP: http://" + activeIP);
		} else {
			WiFi.mode(WIFI_AP_STA);
			WiFi.softAP(AP_SSID, AP_PASS);
			activeIP = WiFi.softAPIP().toString();
		}
	} else {
		WiFi.mode(WIFI_AP_STA);
		WiFi.softAP(AP_SSID, AP_PASS);
		activeIP = WiFi.softAPIP().toString();
		Serial.printf("[WIFI] SoftAP '%s' (pass: %s)\n", AP_SSID, AP_PASS);
		Serial.println("[WEB ] Dashboard: http://" + activeIP);
	}

	if (MDNS.begin("esp32-spectrum")) {
		Serial.println(F("[mDNS] http://esp32-spectrum.local"));
	}

	server.on("/", handleRoot);
	server.on("/api/scan", handleApiScan);
	server.on("/api/system", handleApiSystem);
	server.begin();

	runScan();
	renderOLED();
}

void loop() {
	server.handleClient();

	unsigned long now = millis();
	if (digitalRead(PIN_BTN_ACTION) == LOW && now - lastBtnMs > 250) {
		lastBtnMs = now;
		oledPage = (oledPage + 1) % 3;
		renderOLED();
	}

	if (now - lastScanMs > SCAN_EVERY_MS) {
		runScan();
		renderOLED();
	}
	delay(5);
}
