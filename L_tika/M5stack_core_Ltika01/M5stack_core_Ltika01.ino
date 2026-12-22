#include <M5Stack.h>

const int ledPin = 22;

void setup() {
  M5.begin();
  
  pinMode(ledPin, OUTPUT);
}

void loop() {
  digitalWrite(ledPin, HIGH);
  delay(500);
  
  digitalWrite(ledPin, LOW);
  delay(500);
}
