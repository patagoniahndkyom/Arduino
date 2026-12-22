#include <SoftwareSerial.h>
#include <DFRobotDFPlayerMini.h>

// DFPlayer通信用ピン (RX=10, TX=11)
SoftwareSerial mySoftwareSerial(10, 11);
DFRobotDFPlayerMini myDFPlayer;

// ピン定義
const int BUSY_PIN = 12;
const int TRACK_BTNS[8] = {2, 3, 4, 5, 6, 7, 8, 9}; // 1〜8番目のスイッチ
const int VOL_UP_PIN = A0;
const int VOL_DN_PIN = A1;
const int NEXT_PIN   = A2;
const int PREV_PIN   = A3;

// 74HC595制御ピン
const int CLOCK_PIN = 13; // SH_CP
const int LATCH_PIN = A4; // ST_CP
const int DATA_PIN  = A5; // DS

// 設定値
const int TOTAL_TRACKS = 96; // SDカード内の総曲数（必要に応じて変更）
int currentTrack = 1;        // 現在の曲番号（初期値1）
int currentVol = 25;         // 現在の音量（初期値25）

// カソードコモン7セグ用ビットパターン (0〜9) [dp, g, f, e, d, c, b, a]
const byte digitPatterns[10] = {
  0b00111111, // 0
  0b00000110, // 1
  0b01011011, // 2
  0b01001111, // 3
  0b01100110, // 4
  0b01101101, // 5
  0b01111101, // 6
  0b00000111, // 7
  0b01111111, // 8
  0b01101111  // 9
};

// チャタリング防止＆連続再生誤検知防止用タイマー
unsigned long lastPlayTime = 0;
unsigned long lastBtnTime = 0;
const unsigned long DEBOUNCE_DELAY = 250; // ボタン連続押し防止(ms)

void setup() {
  mySoftwareSerial.begin(9600);
  Serial.begin(115200);

  pinMode(BUSY_PIN, INPUT);
  for (int i = 0; i < 8; i++) {
    pinMode(TRACK_BTNS[i], INPUT_PULLUP);
  }
  pinMode(VOL_UP_PIN, INPUT_PULLUP);
  pinMode(VOL_DN_PIN, INPUT_PULLUP);
  pinMode(NEXT_PIN, INPUT_PULLUP);
  pinMode(PREV_PIN, INPUT_PULLUP);

  pinMode(CLOCK_PIN, OUTPUT);
  pinMode(LATCH_PIN, OUTPUT);
  pinMode(DATA_PIN, OUTPUT);

  updateDisplay(currentTrack);

  if (!myDFPlayer.begin(mySoftwareSerial)) {
    Serial.println(F("DFPlayerの初期化に失敗しました。配線を再確認してください。"));
    while (true);
  }

  myDFPlayer.volume(currentVol); // 初期ボリューム25に設定
  delay(100);
  playTrack(currentTrack);       // 1番目の曲を自動再生
}

void loop() {
  unsigned long now = millis();

  // 1. 曲選択スイッチ（1〜8番目）のチェック
  for (int i = 0; i < 8; i++) {
    if (digitalRead(TRACK_BTNS[i]) == LOW && (now - lastBtnTime > DEBOUNCE_DELAY)) {
      lastBtnTime = now;
      // n番目(i+1)を押すと (n-1)*12 + 1 番目を計算
      int targetTrack = i * 12 + 1;
      if (targetTrack <= TOTAL_TRACKS) {
        playTrack(targetTrack);
      }
      return;
    }
  }

  // 2. 音量アップ（＋）
  if (digitalRead(VOL_UP_PIN) == LOW && (now - lastBtnTime > DEBOUNCE_DELAY)) {
    lastBtnTime = now;
    if (currentVol < 30) {
      currentVol++;
      myDFPlayer.volume(currentVol);
    }
  }

  // 3. 音量ダウン（－）
  if (digitalRead(VOL_DN_PIN) == LOW && (now - lastBtnTime > DEBOUNCE_DELAY)) {
    lastBtnTime = now;
    if (currentVol > 0) {
      currentVol--;
      myDFPlayer.volume(currentVol);
    }
  }

  // 4. 次の曲（Next）
  if (digitalRead(NEXT_PIN) == LOW && (now - lastBtnTime > DEBOUNCE_DELAY)) {
    lastBtnTime = now;
    nextTrack();
  }

  // 5. 前の曲（Prev）
  if (digitalRead(PREV_PIN) == LOW && (now - lastBtnTime > DEBOUNCE_DELAY)) {
    lastBtnTime = now;
    prevTrack();
  }

  // 6. 操作なし時の自動連続再生（BUSYピンがHIGHになったら曲終了と判断）
  // 再生開始直後はBUSYピンが安定するまで1.5秒待つ
  if (now - lastPlayTime > 1500) {
    if (digitalRead(BUSY_PIN) == HIGH) {
      nextTrack();
    }
  }
}

// 指定した曲番号を再生し、7セグLEDを更新する関数
void playTrack(int trackNum) {
  currentTrack = trackNum;
  myDFPlayer.play(currentTrack);
  updateDisplay(currentTrack);
  lastPlayTime = millis();
}

// 次の曲へ進む関数（最後までいったら1曲目に戻る）
void nextTrack() {
  int next = currentTrack + 1;
  if (next > TOTAL_TRACKS) {
    next = 1;
  }
  playTrack(next);
}

// 前の曲へ戻る関数（1曲目のときは最後の曲へ）
void prevTrack() {
  int prev = currentTrack - 1;
  if (prev < 1) {
    prev = TOTAL_TRACKS;
  }
  playTrack(prev);
}

// 74HC595経由で2桁の7セグLEDに数字を表示する関数
void updateDisplay(int num) {
  int displayNum = num % 100; // 0〜99に収める
  int tens = displayNum / 10; // 10の位
  int ones = displayNum % 10; // 1の位

  digitalWrite(LATCH_PIN, LOW);
  // 2個目（10の位）のデータを先に送り出し、押し出す形で1個目（1の位）を送る
  shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, digitPatterns[tens]);
  shiftOut(DATA_PIN, CLOCK_PIN, MSBFIRST, digitPatterns[ones]);
  digitalWrite(LATCH_PIN, HIGH);
}
