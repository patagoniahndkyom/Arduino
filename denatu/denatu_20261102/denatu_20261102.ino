const int ledPin = 12; // LEDを接続するGPIO番号（例: 12番）

void setup() {
  pinMode(ledPin, OUTPUT); // ピンを出力モードに設定
}

void loop() {
  digitalWrite(ledPin, HIGH); // LEDを点灯（HIGH）
  delay(1000);                // 1秒（1000ms）待機
  digitalWrite(ledPin, LOW);  // LEDを消灯（LOW）
  delay(1000);                // 1秒（1000ms）待機
}