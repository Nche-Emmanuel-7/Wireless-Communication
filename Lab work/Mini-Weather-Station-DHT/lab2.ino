/*********************************************************************
  ESP32_DHT_OTA_mDNS
  Mini weather station: ESP32 + DHT11
  Reads temperature, humidity and heat index.
  Web page: http://simple_IOT.local
  OTA page: http://simple_IOT.local/update
*********************************************************************/

#include <WiFi.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <ElegantOTA.h>
#include <DHT.h>

// ---------- PUT YOUR WI-FI DETAILS HERE ----------
const char* ssid     = "Redmi 13";       // Replace with your hotspot name
const char* password = "7777Emzie";   // Replace with your hotspot password

const char* hostName = "simple_IOT";

// ---------- SENSOR ----------
#define DHTPIN 4
#define DHTTYPE DHT11   // Blue DHT11 sensor

const unsigned long SAMPLE_INTERVAL_MS = 2000;

DHT dht(DHTPIN, DHTTYPE);
WebServer server(80);

float temperature = NAN;
float humidity = NAN;
float heatIndex = NAN;
unsigned long lastSample = 0;

// Read sensor and calculate heat index
void readSensor() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();  // Celsius

  if (isnan(h) || isnan(t)) {
    Serial.println("Failed to read from DHT sensor! Check wiring.");
    return;
  }

  humidity = h;
  temperature = t;
  heatIndex = dht.computeHeatIndex(t, h, false);  // false = Celsius

  Serial.print("Temperature = ");
  Serial.print(temperature, 2);
  Serial.println(" *C");

  Serial.print("Humidity    = ");
  Serial.print(humidity, 2);
  Serial.println(" %");

  Serial.print("Heat index  = ");
  Serial.print(heatIndex, 2);
  Serial.println(" *C");
  Serial.println();
}

// ---------- WEB PAGE DISPLAY ----------
// ---------- WEB PAGE DISPLAY ----------
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML><html><head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="refresh" content="5">
<title>%SENSOR% Weather Station By Austensia Ginyo</title>
<style>
body{font-family:Arial;text-align:center;margin:0;background:#f4f4f4}
.top{background:#2f2f2f;color:#fff;padding:14px;font-size:1.5rem;font-weight:bold}
.card{background:#fff;max-width:320px;margin:18px auto;padding:14px;box-shadow:2px 2px 12px rgba(0,0,0,.3)}
.lbl{font-size:.9rem;font-weight:bold;color:#555}
.val{font-size:2.2rem;margin:6px 0 14px}
</style></head><body>
<div class="top">
  %SENSOR% Weather Station
  <div style="font-size:1rem;font-weight:normal;margin-top:6px;">
    By Austensia Ginyo
  </div>
</div>
<div class="card">
  <div class="lbl">TEMPERATURE</div>
  <div class="val">%TEMPERATURE% &deg;C</div>
  <div class="lbl">HUMIDITY</div>
  <div class="val">%HUMIDITY% %</div>
  <div class="lbl">HEAT INDEX</div>
  <div class="val">%HEATINDEX% &deg;C</div>
</div></body></html>
)rawliteral";

String getPage() {
  String html = index_html;

  html.replace("%TEMPERATURE%",
               isnan(temperature) ? "--" : String(temperature, 2));
  html.replace("%HUMIDITY%",
               isnan(humidity) ? "--" : String(humidity, 2));
  html.replace("%HEATINDEX%",
               isnan(heatIndex) ? "--" : String(heatIndex, 2));
  html.replace("%SENSOR%", "DHT11");

  return html;
}

void setup() {
  Serial.begin(115200);
  dht.begin();

  // ---------- CONNECT TO WI-FI ----------
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  Serial.print("Connecting to Wi-Fi");

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi connection failed.");
    Serial.print("Wi-Fi status code: ");
    Serial.println(WiFi.status());
    return;
  }

  Serial.print("Connected to ");
  Serial.println(ssid);
  Serial.print("Station IP Address: ");
  Serial.println(WiFi.localIP());

  // ---------- mDNS ----------
  if (MDNS.begin(hostName)) {
    Serial.print("mDNS responder started: http://");
    Serial.print(hostName);
    Serial.println(".local");
    MDNS.addService("http", "tcp", 80);
  }

  // Take an initial reading before the first webpage request
  readSensor();
  lastSample = millis();

  // ---------- WEB SERVER ----------
  server.on("/", HTTP_GET, []() {
    server.send(200, "text/html", getPage());
  });

  server.on("/temperature", HTTP_GET, []() {
    server.send(200, "text/plain",
                isnan(temperature) ? "--" : String(temperature, 2));
  });

  server.on("/humidity", HTTP_GET, []() {
    server.send(200, "text/plain",
                isnan(humidity) ? "--" : String(humidity, 2));
  });

  ElegantOTA.begin(&server);  // OTA page at /update
  server.begin();

  Serial.println("HTTP server started");
}

void loop() {
  server.handleClient();
  ElegantOTA.loop();

  if (millis() - lastSample >= SAMPLE_INTERVAL_MS) {
    lastSample = millis();
    readSensor();
  }
}