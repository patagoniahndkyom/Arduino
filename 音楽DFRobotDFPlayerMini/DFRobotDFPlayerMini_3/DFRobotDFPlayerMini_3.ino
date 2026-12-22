#include "Arduino.h"
#include <SoftwareSerial.h> // ソフトウェアシリアルのライブラリ
#include "DFRobotDFPlayerMini.h"

// Arduinoの10番ピンをRX、11番ピンをTXに設定
SoftwareSerial mySerial(10, 11); 
DFRobotDFPlayerMini myDFPlayer;

void setup() {
  Serial.begin(9600); // シリアルモニタ用
  mySerial.begin(9600); // DFPlayerとの通信用
  
  Serial.println("初期化開始");

  if (!myDFPlayer.begin(mySerial,true, true)) {
    Serial.println("❌通信エラー");
    while(true);
  }
  
  Serial.println("✅通信成功");
  
  Serial.println("⏳ SDカードの準備を1秒待ちます...");
  delay(1000); 

  Serial.println("❓ SDカード内のファイル数を問い合わせ中...");
  int fileCount = myDFPlayer.readFileCounts(); // SDカードの曲数を取得
  
  if (fileCount == -1) {
    Serial.println("❌ エラー:ファイル数を取得できませんでした（タイムアウト等）");
  } else if (fileCount == 0) {
    Serial.println("❌ エラー:SDカードは認識しましたが、曲が「0曲」です。");
  } else {
    Serial.print("🎉 成功！ SDカード内に ");
    Serial.print(fileCount);
    Serial.println(" 曲見つかりました！");
    
    // 曲が見つかったので再生してみる
    myDFPlayer.volume(30);
    delay(1000);

    myDFPlayer.play(3);
    Serial.println("▶️ 1曲目の再生を開始しました！");
    delay(1000);

    myDFPlayer.play(4);
    Serial.println("▶️ 2曲目の再生を開始しました！");
    delay(1000);
  }
}

void loop() {
  // 状態表示
  if (myDFPlayer.available()) {
    uint8_t type = myDFPlayer.readType();
    int value = myDFPlayer.read();
    
    if (type == DFPlayerError) {
      Serial.print("⚠️ エラー発生: ");
      switch (value) {
        case Busy: Serial.println("処理中"); break;
        case FileIndexOut: Serial.println("ファイルが見つからない"); break;
        default: Serial.println("その他のエラー"); break;
      }
    } else if (type == DFPlayerPlayFinished) {
      Serial.println("⏹️ 再生が終了しました。");
    }
  }
}