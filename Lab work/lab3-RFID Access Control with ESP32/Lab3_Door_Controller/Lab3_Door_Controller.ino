
#include <WiFi.h>
#include <PubSubClient.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Preferences.h>

// ---------- Pins ----------
#define SS_PIN    5
#define RST_PIN   27
#define MODE_PIN 32
#define LED_PIN  2

// ---------- Mode & Timer Settings ----------
bool registerMode = false;
bool lastButtonState = HIGH;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;

unsigned long registerStartTime = 0;
const unsigned long REGISTER_TIMEOUT = 30000;

// ---------- Network Settings ----------
const char* WIFI_SSID = "Redmi 13";
const char* WIFI_PASS = "7777Emzie";
const char* MQTT_HOST = "10.30.10.140";
const int MQTT_PORT = 1883;
const char* CLIENT_ID = "lab3-reader-esp32-1";
const char* MQTT_USER = "lab3user";
const char* MQTT_PASS = "password";

const char* TOPIC_CMD = "lab3/door/cmd";
const char* TOPIC_LOG = "lab3/door/log";

const int MAX_CARDS = 20;

MFRC522 rfid(SS_PIN, RST_PIN);
WiFiClient net;
PubSubClient mqtt(net);
Preferences prefs;

// ---------- Mode Helper ----------
void setRegisterMode(bool enabled) {
  registerMode = enabled;
  digitalWrite(LED_PIN, enabled ? HIGH : LOW);

  if (enabled) {
    registerStartTime = millis();
    Serial.println("Mode switched to: REGISTER (LED ON) - Tap a card within 30s...");
  } else {
    Serial.println("Mode switched to: READ (LED OFF)");
  }
}

void checkModeButtonAndTimeout() {
  bool currentReading = digitalRead(MODE_PIN);

  if (currentReading == LOW && lastButtonState == HIGH) {
    if ((millis() - lastDebounceTime) > debounceDelay) {
      setRegisterMode(!registerMode);
      lastDebounceTime = millis();
    }
  }

  lastButtonState = currentReading;

  if (registerMode && (millis() - registerStartTime >= REGISTER_TIMEOUT)) {
    Serial.println(" -> Register mode timed out.");
    setRegisterMode(false);
  }
}

// ---------- Card Storage ----------
int cardCount() {
  return prefs.getInt("n", 0);
}

String slotKey(int i) {
  return "c" + String(i);
}

bool isRegistered(const String& id) {
  for (int i = 0; i < cardCount(); i++) {
    if (prefs.getString(slotKey(i).c_str(), "") == id)
      return true;
  }
  return false;
}

int registerCard(const String& id) {
  if (isRegistered(id)) return 0;

  int n = cardCount();
  if (n >= MAX_CARDS) return -1;

  prefs.putString(slotKey(n).c_str(), id);
  prefs.putInt("n", n + 1);

  return 1;
}

void listCards() {
  Serial.printf("%d registered card(s):\n", cardCount());

  for (int i = 0; i < cardCount(); i++) {
    Serial.printf(" [%d] %s\n", i,
      prefs.getString(slotKey(i).c_str(), "").c_str());
  }
}

// ---------- Helpers ----------
String uidToString() {
  String s;

  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) s += "0";
    s += String(rfid.uid.uidByte[i], HEX);
  }

  s.toUpperCase();
  return s;
}

void connectWiFi() {
  Serial.printf("Connecting to Wi-Fi %s", WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.printf("\nWi-Fi connected, IP %s\n",
    WiFi.localIP().toString().c_str());
}

void connectMQTT() {
  while (!mqtt.connected()) {
    Serial.printf("Connecting to MQTT broker %s ... ", MQTT_HOST);

    if (mqtt.connect(CLIENT_ID, MQTT_USER, MQTT_PASS)) {
      Serial.println("connected");
      mqtt.publish(TOPIC_LOG, "reader online");
    } else {
      Serial.printf("failed (rc=%d), retry in 2 s\n", mqtt.state());
      delay(2000);
    }
  }
}

void handleSerial() {
  if (!Serial.available()) return;

  char c = Serial.read();

  if (c == 'c') {
    prefs.clear();
    Serial.println("All cards cleared.");
  }

  if (c == 'l') listCards();
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);

  pinMode(MODE_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  Serial.println("Starting SPI...");
SPI.begin();

Serial.println("Initializing RC522...");
rfid.PCD_Init();

Serial.println("Checking RC522 firmware...");
rfid.PCD_DumpVersionToSerial();

Serial.println("RC522 initialization completed.");
  prefs.begin("rfid", false);
  listCards();

  connectWiFi();

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  connectMQTT();

  Serial.println("Ready. Current mode: READ. Press button to register a card.");
}

// ---------- Main Loop ----------
void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();
  if (!mqtt.connected()) connectMQTT();

  mqtt.loop();
  handleSerial();
  checkModeButtonAndTimeout();

  if (!rfid.PICC_IsNewCardPresent()) {
  delay(50);
  return;
}

if (!rfid.PICC_ReadCardSerial()) {
  delay(50);
  return;
}

  String id = uidToString();

  Serial.printf("Card UID: %s (mode: %s)\n",
    id.c_str(), registerMode ? "REGISTER" : "READ");

  if (registerMode) {
    int r = registerCard(id);

    if (r == 1)
      Serial.println("     -> Card registered.");
    else if (r == 0)
      Serial.println("     -> Card already registered.");
    else
      Serial.println("     -> Memory full, card NOT registered.");

    setRegisterMode(false);

  } else {
    if (isRegistered(id)) {
      mqtt.publish(TOPIC_CMD, "S1 ON");

      String log = "granted " + id;
      mqtt.publish(TOPIC_LOG, log.c_str());

      Serial.println(" -> Access granted. Published \"S1 ON\".");

    } else {
      String log = "denied " + id;
      mqtt.publish(TOPIC_LOG, log.c_str());

      Serial.println(" -> Access denied (card not registered).");
    }
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  delay(1000);
}
