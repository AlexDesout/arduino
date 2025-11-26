#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <U8g2lib.h>

#ifdef U8X8_HAVE_HW_I2C
#include <Wire.h>
#endif

// ---------------- NOTES ----------------
#define C4 262
#define D4 294
#define F4 349
#define G4 392
#define A4 440
#define E4 330
#define B4 494
#define B3 247
#define C5 523
#define D5 587
#define E5 659

// ---------------- DURÉES ----------------
#define WHOLE 1
#define HALF 0.5
#define QUARTER 0.25

// ---------------- WIFI ----------------
const char* ssid = "Iphonesinge";
const char* password = "juljuljul";

// ---------------- MQTT ----------------
const char* mqtt_broker = "broker.emqx.io";
const int mqtt_port = 1883;

const char* topic_gsr = "homeTrainerCastres/Group3-A/GSR";
const char* topic_mac = "homeTrainerCastres/Group3-A/MAC";
const char* topic_cmd = "homeTrainerCastres/Group3-A/CMD";

WiFiClient espClient;
String MAC_address = "";
String client_id = "ArduinoClient-";
PubSubClient mqtt_client(espClient);

// ---------------- OLED ----------------
U8G2_SSD1306_128X64_ALT0_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

// ---------------- GSR ----------------
const int GSR_PIN = A0;

// ---------------- BUZZER ----------------
const int BUZZER = 3;

// ---------------- MELODIES ----------------
// Low stress
int tune_low[] = {C4, D4, F4, G4, A4, G4, F4, D4, C4};
float dur_low[] = {0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.5,1.0};

// Mid stress
int tune_mid[] = {E4, G4, B4, G4, E4, B3, G4, E4};
float dur_mid[] = {0.5,0.5,0.5,0.5,0.5,0.5,0.5,1.0};

// High stress
int tune_high[] = {E5, B4, C5, D5, C5, B4, A4, C5, E5, D5, C5, B4};
float dur_high[] = {0.5,0.25,0.25,0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.5,0.25};

// ---------------- HELPERS ----------------
void playMelody(int* melody, float* duration, int len) {
  for (int i = 0; i < len; i++) {
    if (melody[i] > 0) tone(BUZZER, melody[i]);
    delay(300 * duration[i]);
    noTone(BUZZER);
  }
}

void showText(String s) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB08_tr);
  u8g2.drawStr(0, 12, s.c_str());
  u8g2.sendBuffer();
}

void mqttCallback(char* topic, byte* payload, unsigned int length){
    String msg = "";
    for(int i=0;i<length;i++) msg += (char)payload[i];

    int sep = msg.indexOf(';');
    if(sep != -1){
        String cmd = msg.substring(0, sep);
        String oled = msg.substring(sep+1);

        if(cmd == "PLAY_LOW") playMelody(tune_low, dur_low, sizeof(tune_low)/sizeof(int));
        else if(cmd == "PLAY_MID") playMelody(tune_mid, dur_mid, sizeof(tune_mid)/sizeof(int));
        else if(cmd == "PLAY_HIGH") playMelody(tune_high, dur_high, sizeof(tune_high)/sizeof(int));

        if(oled.startsWith("OLED:")){
            String text = oled.substring(5);
            showText(text);
        }
    } else {
        // juste musique
        if(msg == "PLAY_LOW") playMelody(tune_low, dur_low, sizeof(tune_low)/sizeof(int));
        else if(msg == "PLAY_MID") playMelody(tune_mid, dur_mid, sizeof(tune_mid)/sizeof(int));
        else if(msg == "PLAY_HIGH") playMelody(tune_high, dur_high, sizeof(tune_high)/sizeof(int));
    }
}

// ---------------- WIFI ----------------
void connectWiFi() {
  Serial.print("Connecting to WiFi");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected.");
  
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
}

// ---------------- MAC ADDRESS ----------------
void printMacAddress() {
  byte mac[6];
  WiFi.macAddress(mac);

  for(int i=0;i<6;i++){
    MAC_address += String(mac[i], HEX);
    if(i<5) MAC_address += ":";
    if(mac[i]<16) client_id += "0";
    client_id += String(mac[i], HEX);
  }
  Serial.println(MAC_address);
}

// ---------------- MQTT ----------------
void connectMQTT() {
  while (!mqtt_client.connected()) {
    Serial.print("Connecting to MQTT...");

    if (mqtt_client.connect("ArduinoClient")) {
      Serial.println(" connected!");
      Serial.println(MAC_address);

      mqtt_client.subscribe(topic_cmd);

      mqtt_client.publish(topic_mac, MAC_address.c_str());

    } else {
      Serial.print(" failed, rc=");
      Serial.print(mqtt_client.state());
      Serial.println(" retrying in 5s...");
      delay(5000);
    }
  }
}

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(9600);
  u8g2.begin();

  pinMode(BUZZER, OUTPUT);
  printMacAddress();

  connectWiFi();
  mqtt_client.setServer(mqtt_broker, mqtt_port);
  mqtt_client.setCallback(mqttCallback);
  connectMQTT();
}

// ---------------- LOOP ----------------
unsigned long lastPub = 0;

void loop() {
  if (!mqtt_client.connected()) connectMQTT();
  mqtt_client.loop();

  // Publish GSR every 10 seconds
  if (millis() - lastPub > 10000) {
    int value = analogRead(GSR_PIN);

    String payload = String(value);
    mqtt_client.publish(topic_gsr, payload.c_str());

    Serial.print("GSR sent: ");
    Serial.println(payload);

    lastPub = millis();
  }
}