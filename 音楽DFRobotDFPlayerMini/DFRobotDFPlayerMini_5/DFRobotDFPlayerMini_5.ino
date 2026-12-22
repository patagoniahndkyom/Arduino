#include <SoftwareSerial.h>
#include <DFRobotDFPlayerMini.h>

// DFPlayerとの通信ピン設定 (Arduino RX=10, TX=11)
SoftwareSerial mySoftwareSerial(10, 11);
DFRobotDFPlayerMini myDFPlayer;

// 8個のタクトスイッチを接続するピン (D2〜D9)
const int buttonPins[8] = {2, 3, 4, 5, 6, 7, 8, 9};

// 前回のボタン状態を記憶する配列（INPUT_PULLUPなので初期値はHIGH）
int lastButtonState[8] = {HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH, HIGH};

void setup() {
  // スイッチ用ピンの初期化（内部プルアップ有効）
  for (int i = 0; i < 8; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
  }

  mySoftwareSerial.begin(9600);
  Serial.begin(115200);

  // DFPlayerの初期化
  if (!myDFPlayer.begin(mySoftwareSerial)) {
    Serial.println(F("DFPlayerの初期化に失敗しました。配線やSDカードを確認してください。"));
    while (true); // 停止
  }

  // 音量設定 (0〜30)
  myDFPlayer.volume(20);
  Serial.println(F("準備完了"));
}

void loop() {
  for (int i = 0; i < 8; i++) {
    int currentState = digitalRead(buttonPins[i]);

    // ボタンが「押されていない(HIGH)」から「押された(LOW)」に変わった瞬間を検知
    if (lastButtonState[i] == HIGH && currentState == LOW) {
      int trackNumber = i + 1; // 配列は0始まりなので +1 して1〜8番にする
      
      // 再生中でも即座に指定の曲へ切り替えて再生
      myDFPlayer.playMp3Folder(trackNumber);
      
      Serial.print(F("再生開始: "));
      Serial.println(trackNumber);

      // チャタリング（スイッチの微細なバウンドによる誤作動）防止
      delay(50);
    }

    // 現在の状態を保存
    lastButtonState[i] = currentState;
  }
}
