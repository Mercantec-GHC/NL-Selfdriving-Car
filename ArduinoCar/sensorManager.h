#pragma once

const int TRIG_PIN = 0; // Should be a green wire
const int ECHO_PIN = 1; // Should be a blue wire
const float SPEED_OF_SOUND_CM_PR_US = 0.0343f;

namespace SensorManager {

inline void start() {
  pinMode(TRIG_PIN, OUTPUT);   // Arduino drives this pin
  pinMode(ECHO_PIN, INPUT);    // Sensor drives this pin
  digitalWrite(TRIG_PIN, LOW); // Start in a known idle state
}

inline float readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 30000UL);
  if (duration == 0) return -1;
  // The sensor actually measures the distance from the sensor to the object and then back again from the object to the sensor.
  // So to get just the distance from the object to the sensor, we divide by 2.
  return duration * SPEED_OF_SOUND_CM_PR_US / 2.0f;
}

}