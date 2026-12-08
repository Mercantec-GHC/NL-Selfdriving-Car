#include <WiFiS3.h>
#include <ArduinoHttpClient.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include "secrets.h"
#include "Arduino_LED_Matrix.h"
#include "sensorManager.h"

// Prototypes
void connectWifi();
void moveForward(int);
void handleCommand(const String &cmd);
void turnDegrees(bool, float);
void calibrateGyro();

// Websocket
WiFiSSLClient wifiClient;

char serverAddress[] = "ws-formula.mercantec.tech";
const int serverPort = 443;
char endpoint[] = "/";

WebSocketClient wsClient(wifiClient, serverAddress, serverPort);

// --- Motor Pins ---
#define EN1 5
#define IN1 7
#define IN2 8
#define EN2 6
#define IN3 9
#define IN4 10

int motorSpeed = 128; // Default speed 50%

// --- Gyro ---
Adafruit_MPU6050 mpu;
bool mpuOk = false;
float gyroBiasZ = 0;

// --- Turn tuning (adjust these while testing) ---
const float YAW_SIGN        = 1.0;   // flip to -1.0 if the sensor's Z points down
const int   TURN_MAX_SPEED  = 200;   // PWM during the fast part of the turn
const int   TURN_MIN_SPEED  = 90;    // lowest PWM that still moves the car
const float TURN_COAST_DEG  = 4.0;   // stop this many degrees early (car coasts)
const unsigned long TURN_TIMEOUT_MS = 4000;

// --- Fail-Safe & Debug Variables ---
unsigned long lastCommandTime = 0;
const unsigned long TIMEOUT_MS = 500;
bool isMoving = false;
bool wasConnected = false; // Keeps track of connection state to stop spam
bool announcedOnline = false;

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
  SensorManager::start();

  connectWifi();

  wsClient.begin(endpoint);
  Serial.println("Connecting to Node.js WebSocket server...");

  pinMode(EN1, OUTPUT); pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(EN2, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  stopMotors();

  // Gyro (I2C on SDA/SCL)
  Wire.begin();
  if (mpu.begin()) {
	mpuOk = true;
	mpu.setGyroRange(MPU6050_RANGE_500_DEG);
	mpu.setFilterBandwidth(MPU6050_BAND_44_HZ);
	delay(500);
	calibrateGyro();   // keep the car still during power-up
	Serial.println("MPU6050 ready");
  } else {
	Serial.println("MPU6050 NOT found - check wiring. Turn commands disabled.");
  }
}

