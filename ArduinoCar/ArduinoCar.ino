#include <WiFiS3.h>
#include <UnoR4WiFi_WebServer.h>
#include "secrets.h"
#include "Arduino_LED_Matrix.h"
#include "sensorManager.h"

// Prototypes
void connectWifi();
void webSocketEvent(WebSocket &, const WebSocket::DataType, const char *, uint16_t);
void moveForward(int);
void handleCommand(WebSocket &, const String &);

constexpr uint16_t WS_PORT = 81;
WebSocketServer wss{WS_PORT};

// --- Motor Pins ---
#define EN1 5
#define IN1 7
#define IN2 8
#define EN2 6
#define IN3 9
#define IN4 10

// --- Fail-Safe & Debug Variables ---
unsigned long lastCommandTime = 0;
const unsigned long TIMEOUT_MS = 500;
bool isMoving = false;
bool wasConnected = false; // Keeps track of connection state to stop spam

// --- Matrix ---
ArduinoLEDMatrix matrix;

// Getting wifi
const uint32_t wifiAnimation[][4] = {
  { 0x0,        0x0,        0x40,       100 },
  { 0x0,        0xe01,      0x10000000, 100 },
  { 0x3f,       0x84040000, 0x0,        100 },
  { 0x7fc80200, 0x0,        0x0,        100 }
};

// Has wifi
const uint32_t hasWifi[] = {
  0x7fc8023f, 0x84040e01, 0x10000040,
};

// Directions
const uint32_t forward[] = { 0x7e04004, 0x780400, 0x40040040 };
const uint32_t left[] = { 0x4004004, 0x400400, 0x4004007e };
const uint32_t backwards[] = { 0x7c04204, 0x207c0420, 0x4204207c };
const uint32_t right[] = { 0x7c04204, 0x207c0700, 0x48044042 };
const uint32_t stop[] = { 0xe011010, 0xe00100, 0x101100e0 };

IPAddress ip(192, 168, 1, 140);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);
IPAddress dns(192, 168, 1, 1);

void setup() {
  Serial.begin(9600);
  matrix.begin();

  connectWifi();

  wss.onConnection([](WebSocket &ws) {
    Serial.println("New WebSocket connection");

    ws.onMessage(webSocketEvent);

    const char welcome[] = "Connected to Arduino!";
    ws.send(WebSocket::DataType::TEXT, welcome, strlen(welcome));
  });

  wss.begin();

  pinMode(EN1, OUTPUT); pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(EN2, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  stopMotors();
}

void loop() {
  wss.listen();

  if (isMoving && (millis() - lastCommandTime > TIMEOUT_MS)) {
    stopMotors();
    isMoving = false;
    Serial.println("⚠️ Fail-safe triggered: stopping motors.");
  }

  float d = SensorManager::readDistanceCm();
  if (d < 0) Serial.println("Out of range");
  else {
    Serial.print(d, 1);
    Serial.println(" cm");
  }

  if (WiFi.status() != WL_CONNECTED) {
    connectWifi();
  }

  delay(10);
}

void connectWifi() {
  matrix.loadSequence(wifiAnimation);
  matrix.play(true);

  WiFi.config(ip, dns, gateway, subnet);
  Serial.print("Connecting to ");
  Serial.println(WIFI_SSID);

  while (WiFi.begin(WIFI_SSID, WIFI_PASS) != WL_CONNECTED) {
    Serial.println("Retrying...");
    delay(5000);
  }

  // Since we can connect to the WIFI before we get assigned an IP, we wait until we
  while (WiFi.localIP() == IPAddress(0, 0, 0, 0)) {
    Serial.println("Waiting for DHCP response");
    delay(500);
  }

  Serial.println("Connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
  matrix.loadFrame(hasWifi);
}

// --- WebSocket Event Handler ---
void webSocketEvent(WebSocket &ws, const WebSocket::DataType dataType, const char *message, uint16_t length) {
  switch (dataType) {
    case WebSocket::DataType::TEXT:{
      // Copy using the length, since the buffer may not be null-terminated
      String msg;
      msg.reserve(length);
      for (uint16_t i = 0; i < length; i++) msg += message[i];
      msg.trim();

      Serial.print("Text: ");
      Serial.println(msg);

      handleCommand(ws, msg);
      break;
    }
    case WebSocket::DataType::BINARY: {
      Serial.print("Binary message, ");
      Serial.print(length);
      Serial.println(" bytes (ignored)");
      break;
    }
    default:
      Serial.println("Unknown WebSocket data type");
      break;
  }
}

// --- Command parsing (adjust the strings to whatever your client sends) ---
void handleCommand(WebSocket &ws, const String &cmd) {
  const int SPEED = 255; // 0-255
  switch (cmd[0]) {
    case 'F':
      matrix.loadFrame(forward);
      moveForward(SPEED);
      break;
    case 'B':
      matrix.loadFrame(backwards);
      moveBackward(SPEED);
      break;
    case 'L':
      matrix.loadFrame(left);
      turnLeft(SPEED);
      break;
    case 'R':
      matrix.loadFrame(right);
      turnRight(SPEED);
      break;
    case 'S':
      matrix.loadFrame(stop);
      stopMotors();
      isMoving = false;
      return;
    default:
      Serial.println("Unknown command");
      return;
  }

  // Refresh the fail-safe timer so loop() doesn't stop the motors
  lastCommandTime = millis();
  isMoving = true;
}

// --- Motor Functions ---
void moveForward(int speed) {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW); analogWrite(EN1, speed);
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH); analogWrite(EN2, speed);
}

void moveBackward(int speed) {
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH); analogWrite(EN1, speed);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW); analogWrite(EN2, speed);
}

void turnLeft(int speed) {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW); analogWrite(EN1, speed);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW); analogWrite(EN2, speed);
}

void turnRight(int speed) {
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH); analogWrite(EN1, speed);
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH); analogWrite(EN2, speed);
}

void stopMotors() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
  analogWrite(EN1, 0); analogWrite(EN2, 0);
}