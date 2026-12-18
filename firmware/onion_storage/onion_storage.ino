#include <LiquidCrystal.h>
#include <DHTesp.h>
#include <math.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>

// ===== CHANGE THESE TWO LINES =====
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
#define FIXED_LAST_NUMBER 126   // permanent address = router prefix + .126
// ==================================

#define DHT_PIN 4
#define MQ135_PIN 32
#define BUZZER_PIN 13
#define RELAY_PIN 25

LiquidCrystal lcd(21, 22, 18, 19, 23, 5);
DHTesp dht;

#define TEMP_MAX 35.0
#define HUM_MAX 80.0
#define GAS_MAX 1500
#define RELAY_ON HIGH
#define RELAY_OFF LOW

float temperature = 0;
float humidity = 0;
int gasValue = 0;
bool dhtValid = false;
bool tempAlert = false, humAlert = false, gasAlert = false, systemAlert = false;
unsigned long lastDHTRead = 0, lastDisplayChange = 0;
int displayIndex = 0;

WebServer server(80);

// ===== SERVER-SIDE DASHBOARD (no JavaScript needed; refreshes itself every 2 s) =====
#define HN 40                      // number of readings kept for the trend graph
float histT[HN], histH[HN];
int histG[HN];
int histCount = 0, histNext = 0;

void pushHistory() {               // called every time the DHT22 is read (every 2 s)
  if (!dhtValid) return;
  histT[histNext] = temperature;
  histH[histNext] = humidity;
  histG[histNext] = gasValue;
  histNext = (histNext + 1) % HN;
  if (histCount < HN) histCount++;
}

String trendLine(int which, const char* color) {
  if (histCount < 2) return "";
  float mn = 1e9, mx = -1e9;
  for (int k = 0; k < histCount; k++) {
    int i = (histNext - histCount + k + HN) % HN;
    float v = (which == 0) ? histT[i] : (which == 1) ? histH[i] : (float)histG[i];
    if (v < mn) mn = v;
    if (v > mx) mx = v;
  }
  if (mx - mn < 1) { mn -= 0.5; mx += 0.5; }
  String p = String("<polyline fill='none' stroke='") + color + "' stroke-width='2' points='";
  for (int k = 0; k < histCount; k++) {
    int i = (histNext - histCount + k + HN) % HN;
    float v = (which == 0) ? histT[i] : (which == 1) ? histH[i] : (float)histG[i];
    int x = (int)(k * 300.0 / (histCount - 1));
    int y = (int)(90 - (v - mn) / (mx - mn) * 80);
    p += String(x) + "," + String(y) + " ";
  }
  p += "'/>";
  return p;
}

const char* COL[3] = {"#34d399", "#fbbf24", "#f87171"};
int level(float v, float lim, bool alert) { return alert ? 2 : (v >= lim * 0.9 ? 1 : 0); }

String uptimeText() {
  unsigned long s = millis() / 1000;
  char b[24];
  snprintf(b, sizeof(b), "%luh %02lum %02lus", s / 3600, (s / 60) % 60, s % 60);
  return String(b);
}

String card(const char* icon, const char* label, String value, const char* status, String note, int lvl) {
  return String("<div class='c' style='border-color:") + COL[lvl] + "'><div class='l'>" + icon + " " + label +
         "</div><div class='v'>" + value + "</div><div class='s' style='color:" + COL[lvl] + "'>" + status +
         "</div><div class='m'>" + note + "</div></div>";
}

