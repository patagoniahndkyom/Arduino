#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

// ピン定義
#define SPI_SCK   12
#define SPI_MOSI  11
#define SPI_MISO  13

#define TFT_CS    10
#define TFT_DC     7
#define TFT_RST    6

#define SD_CS      4

// カスタムSPIインスタンスの作成
SPIClass customSPI(FSPI);
Adafruit_ILI9341 tft = Adafruit_ILI9341(&customSPI, TFT_DC, TFT_CS, TFT_RST);

void setup() {
  Serial.begin(115200);
  delay(1000);

  // SPIバスを共有するため、初期化前に両方のCSをHIGH（非選択）にする
  pinMode(TFT_CS, OUTPUT);
  digitalWrite(TFT_CS, HIGH);
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);

  // 指定ピンでSPIを開始
  customSPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);
  pinMode(SPI_MISO, INPUT_PULLUP); // ← この1行を追加

  // SDカードの初期化（20MHz）
  if (!SD.begin(SD_CS, customSPI, 4000000)) {
    Serial.println("SDカードの初期化に失敗しました");
    tft.setCursor(10, 10);
    tft.setTextColor(ILI9341_RED);
    tft.setTextSize(2);
    tft.println("SD Init Failed!");
    while (1);
  }
  Serial.println("SDカード初期化成功");

  // TFT液晶の初期化（20MHz）
  tft.begin(10000000);
  tft.setRotation(1); // 横向き (320x240) ※上下逆になる場合は 3 に変更
  tft.fillScreen(ILI9341_BLACK);


  // 画像の表示
  drawBmp("/001.bmp", 0, 0);
}

void loop() {
  // 静止画表示のみのため処理なし
}

// 24-bit BMP描画関数（行単位バッファリングによる高速描画）
void drawBmp(const char *filename, int16_t x, int16_t y) {
  File bmpFile = SD.open(filename);
  if (!bmpFile) {
    Serial.print("ファイルが見つかりません: ");
    Serial.println(filename);
    return;
  }

  // BMPヘッダの検証 (0x4D42 = 'BM')
  if (read16(bmpFile) != 0x4D42) {
    Serial.println("有効なBMPファイルではありません");
    bmpFile.close();
    return;
  }

  read32(bmpFile); // ファイルサイズ（スキップ）
  read32(bmpFile); // 予約領域（スキップ）
  uint32_t bmpImageoffset = read32(bmpFile); // 画像データの開始位置
  read32(bmpFile); // DIBヘッダサイズ（スキップ）

  int32_t bmpWidth  = read32(bmpFile);
  int32_t bmpHeight = read32(bmpFile);

  // プレーン数(1), ビット深度(24), 非圧縮(0) の確認
  if (read16(bmpFile) != 1 || read16(bmpFile) != 24 || read32(bmpFile) != 0) {
    Serial.println("非対応のフォーマットです（24-bit非圧縮BMPのみ対応）");
    bmpFile.close();
    return;
  }

  // 行あたりのバイト数（4バイト境界パディング考慮）
  uint32_t rowSize = (bmpWidth * 3 + 3) & ~3;
  bool flip = true;
  if (bmpHeight < 0) {
    bmpHeight = -bmpHeight;
    flip = false; // トップダウンBMPの場合
  }

  // 画面内に収まる描画領域を計算
  int16_t w = bmpWidth;
  int16_t h = bmpHeight;
  if ((x + w - 1) >= tft.width())  w = tft.width()  - x;
  if ((y + h - 1) >= tft.height()) h = tft.height() - y;

  // 1行分のバッファを確保
  uint8_t sdbuffer[rowSize];
  uint16_t lineBuffer[w];

  tft.startWrite();
  tft.setAddrWindow(x, y, w, h);
  tft.endWrite();

  for (int16_t row = 0; row < h; row++) {
    uint32_t pos = bmpImageoffset + (flip ? (bmpHeight - 1 - row) * rowSize : row * rowSize);
    
    // SDカードから1行分を読み込み（内部でSD_CSが制御される）
    bmpFile.seek(pos);
    bmpFile.read(sdbuffer, rowSize);

    // BGR(24bit) を RGB565(16bit) に変換
    for (int16_t col = 0; col < w; col++) {
      uint8_t b = sdbuffer[col * 3];
      uint8_t g = sdbuffer[col * 3 + 1];
      uint8_t r = sdbuffer[col * 3 + 2];
      lineBuffer[col] = tft.color565(r, g, b);
    }

    // TFTへ1行分を一括転送（内部でTFT_CSが制御される）
    tft.startWrite();
    tft.writePixels(lineBuffer, w);
    tft.endWrite();
  }

  bmpFile.close();
  Serial.println("描画完了");
}

uint16_t read16(File &f) {
  uint16_t result;
  ((uint8_t *)&result)[0] = f.read(); // LSB
  ((uint8_t *)&result)[1] = f.read(); // MSB
  return result;
}

uint32_t read32(File &f) {
  uint32_t result;
  ((uint8_t *)&result)[0] = f.read(); // LSB
  ((uint8_t *)&result)[1] = f.read();
  ((uint8_t *)&result)[2] = f.read();
  ((uint8_t *)&result)[3] = f.read(); // MSB
  return result;
}