void loop() {
  if (!wsClient.connected()) {
    announcedOnline = false;

    Serial.println("Connecting to Node.js server...");
    wsClient.begin(endpoint);
    delay(1000);
    return;
  }

  if (!announcedOnline) {
    wsClient.beginMessage(TYPE_TEXT);
    wsClient.print("__client:arduino");
    wsClient.endMessage();

    announcedOnline = true;
  }

  int messageSize = wsClient.parseMessage();

  if (messageSize > 0) {
    String command = wsClient.readString();
    command.trim();

    Serial.print("Received from Node.js: ");
    Serial.println(command);

    handleCommand(command);
  }

  if (isMoving && (millis() - lastCommandTime > TIMEOUT_MS)) {
	stopMotors();
	isMoving = false;
	Serial.println("⚠️ Fail-safe triggered: stopping motors.");
  }

  // float d = SensorManager::readDistanceCm();

  // if (millis() % 250 < 10) {
  //   Serial.print(d, 1);
  //   Serial.println(" cm");
  // }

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
// void webSocketEvent(WebSocket &ws, const WebSocket::DataType dataType, const char *message, uint16_t length) {
//   switch (dataType) {
// 	case WebSocket::DataType::TEXT:{
// 	  // Copy using the length, since the buffer may not be null-terminated
// 	  String msg;
// 	  msg.reserve(length);
// 	  for (uint16_t i = 0; i < length; i++) msg += message[i];
// 	  msg.trim();

// 	  Serial.print("Text: ");
// 	  Serial.println(msg);

// 	  handleCommand(ws, msg);
// 	  break;
// 	}
// 	case WebSocket::DataType::BINARY: {
// 	  Serial.print("Binary message, ");
// 	  Serial.print(length);
// 	  Serial.println(" bytes (ignored)");
// 	  break;
// 	}
// 	default:
// 	  Serial.println("Unknown WebSocket data type");
// 	  break;
//   }
// }

// --- Command parsing (adjust the strings to whatever your client sends) ---
void handleCommand(const String &cmd) {
  if (cmd.length() == 0) return;

	// Ignore messages from Node.js
	if (cmd == "Welcome to the WebSocket server!" ||
			cmd.startsWith("Url =")) {
		return;
	}

  if (cmd.startsWith("V:")) {
	motorSpeed = constrain(cmd.substring(2).toInt(), 0, 255);

	Serial.print("Motor speed set to: ");
	Serial.println(motorSpeed);

	return;
  }

	// --- New: gyro-controlled turns ---
  if (cmd == "TL") { turnDegrees(true, 90.0);  return; }
  if (cmd == "TR") { turnDegrees(false, 90.0); return; }
  if (cmd == "C")  {
	stopMotors();
	isMoving = false;
	calibrateGyro();
	const char ok[] = "Gyro calibrated";
	// ws.send(WebSocket::DataType::TEXT, ok, strlen(ok));
	return;
  }

  switch (cmd[0]) {
	case 'F':
	  moveForward(motorSpeed);
    matrix.loadFrame(forward);
	  break;
	case 'B':
	  moveBackward(motorSpeed);
    matrix.loadFrame(backwards);
	  break;
	case 'L':
	  turnLeft(motorSpeed);
    matrix.loadFrame(left);
	  break;
	case 'R':
	  turnRight(motorSpeed);
    matrix.loadFrame(right);
	  break;
	case 'S':
	  stopMotors();
    matrix.loadFrame(stop);
	  isMoving = false;
	  return;
	default:
	  Serial.println("Unknown command");
	  return;
  }

  lastCommandTime = millis();
  isMoving = true;
}

// --- Gyro helpers ---
void calibrateGyro() {
  if (!mpuOk) {
	Serial.println("mpu not set");
	return;
  }
  const int N = 500;
  float sum = 0;
  for (int i = 0; i < N; i++) {
	sensors_event_t a, g, t;
	mpu.getEvent(&a, &g, &t);
	sum += g.gyro.z;
	delay(3);
  }
  gyroBiasZ = sum / N;
  Serial.println("Gyro calibrated");
}

// Turns the car by 'target' degrees. leftTurn=true -> left, false -> right.
// Blocking: takes ~1-2 s, commands arriving meanwhile are handled afterwards.
void turnDegrees(bool leftTurn, float target) {
  if (!mpuOk) {
	const char err[] = "Turn failed: no gyro";
	// ws.send(WebSocket::DataType::TEXT, err, strlen(err));
	return;
  }

  float yaw = 0;            // degrees, positive = counterclockwise (left)
  float progress = 0;       // degrees turned in the requested direction
  bool aborted = false;
  unsigned long last = micros();
  unsigned long start = millis();

  while (progress < target - TURN_COAST_DEG && millis() - start < TURN_TIMEOUT_MS) {
	sensors_event_t a, g, t;
	mpu.getEvent(&a, &g, &t);

	unsigned long now = micros();
	float dt = (now - last) / 1e6;
	last = now;

	float rate = (g.gyro.z - gyroBiasZ) * 180.0 / PI * YAW_SIGN;  // deg/s
	yaw += rate * dt;
	progress = leftTurn ? yaw : -yaw;

	// Wrong direction safeguard (e.g. YAW_SIGN or motor wiring is flipped)
	if (millis() - start > 500 && progress < -20) {
	  aborted = true;
	  break;
	}

	// Fast at first, slower as we near the target
	float remaining = target - progress;
	int speed = constrain((int)(TURN_MIN_SPEED + remaining * 2.0), TURN_MIN_SPEED, TURN_MAX_SPEED);

	if (leftTurn) turnLeft(speed);
	else          turnRight(speed);
  }

  stopMotors();
  isMoving = false;
  lastCommandTime = millis();

  char buf[64];
  if (aborted) {
	snprintf(buf, sizeof(buf), "Turn aborted: wrong direction");
  } else {
	delay(150);  // let the car settle, then report the final angle
	snprintf(buf, sizeof(buf), "Turn done: %d deg", (int)progress);
  }
  Serial.println(buf);
  // ws.send(WebSocket::DataType::TEXT, buf, strlen(buf));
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
