#include <SoftwareSerial.h>
#include <DFRobotDFPlayerMini.h>

// DFPlayer通信用ピン (RX: D10, TX: D11)
SoftwareSerial mySoftwareSerial(10, 11);
DFRobotDFPlayerMini myDFPlayer;

// ピン定義
const int BUSY_PIN = 12;                     // 再生状態監視ピン (LOW:再生中, HIGH:停止)
const int SW_PINS[8] = {2, 3, 4, 5, 6, 7, 8, 9}; // スイッチ1〜8のピン

// 状態管理用変数
bool lastSwState[8];                         // 前回のスイッチ状態（チャタリング・長押し防止）
unsigned long lastPlayTime = 0;              // 再生開始直後の誤検知防止タイマー
const unsigned long IGNORE_BUSY_MS = 300;    // 再生開始からBUSYピンがLOWになるまでの待機時間

void setup() {
  mySoftwareSerial.begin(9600);
  Serial.begin(115200);

  // スイッチピンの初期化（内蔵プルアップ有効：押すとLOW）
  for (int i = 0; i < 8; i++) {
    pinMode(SW_PINS[i], INPUT_PULLUP);
    lastSwState[i] = HIGH;
  }
  pinMode(BUSY_PIN, INPUT);

  // DFPlayerの初期化
  if (!myDFPlayer.begin(mySoftwareSerial)) {
    Serial.println(F("DFPlayerの初期化に失敗しました。配線とSDカードを確認してください。"));
    while (true); // 停止
  }

  myDFPlayer.volume(25);  // 音量設定 (0〜30)
  
  // 起動時に1曲目を自動再生する場合（不要なら以下の2行を削除）
  myDFPlayer.play(1);
  lastPlayTime = millis();
}

void loop() {
  // 1. 8個のタクトスイッチの監視（即座に曲を切り替える処理）
  for (int i = 0; i < 8; i++) {
    bool currentSwState = digitalRead(SW_PINS[i]);

    // スイッチが「押されていない(HIGH)」から「押された(LOW)」瞬間にのみ反応
    if (lastSwState[i] == HIGH && currentSwState == LOW) {
      int n = i + 1;                      // 1〜8番目のスイッチ番号
      int targetTrack = (n - 1) * 10 + 1; // 計算式: (n-1)*10+1

      Serial.print(F("Switch "));
      Serial.print(n);
      Serial.print(F(" pressed -> Play Track: "));
      Serial.println(targetTrack);

      myDFPlayer.play(targetTrack);       // 即座に指定曲を再生開始
      lastPlayTime = millis();            // 再生開始時刻を記録
      delay(20);                          // 簡易チャタリング対策
    }
    lastSwState[i] = currentSwState;
  }

  // 2. 操作なし時の連続再生処理（曲の終わりを検知して次の曲へ）
  // 再生命令を出してから300ms以上経過している場合のみBUSYピンを判定する
  if (millis() - lastPlayTime > IGNORE_BUSY_MS) {
    // BUSYピンがHIGH（曲の再生が完了した）になったら次の曲を再生
    if (digitalRead(BUSY_PIN) == HIGH) {
      Serial.println(F("Track finished -> Playing next track"));
      myDFPlayer.next();
      lastPlayTime = millis(); // 次の曲が立ち上がるまで再度300ms待機
    }
  }
}
