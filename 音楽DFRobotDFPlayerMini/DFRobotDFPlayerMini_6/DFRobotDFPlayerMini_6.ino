#include "SoftwareSerial.h"
#include "DFRobotDFPlayerMini.h"

// ソフトウェアシリアルの設定 (RX=10, TX=11)
SoftwareSerial mySoftwareSerial(10, 11);
DFRobotDFPlayerMini myDFPlayer;

// ピン定義
const int trackBtns[6] = {2, 3, 4, 5, 6, 7}; // 曲選択スイッチ1〜6
const int btnVolUp = 8;                      // 音量アップスイッチ
const int btnVolDown = 9;                    // 音量ダウンスイッチ

// 状態管理用の変数
int currentTrack = 1;       // 初期曲番号を1番に設定
int totalTracks = 90;       // SDカード内の総曲数（※実際の曲数に合わせて変更してください）
int currentVolume = 25;     // 初期音量 (0〜30の範囲で設定可能)
bool isPlaying = false;     // 再生中フラグ

// チャタリング（誤動作）防止用の前回状態記録
int lastTrackBtnState[6] = {HIGH, HIGH, HIGH, HIGH, HIGH, HIGH};
int lastVolUpState = HIGH;
int lastVolDownState = HIGH;

void setup() {
  mySoftwareSerial.begin(9600);
  Serial.begin(115200);

  // スイッチ用ピンの初期化（内部プルアップ有効：押すとLOWになる）
  for (int i = 0; i < 6; i++) {
    pinMode(trackBtns[i], INPUT_PULLUP);
  }
  pinMode(btnVolUp, INPUT_PULLUP);
  pinMode(btnVolDown, INPUT_PULLUP);

  // DFPlayer Miniの初期化
  if (!myDFPlayer.begin(mySoftwareSerial)) {
    Serial.println(F("DFPlayerの初期化に失敗しました。配線やSDカードを確認してください。"));
    while (true); // 停止
  }

  myDFPlayer.volume(currentVolume); // 初期音量をセット
  
  // SDカード内の総ファイル数を自動取得（取得できない場合は上のtotalTracksが使われます）
  int fileCounts = myDFPlayer.readFileCounts();
  if (fileCounts > 0) {
    totalTracks = fileCounts;
  }

  // ★変更点：起動時に自動で1曲目を再生する
  myDFPlayer.play(currentTrack);
  isPlaying = true;
  Serial.println(F("起動完了 -> 初期曲（1曲目）を自動再生します"));
}

void loop() {
  // 1. 曲選択スイッチ（1〜6番）の監視
  for (int i = 0; i < 6; i++) {
    int reading = digitalRead(trackBtns[i]);
    
    // ボタンが押された瞬間（HIGH -> LOW）を検知
    if (reading == LOW && lastTrackBtnState[i] == HIGH) {
      int n = i + 1;                      // 1〜6の番号に変換
      currentTrack = (n - 1) * 15 + 1;    // 計算式: (n-1)*15 + 1
      
      myDFPlayer.play(currentTrack);      // 即座に切り替えて再生
      isPlaying = true;
      
      Serial.print(F("スイッチ ")); Serial.print(n);
      Serial.print(F(" が押されました -> 曲番号 ")); Serial.println(currentTrack);
      delay(50); // チャタリング防止の短い待機
    }
    lastTrackBtnState[i] = reading;
  }

  // 2. 音量アップスイッチの監視
  int volUpReading = digitalRead(btnVolUp);
  if (volUpReading == LOW && lastVolUpState == HIGH) {
    if (currentVolume < 30) { // 最大音量は30
      currentVolume++;
      myDFPlayer.volume(currentVolume);
      Serial.print(F("音量アップ: ")); Serial.println(currentVolume);
    }
    delay(50);
  }
  lastVolUpState = volUpReading;

  // 3. 音量ダウンスイッチの監視
  int volDownReading = digitalRead(btnVolDown);
  if (volDownReading == LOW && lastVolDownState == HIGH) {
    if (currentVolume > 0) { // 最小音量は0
      currentVolume--;
      myDFPlayer.volume(currentVolume);
      Serial.print(F("音量ダウン: ")); Serial.println(currentVolume);
    }
    delay(50);
  }
  lastVolDownState = volDownReading;

  // 4. 曲の終了を監視し、次の曲を順番通り自動再生
  if (myDFPlayer.available()) {
    uint8_t type = myDFPlayer.readType();
    int value = myDFPlayer.read();

    // 曲の再生が完了した通知を受け取った場合
    if (type == DFPlayerPlayFinished && isPlaying) {
      currentTrack++; // 次の曲番号へ
      
      // 最後の曲まで再生し終えたら1曲目に戻る（ループ再生）
      if (currentTrack > totalTracks) {
        currentTrack = 1;
      }
      
      myDFPlayer.play(currentTrack);
      Serial.print(F("自動連続再生 -> 曲番号 ")); Serial.println(currentTrack);
    }
  }
}
