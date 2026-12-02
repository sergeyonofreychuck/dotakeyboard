#include <Arduino.h>

void setup() {
  Serial.begin(115200);
  pinMode(2, OUTPUT);  // встроенный синий светодиод D2
}

void loop() {
  digitalWrite(2, !digitalRead(2));
  Serial.printf("LED %s\n", digitalRead(2) ? "ON" : "OFF");
  delay(500);
}