const char CSS[] = R"css(
*{box-sizing:border-box;margin:0}
body{font-family:system-ui,-apple-system,Segoe UI,sans-serif;background:#0f172a;color:#e2e8f0;padding:14px;background-image:radial-gradient(600px 300px at 10% -5%,#1e3a8a66,transparent),radial-gradient(500px 300px at 100% 0,#0f766e44,transparent)}
.w{max-width:900px;margin:auto}
header{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:8px;margin-bottom:12px}
h1{font-size:20px}h1 small{display:block;font-size:12px;color:#94a3b8;font-weight:400}
.bd{padding:6px 12px;border-radius:99px;font-size:12px;font-weight:700;color:#6ee7b7;border:1px solid #34d39977;background:#34d39918}
.bd i{display:inline-block;width:8px;height:8px;border-radius:50%;background:#34d399;margin-right:6px;animation:b 1.2s infinite}
@keyframes b{50%{opacity:.3}}
.g{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:12px;margin-bottom:12px}
.c,.k{background:#1e293b99;border:2px solid #94a3b833;border-radius:18px;padding:16px}
.l{font-size:13px;color:#94a3b8}.v{font-size:34px;font-weight:800}.s{font-weight:700;font-size:14px}.m{font-size:12px;color:#94a3b8;margin-top:6px}
.hero{border-radius:18px;padding:18px;text-align:center;font-size:22px;font-weight:800;margin-bottom:12px;border:2px solid}
.hero small{display:block;font-size:14px;font-weight:500;margin-top:4px;color:#e2e8f0}
.fan{width:70px;height:70px;fill:#64748b;flex-shrink:0}.on .fan{fill:#34d399;animation:sp .6s linear infinite}
@keyframes sp{to{transform:rotate(360deg)}}
.dog{width:190px;display:block;margin:auto}.tail{transform-origin:20px 108px}
.m0 .tail{animation:wg .35s ease-in-out infinite alternate}@keyframes wg{from{transform:rotate(-22deg)}to{transform:rotate(22deg)}}
.m1 .head{animation:sn .5s ease-in-out infinite alternate}@keyframes sn{to{transform:translateY(3px)}}
.m2 .head{animation:bk .12s linear infinite}@keyframes bk{25%{transform:translate(-2px,1px)}75%{transform:translate(2px,-1px)}}
.t{text-align:center;color:#cbd5e1;font-size:14px;margin-top:8px}
svg.ch{width:100%;height:130px;margin-top:6px}.lg{font-size:12px;display:flex;gap:14px;margin-top:6px}
.f{text-align:center;font-size:12px;color:#94a3b8;margin:12px 0}
)css";

String buildPage() {
  int lt = dhtValid ? level(temperature, TEMP_MAX, tempAlert) : 0;
  int lh = dhtValid ? level(humidity, HUM_MAX, humAlert) : 0;
  int lg = level(gasValue, GAS_MAX, gasAlert);
  int mood = gasAlert ? 2 : ((lt > 0 || lh > 0 || lg > 0 || systemAlert) ? 1 : 0);
  const char* TS[3] = {"Normal", "Warning", "ALERT"};
  const char* GS[3] = {"Fresh", "Moderate", "HIGH"};

  String h;
  h.reserve(9000);
  h += "<!DOCTYPE html><html><head><meta charset='utf-8'><meta http-equiv='refresh' content='2'>";
  h += "<meta name='viewport' content='width=device-width,initial-scale=1'><title>Smart Onion Storage System</title><style>";
  h += CSS;
  h += "</style></head><body><div class='w'><header><h1>&#129477; Smart Onion Storage System<small>Built by Anushka and Harsh</small></h1>";
  h += "<div class='bd'><i></i>System Online &middot; live " + uptimeText() + "</div></header>";

  // status banner
  String why = "";
  if (tempAlert) why += "Temperature high";
  if (humAlert) { if (why.length()) why += " &bull; "; why += "Humidity high"; }
  if (gasAlert) { if (why.length()) why += " &bull; "; why += "Air quality bad"; }
  if (systemAlert)
    h += "<div class='hero' style='color:#f87171;background:#f8717122;border-color:#f87171'>&#9888; Open vents! Check onions<small>" + why + "</small></div>";
  else if (!dhtValid)
    h += "<div class='hero' style='color:#fbbf24;background:#fbbf2422;border-color:#fbbf24'>DHT22 sensor error<small>Check the sensor wiring</small></div>";
  else
    h += "<div class='hero' style='color:#34d399;background:#34d39922;border-color:#34d399'>&#9989; All good<small>Onions are safe</small></div>";

  // sensor cards
  h += "<div class='g'>";
  h += card("&#127777;", "Temperature", dhtValid ? String(temperature, 1) + "&deg;C" : String("--"), TS[lt], "Alert above " + String((int)TEMP_MAX) + "&deg;C", lt);
  h += card("&#128167;", "Relative humidity", dhtValid ? String(humidity, 0) + "%" : String("--"), TS[lh], "Alert above " + String((int)HUM_MAX) + "%", lh);
  h += card("&#127787;", "Gas (MQ-135 raw)", String(gasValue), GS[lg], "Alert above " + String(GAS_MAX), lg);
  h += String("<div class='k") + (systemAlert ? " on" : "") + "' style='display:flex;gap:14px;align-items:center'>";
  h += "<svg class='fan' viewBox='0 0 24 24'><path d='M12 11a1 1 0 100 2 1 1 0 000-2zM12 2c-2.5 0-3.5 2.5-3 5 .3 1.6 1.6 3 3 4 0-3 1-5 1-6 0-2-.5-3-1-3zM22 12c0-2.5-2.5-3.5-5-3-1.6.3-3 1.6-4 3 3 0 5 1 6 1 2 0 3-.5 3-1zM12 22c2.5 0 3.5-2.5 3-5-.3-1.6-1.6-3-3-4 0 3-1 5-1 6 0 2 .5 3 1 3zM2 12c0 2.5 2.5 3.5 5 3 1.6-.3 3-1.6 4-3-3 0-5-1-6-1-2 0-3 .5-3 1z'/></svg>";
  h += String("<div><div class='l'>Ventilation fan</div><div class='v' style='color:") + (systemAlert ? COL[2] : "#94a3b8") + "'>" + (systemAlert ? "ON" : "OFF") +
       "</div><div class='m'>Buzzer: " + (systemAlert ? "ON" : "OFF") + " &middot; Automatic mode</div></div></div>";
  h += "</div>";

  // watchdog
  h += String("<div class='g'><div class='k'><div class='l'>Air Quality Watchdog</div><svg class='dog m") + mood + "' viewBox='0 0 160 150'>";
  h += "<g class='tail'><path d='M20 108Q4 90 14 70' stroke='#d97706' stroke-width='9' fill='none' stroke-linecap='round'/></g>";
  h += "<ellipse cx='82' cy='118' rx='42' ry='28' fill='#f59e0b'/><rect x='52' y='125' width='14' height='22' rx='7' fill='#f59e0b'/><rect x='98' y='125' width='14' height='22' rx='7' fill='#f59e0b'/>";
  h += "<g class='head'><path d='M46 40Q28 40 32 76Q46 72 54 56Z' fill='#b45309'/><path d='M118 40Q136 40 132 76Q118 72 110 56Z' fill='#b45309'/>";
  h += "<circle cx='82' cy='62' r='40' fill='#fbbf24'/><ellipse cx='82' cy='78' rx='22' ry='16' fill='#fef3c7'/>";
  h += "<circle cx='66' cy='56' r='6' fill='#1e293b'/><circle cx='98' cy='56' r='6' fill='#1e293b'/><circle cx='68' cy='54' r='2' fill='#fff'/><circle cx='100' cy='54' r='2' fill='#fff'/><ellipse cx='82' cy='72' rx='7' ry='5' fill='#1e293b'/>";
  if (mood == 2) h += "<path d='M68 84Q82 74 96 84' stroke='#1e293b' stroke-width='3' fill='none'/><path d='M56 44L74 50M108 44L90 50' stroke='#1e293b' stroke-width='4' stroke-linecap='round'/>";
  else h += "<path d='M70 82Q82 94 94 82' stroke='#1e293b' stroke-width='3' fill='none'/>";
  if (mood == 0) h += "<ellipse cx='82' cy='90' rx='6' ry='7' fill='#fb7185'/>";
  h += "</g></svg><div class='t'>";
  if (mood == 0) h += "All clear! Onions are fresh.";
  else if (mood == 2) h += "Warning! High gas detected! Check storage!";
  else if (humAlert) h += "Sniffing high humidity... Fan activated!";
  else if (tempAlert) h += "Sniffing high temperature... Fan activated!";
  else if (systemAlert) h += "Sniffing something off... Fan activated!";
  else h += "Readings are close to a limit. Keeping watch.";
  h += "</div></div>";

  // trend graph
  h += "<div class='k'><div class='l'>Live trend (last " + String(histCount * 2) + " seconds)</div>";
  if (histCount < 2) h += "<div class='t'>Collecting data...</div>";
  else h += "<svg class='ch' viewBox='0 0 300 100' preserveAspectRatio='none'>" + trendLine(0, "#fb923c") + trendLine(1, "#38bdf8") + trendLine(2, "#a78bfa") + "</svg>";
  h += "<div class='lg'><span style='color:#fb923c'>&#9632; Temperature</span><span style='color:#38bdf8'>&#9632; Humidity</span><span style='color:#a78bfa'>&#9632; Gas</span></div></div></div>";

  h += "<div class='f'>The page refreshes itself every 2 seconds &middot; same values as the Serial Monitor</div></div></body></html>";
  return h;
}

void handleRoot() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html; charset=utf-8", buildPage());
}

void handleData() {
  String j = "{\"t\":" + (dhtValid ? String(temperature, 1) : String("null")) +
             ",\"h\":" + (dhtValid ? String(humidity, 0) : String("null")) +
             ",\"g\":" + String(gasValue) +
             ",\"f\":" + (systemAlert ? "true" : "false") +
             ",\"ta\":" + (tempAlert ? "true" : "false") +
             ",\"ha\":" + (humAlert ? "true" : "false") +
             ",\"ga\":" + (gasAlert ? "true" : "false") +
             ",\"lt\":" + String(TEMP_MAX, 0) +
             ",\"lh\":" + String(HUM_MAX, 0) +
             ",\"lg\":" + String(GAS_MAX) + "}";
  server.send(200, "application/json", j);
}

void printLCDLine(int row, const char* message) {
  lcd.setCursor(0, row);
  lcd.print("                ");
  lcd.setCursor(0, row);
  lcd.print(message);
}

void setup() {
  Serial.begin(115200);

  // Outputs first: buzzer and fan start in the OFF state
  pinMode(MQ135_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(RELAY_PIN, RELAY_OFF);

  lcd.begin(16, 2);
  dht.setup(DHT_PIN, DHTesp::DHT22);
  printLCDLine(0, "0NI0N ST0RAGE");
  printLCDLine(1, "C0NNECTING WI-FI");

  delay(1000);
  Serial.println();
  Serial.println("PROGRAM STARTED");
  Serial.print("Connecting to Wi-Fi: ");
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) { delay(500); Serial.print("."); }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    // Make the address permanent: same router, fixed last number
    IPAddress gw = WiFi.gatewayIP(), sn = WiFi.subnetMask();
    IPAddress fixedIp(gw[0], gw[1], gw[2], FIXED_LAST_NUMBER);
    bool fits = (fixedIp != gw);
    for (int i = 0; i < 4; i++) if ((fixedIp[i] & sn[i]) != (gw[i] & sn[i])) fits = false;
    if (!fits) Serial.println("Fixed address does not fit this network - keeping the automatic address");
    if (fits) {
    WiFi.disconnect();
    delay(200);
    WiFi.config(fixedIp, gw, sn, gw);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) { delay(500); Serial.print("."); }
    Serial.println();
    if (WiFi.status() != WL_CONNECTED) {   // fall back to an automatic address
      WiFi.disconnect();
      delay(200);
      WiFi.config(IPAddress(0, 0, 0, 0), IPAddress(0, 0, 0, 0), IPAddress(0, 0, 0, 0));
      WiFi.begin(WIFI_SSID, WIFI_PASS);
      t0 = millis();
      while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) { delay(500); Serial.print("."); }
      Serial.println();
    }
    }
  }
  if (WiFi.status() == WL_CONNECTED) {
    MDNS.begin("onion");
    Serial.print("OPEN THIS ADDRESS ON YOUR PHONE: http://");
    Serial.println(WiFi.localIP());
    Serial.println("or: http://onion.local");
  } else {
    Serial.println("WI-FI NOT CONNECTED - check name/password, use 2.4 GHz");
    Serial.print("Wi-Fi status code: ");
    Serial.println(WiFi.status());   // 1 = name not found, 4 = wrong password, 6 = not connected
    Serial.println("Networks the ESP32 can see:");
    int found = WiFi.scanNetworks();
    for (int i = 0; i < found; i++) {
      Serial.print("  ");
      Serial.print(WiFi.SSID(i));
      Serial.print("   (signal ");
      Serial.print(WiFi.RSSI(i));
      Serial.println(" dBm)");
    }
    if (found <= 0) Serial.println("  none - hotspot is off, too far away, or 5 GHz only");
  }
  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();

  printLCDLine(1, "SYSTEM STARTING");
  delay(1500);
  lcd.clear();
  Serial.println("SMART 0NI0N ST0RAGE STARTED");
}

void loop() {
  unsigned long currentTime = millis();

  if (currentTime - lastDHTRead >= 2000) {
    lastDHTRead = currentTime;
    TempAndHumidity data = dht.getTempAndHumidity();
    temperature = data.temperature;
    humidity = data.humidity;
    dhtValid = !isnan(temperature) && !isnan(humidity);
    tempAlert = dhtValid && temperature > TEMP_MAX;
    humAlert = dhtValid && humidity > HUM_MAX;
    pushHistory();
  }

  gasValue = analogRead(MQ135_PIN);
  gasAlert = gasValue > GAS_MAX;
  systemAlert = tempAlert || humAlert || gasAlert;

  if (systemAlert) {
    tone(BUZZER_PIN, 1000);
    digitalWrite(RELAY_PIN, RELAY_ON);
  } else {
    noTone(BUZZER_PIN);
    digitalWrite(BUZZER_PIN, LOW);
    digitalWrite(RELAY_PIN, RELAY_OFF);
  }

  int alertCount = 0;
  if (tempAlert) alertCount++;
  if (humAlert) alertCount++;
  if (gasAlert) alertCount++;

  if (currentTime - lastDisplayChange >= 1200) {
    lastDisplayChange = currentTime;
    displayIndex++;
  }

  char value[17];
  if (systemAlert) {
    int shown = 0;
    int target = displayIndex % alertCount;
    if (tempAlert) {
      if (shown == target) {
        printLCDLine(0, "TEMP IS HIGH!");
        snprintf(value, sizeof(value), "TEMP: %.1f C", temperature);
        printLCDLine(1, value);
      }
      shown++;
    }
    if (humAlert) {
      if (shown == target) {
        printLCDLine(0, "HUM IS HIGH!");
        snprintf(value, sizeof(value), "HUM: %.1f%%", humidity);
        printLCDLine(1, value);
      }
      shown++;
    }
    if (gasAlert) {
      if (shown == target) {
        printLCDLine(0, "GAS IS HIGH!");
        snprintf(value, sizeof(value), "GAS: %d", gasValue);
        printLCDLine(1, value);
      }
    }
  } else {
    if (!dhtValid) {
      printLCDLine(0, "DHT22 ERR0R!");
      printLCDLine(1, "Check Sens0r");
    } else {
      int n = displayIndex % 3;
      printLCDLine(0, "STATUS: N0RMAL");
      if (n == 0) snprintf(value, sizeof(value), "TEMP: %.1f C", temperature);
      else if (n == 1) snprintf(value, sizeof(value), "HUM: %.1f%%", humidity);
      else snprintf(value, sizeof(value), "GAS: %d", gasValue);
      printLCDLine(1, value);
    }
  }

  Serial.println("------------------------");
  Serial.print("Temperature: "); if (dhtValid) Serial.println(temperature); else Serial.println("Sensor Error");
  Serial.print("Humidity: "); if (dhtValid) Serial.println(humidity); else Serial.println("Sensor Error");
  Serial.print("MQ135 Gas Value: "); Serial.println(gasValue);
  Serial.print("Buzzer: "); Serial.println(systemAlert ? "ON" : "OFF");
  Serial.print("Fan: "); Serial.println(systemAlert ? "ON" : "OFF");

  server.handleClient();
  delay(100);
}
