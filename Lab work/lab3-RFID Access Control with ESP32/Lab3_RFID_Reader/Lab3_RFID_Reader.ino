
/*
  Lab 3 - RFID Access Control with MQTT
  ESP32 #2: DOOR CONTROLLER
*/

#include <WiFi.h>
#include <PubSubClient.h>

// ---------- Pins ----------
#define RELAY_PIN 26
#define LED_PIN 2
#define GREEN_LED_PIN 25
#define RED_LED_PIN 27
#define RELAY_ON HIGH
#define RELAY_OFF LOW

// ---------- Network settings ----------
const char* WIFI_SSID = "Redmi 13";
const char* WIFI_PASS = "7777Emzie";
const char* MQTT_HOST = "10.30.10.140";
const int MQTT_PORT = 1883;
const char* CLIENT_ID = "lab3-door-esp32-2";
const char* MQTT_USER = "lab3user";
const char* MQTT_PASS = "password";

const char* TOPIC_CMD = "lab3/door/cmd";
const char* TOPIC_STATUS = "lab3/door/status";

const unsigned long UNLOCK_MS = 5000;

WiFiClient net;
PubSubClient mqtt(net);

bool unlocked = false;
unsigned long unlockUntil = 0;

// ---------- Door control ----------
void setDoor(bool open) {
  unlocked = open;

  // Control relay and onboard LED
  digitalWrite(RELAY_PIN, open ? RELAY_ON : RELAY_OFF);
  digitalWrite(LED_PIN, open ? HIGH : LOW);

  // Control external green and red LEDs
  digitalWrite(GREEN_LED_PIN, open ? HIGH : LOW);
  digitalWrite(RED_LED_PIN, open ? LOW : HIGH);

  // Publish door status
  mqtt.publish(TOPIC_STATUS,
    open ? "S1 is ON (unlocked)" : "S1 is OFF (locked)");

  Serial.println(open ?
    "S1 ON -> relay energised, GREEN LED on" :
    "S1 OFF -> relay released, RED LED on");
}

// ---------- MQTT message handler ----------
void onMessage(char* topic, byte* payload, unsigned int len) {
  String msg;

  for (unsigned int i = 0; i < len; i++)
    msg += (char)payload[i];

  msg.trim();

  Serial.printf("Message on %s: %s\n", topic, msg.c_str());

  if (msg == "S1 ON") {
    setDoor(true);
    unlockUntil = millis() + UNLOCK_MS;
  }
  else if (msg == "S1 OFF") {
    setDoor(false);
  }
}

// ---------- Wi-Fi connection ----------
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

// ---------- MQTT connection ----------
void connectMQTT() {
  while (!mqtt.connected()) {
    Serial.printf("Connecting to MQTT broker %s ... ",
      MQTT_HOST);

    if (mqtt.connect(CLIENT_ID, MQTT_USER, MQTT_PASS,
        TOPIC_STATUS, 1, true, "door controller offline")) {

      Serial.println("connected");

      mqtt.subscribe(TOPIC_CMD, 1);
      mqtt.publish(TOPIC_STATUS,
        "door controller online", true);

    } else {
      Serial.printf("failed (rc=%d), retry in 2 s\n",
        mqtt.state());

      delay(2000);
    }
  }
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(RED_LED_PIN, OUTPUT);

  // Initial locked state
  digitalWrite(RELAY_PIN, RELAY_OFF);
  digitalWrite(LED_PIN, LOW);
  digitalWrite(GREEN_LED_PIN, LOW);
  digitalWrite(RED_LED_PIN, HIGH);

  connectWiFi();

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);

  connectMQTT();
}

// ---------- Main loop ----------
void loop() {
  if (WiFi.status() != WL_CONNECTED)
    connectWiFi();

  if (!mqtt.connected())
    connectMQTT();

  mqtt.loop();

  // Automatically lock after 5 seconds
  if (unlocked && (long)(millis() - unlockUntil) >= 0)
    setDoor(false);
}
