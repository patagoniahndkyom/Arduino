#include <SoftwareSerial.h>
#include <DFRobotDFPlayerMini.h>

// DFPlayerとの通信ピン設定 (RX=10, TX=11)
SoftwareSerial mySoftwareSerial(10, 11);
DFRobotDFPlayerMini myDFPlayer;

// 10個の曲選択スイッチのピン配列 (n=1〜10)
const int trackBtns[10] = {2, 3, 4, 5, 6, 7, 8, 9, 12, 13};

// 機能スイッチのピン設定
const int btnVolUp   = A0; // 音量アップ
const int btnVolDown = A1; // 音量ダウン
const int btnNext    = A2; // 次の曲
const int btnPrev    = A3; // 前の曲

int currentVolume = 25; // 初期ボリュームは25 (0〜30)

void setup() {
  mySoftwareSerial.begin(9600);
  Serial.begin(115200);

  // 全スイッチを内蔵プルアップ入力に設定
  for (int i = 0; i < 10; i++) {
    pinMode(trackBtns[i], INPUT_PULLUP);
  }
  pinMode(btnVolUp, INPUT_PULLUP);
  pinMode(btnVolDown, INPUT_PULLUP);
  pinMode(btnNext, INPUT_PULLUP);
  pinMode(btnPrev, INPUT_PULLUP);

  // DFPlayerの初期化
  if (!myDFPlayer.begin(mySoftwareSerial)) {
    Serial.println(F("DFPlayerの初期化に失敗しました。配線やSDカードを確認してください。"));
    while (true);
  }

  myDFPlayer.volume(currentVolume); // 初期音量25をセット
  delay(200);
  
  // 初期曲番：1番目を自動再生
  myDFPlayer.play(1);
}

void loop() {
  // 1. 10個の曲選択スイッチの監視
  for (int i = 0; i < 10; i++) {
    if (digitalRead(trackBtns[i]) == LOW) {
      int n = i + 1;                   // スイッチ番号 (1〜10)
      int targetTrack = (n - 1) * 10 + 1; // 計算式: (n-1)*10+1
      
      myDFPlayer.play(targetTrack);    // 即座に切り替えて再生
      delay(300);                      // チャタリング（二重押し）防止
    }
  }

  // 2. 音量アップスイッチ
  if (digitalRead(btnVolUp) == LOW) {
    if (currentVolume < 30) {
      currentVolume++;
      myDFPlayer.volume(currentVolume);
    }
    delay(200);
  }

  // 3. 音量ダウンスイッチ
  if (digitalRead(btnVolDown) == LOW) {
    if (currentVolume > 0) {
      currentVolume--;
      myDFPlayer.volume(currentVolume);
    }
    delay(200);
  }

  // 4. 次の曲スイッチ
  if (digitalRead(btnNext) == LOW) {
    myDFPlayer.next();
    delay(300);
  }

  // 5. 前の曲スイッチ
  if (digitalRead(btnPrev) == LOW) {
    myDFPlayer.previous();
    delay(300);
  }

  // 6. 操作なしの場合：曲の終了を検知して順番通り自動再生
  if (myDFPlayer.available()) {
    if (myDFPlayer.readType() == DFPlayerPlayFinished) {
      myDFPlayer.next(); // 次の番号の曲を再生
    }
  }
}
