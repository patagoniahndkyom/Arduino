#include <SoftwareSerial.h>
#include <DFRobotDFPlayerMini.h>

// DFPlayer Mini ピン定義
const int PIN_DF_RX   = 10; // DFPlayerのTXへ接続
const int PIN_DF_TX   = 11; // 1kΩ抵抗経由でDFPlayerのRXへ接続
const int PIN_DF_BUSY = 12; // DFPlayerのBUSYへ接続

// 74HC595 ピン定義（ご指定の配線）
const int PIN_74HC_CLOCK = 13; // SH_CP (11番ピン)
const int PIN_74HC_LATCH = A4; // ST_CP (12番ピン)
const int PIN_74HC_DATA  = A5; // DS    (14番ピン)

// 12個のスイッチピン定義
// [0〜7]: D2〜D9 (曲選択1〜8)
//: A0 (音量+), [9]: A1 (音量-), [10]: A2 (次の曲), [11]: A3 (前の曲)
const int BTN_PINS[12] = {2, 3, 4, 5, 6, 7, 8, 9, A0, A1, A2, A3};

// 設定値
const int TOTAL_TRACKS = 96; // 総曲数 (8スイッチ × 12曲)
const int INIT_VOLUME  = 25; // 初期ボリューム (0〜30)

SoftwareSerial mySoftwareSerial(PIN_DF_RX, PIN_DF_TX);
DFRobotDFPlayerMini myDFPlayer;

int currentTrack = 1;
int currentVolume = INIT_VOLUME;
bool isPlaying = false;
unsigned long trackStartTime = 0;
unsigned long lastBtnTime = 0;

// 7セグメント点灯パターン（カソードコモン: 0〜9）
// 74HC595のビット対応: Q7(DP), Q6(g), Q5(f), Q4(e), Q3(d), Q2(c), Q1(b), Q0(a)
const byte segDigits[10] = {
  0b00111111, // 0: a,b,c,d,e,f
  0b00000110, // 1: b,c
  0b01011011, // 2: a,b,d,e,g
  0b01001111, // 3: a,b,c,d,g
  0b01100110, // 4: b,c,f,g
  0b01101101, // 5: a,c,d,f,g
  0b01111101, // 6: a,c,d,e,f,g
  0b00000111, // 7: a,b,c
  0b01111111, // 8: a,b,c,d,e,f,g
  0b01101111  // 9: a,b,c,d,f,g
};

void setup() {
  pinMode(PIN_DF_BUSY, INPUT);
  pinMode(PIN_74HC_DATA, OUTPUT);
  pinMode(PIN_74HC_LATCH, OUTPUT);
  pinMode(PIN_74HC_CLOCK, OUTPUT);

  for (int i = 0; i < 12; i++) {
    pinMode(BTN_PINS[i], INPUT_PULLUP); // 内蔵プルアップ有効
  }

  mySoftwareSerial.begin(9600);
  Serial.begin(115200);

  // ランダムの種を初期化
  randomSeed(analogRead(A0) + analogRead(A5) + micros());

  if (!myDFPlayer.begin(mySoftwareSerial)) {
    Serial.println(F("DFPlayer初期化エラー"));
    displayError(); // エラー時は7セグに「EE」を表示して停止
    while (true);
  }

  delay(200);
  myDFPlayer.volume(currentVolume);

  // 初期曲番をランダムで決定して再生 (1 〜 TOTAL_TRACKS)
  currentTrack = random(1, TOTAL_TRACKS + 1);
  playTrack(currentTrack);
}

void loop() {
  // 1. スイッチ入力の確認（チャタリング防止: 250ms間隔）
  if (millis() - lastBtnTime > 250) {
    for (int i = 0; i < 12; i++) {
      if (digitalRead(BTN_PINS[i]) == LOW) {
        handleButton(i + 1);
        lastBtnTime = millis();
        break;
      }
    }
  }

  // 2. 曲の終了判定と自動連続再生
  // 再生開始から1.5秒以上経過し、BUSYピンがHIGH(停止)になったら次の曲へ
  if (isPlaying && (millis() - trackStartTime > 1500)) {
    if (digitalRead(PIN_DF_BUSY) == HIGH) {
      currentTrack++;
      if (currentTrack > TOTAL_TRACKS) {
        currentTrack = 1; // 最後まで再生したら1曲目へ戻る
      }
      playTrack(currentTrack);
    }
  }
}

// 指定した曲番を再生し、7セグ表示を更新する関数
void playTrack(int trackNum) {
  myDFPlayer.playMp3Folder(trackNum);
  update7Seg(trackNum);
  isPlaying = true;
  trackStartTime = millis();

  Serial.print(F("再生中: "));
  Serial.println(trackNum);
}

// ボタン番号に応じた処理
void handleButton(int btn) {
  if (btn >= 1 && btn <= 8) {
    // 1〜8番目のスイッチ: (n-1)*12 + 1 番目の曲を即座に再生
    currentTrack = (btn - 1) * 12 + 1;
    playTrack(currentTrack);
  } 
  else if (btn == 9) { // A0: 音量アップ
    if (currentVolume < 30) {
      currentVolume++;
      myDFPlayer.volume(currentVolume);
      Serial.print(F("音量: "));
      Serial.println(currentVolume);
    }
  } 
  else if (btn == 10) { // A1: 音量ダウン
    if (currentVolume > 0) {
      currentVolume--;
      myDFPlayer.volume(currentVolume);
      Serial.print(F("音量: "));
      Serial.println(currentVolume);
    }
  } 
  else if (btn == 11) { // A2: 次の曲
    currentTrack++;
    if (currentTrack > TOTAL_TRACKS) currentTrack = 1;
    playTrack(currentTrack);
  } 
  else if (btn == 12) { // A3: 前の曲
    currentTrack--;
    if (currentTrack < 1) currentTrack = TOTAL_TRACKS;
    playTrack(currentTrack);
  }
}

// 74HC595×2個（カスケード接続）へ2桁の数字を送信してスタティック点灯
void update7Seg(int number) {
  int tens = (number / 10) % 10; // 10の位
  int ones = number % 10;        // 1の位

  digitalWrite(PIN_74HC_LATCH, LOW);
  // 奥側（2個目：10の位）のデータを先に送信
  shiftOut(PIN_74HC_DATA, PIN_74HC_CLOCK, MSBFIRST, segDigits[tens]);
  // 手前側（1個目：1の位）のデータを後に送信
  shiftOut(PIN_74HC_DATA, PIN_74HC_CLOCK, MSBFIRST, segDigits[ones]);
  digitalWrite(PIN_74HC_LATCH, HIGH);
}

// DFPlayerエラー時に「EE」を表示
void displayError() {
  byte segE = 0b01111001; // E: a,d,e,f,g
  digitalWrite(PIN_74HC_LATCH, LOW);
  shiftOut(PIN_74HC_DATA, PIN_74HC_CLOCK, MSBFIRST, segE);
  shiftOut(PIN_74HC_DATA, PIN_74HC_CLOCK, MSBFIRST, segE);
  digitalWrite(PIN_74HC_LATCH, HIGH);
}
