#include <WiFi.h>
#include <WiFiMulti.h>
#include <PubSubClient.h>
#include <PZEM004Tv30.h>

// ================= CONFIG =================
#define BAUD_RATE 115200

#define LOAD_ON LOW
#define LOAD_OFF HIGH

#define TOTAL_DEVICES 2

// LOAD PINS
int loadPins[TOTAL_DEVICES] = {18, 19};

// PZEM UART
#define PZEM_RX 16
#define PZEM_TX 17

HardwareSerial PZEM_SERIAL(2);
PZEM004Tv30 pzems[TOTAL_DEVICES];

// WIFI
WiFiMulti wifiMulti;

// MQTT
const char* MQTT_SERVER = "broker.emqx.io";
const int MQTT_PORT = 1883;

WiFiClient espClient;
PubSubClient client(espClient);

// DEVICE
String deviceId;
String PUB_TOPIC;
String SUB_TOPIC;

// ================= WIFI =================
void setupWiFi() {

  wifiMulti.addAP("COFE_Link", "Cofe@123");
  wifiMulti.addAP("cofe", "12345678");

  Serial.println("Connecting WiFi...");

  while (wifiMulti.run() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Connected");
}

// ================= MQTT =================
void callback(char* topic, byte* payload, unsigned int length) {

  String msg = "";
  for (int i = 0; i < length; i++)
    msg += (char)payload[i];

  Serial.println("CMD: " + msg);

  if (msg == "AC_ON") digitalWrite(loadPins[0], LOAD_ON);
  if (msg == "AC_OFF") digitalWrite(loadPins[0], LOAD_OFF);

  if (msg == "FAN_ON") digitalWrite(loadPins[1], LOAD_ON);
  if (msg == "FAN_OFF") digitalWrite(loadPins[1], LOAD_OFF);
}

void reconnectMQTT() {

  while (!client.connected()) {

    Serial.print("Connecting MQTT...");

    if (client.connect(deviceId.c_str())) {
      Serial.println("Connected");
      client.subscribe(SUB_TOPIC.c_str());
    } else {
      Serial.print("Failed: ");
      Serial.println(client.state());
      delay(2000);
    }
  }
}

// ================= SETUP =================
void setup() {

  Serial.begin(BAUD_RATE);

  // LOAD PINS
  for (int i = 0; i < TOTAL_DEVICES; i++) {
    pinMode(loadPins[i], OUTPUT);
    digitalWrite(loadPins[i], LOAD_OFF);
  }

  // DEVICE ID
  deviceId = "ESP32_" + WiFi.macAddress();
  deviceId.replace(":", "");

  PUB_TOPIC = "energy/" + deviceId;
  SUB_TOPIC = "control/" + deviceId;

  // WIFI
  setupWiFi();

  // MQTT
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(callback);

  // PZEM INIT
  PZEM_SERIAL.begin(9600, SERIAL_8N1, PZEM_RX, PZEM_TX);

  for (int i = 0; i < TOTAL_DEVICES; i++) {
    pzems[i] = PZEM004Tv30(PZEM_SERIAL, PZEM_RX, PZEM_TX, 0x55 + i);
  }

  Serial.println("DEVICE READY: " + deviceId);
}

// ================= LOOP =================
void loop() {

  if (!client.connected()) reconnectMQTT();
  client.loop();

  String payload = "{";
  payload += "\"device\":\"" + deviceId + "\",";

  for (int i = 0; i < TOTAL_DEVICES; i++) {

    float v = pzems[i].voltage();
    float c = pzems[i].current();
    float p = pzems[i].power();
    float e = pzems[i].energy();

    if (isnan(v)) v = 0;
    if (isnan(c)) c = 0;
    if (isnan(p)) p = 0;
    if (isnan(e)) e = 0;

    payload += "\"dev" + String(i) + "\":{";
    payload += "\"voltage\":" + String(v,2) + ",";
    payload += "\"current\":" + String(c,2) + ",";
    payload += "\"power\":" + String(p,2) + ",";
    payload += "\"energy\":" + String(e,3) + ",";
    payload += "\"status\":" + String(digitalRead(loadPins[i]));
    payload += "}";

    if (i < TOTAL_DEVICES - 1) payload += ",";
  }

  payload += "}";

  Serial.println(payload);

  client.publish(PUB_TOPIC.c_str(), payload.c_str());

  delay(3000);
}