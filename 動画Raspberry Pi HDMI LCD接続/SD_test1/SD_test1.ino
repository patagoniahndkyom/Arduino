#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <vector>
#include <algorithm>

// ==========================================
// 【設定項目】ここを変更して動作を調整できます
// ==========================================
#define SLIDE_INTERVAL_SEC  5   // 画像を切り替える秒数（例: 10秒）

// 画面の向き設定（逆さまになる場合は 1⇔3、0⇔2 で入れ替えてください）
#define ROTATION_LANDSCAPE  1    // 横型 (320x240) の向き
#define ROTATION_PORTRAIT   0    // 縦型 (240x320) の向き

// ==========================================
// ピン定義（変更なし）
// ==========================================
#define SPI_SCK   12
#define SPI_MOSI  11
#define SPI_MISO  13

#define TFT_CS    10
#define TFT_DC     7
#define TFT_RST    6

#define SD_CS      4

Adafruit_ILI9341 tft = Adafruit_ILI9341(&SPI, TFT_DC, TFT_CS, TFT_RST);

// フォルダとファイルのリスト管理
std::vector<String> folderList;
std::vector<String> fileList;

int currentFolderIdx = 0;
int currentFileIdx = 0;
unsigned long lastSlideTime = 0;

void setup() {
  Serial.begin(115200);
  delay(1000);

  pinMode(TFT_CS, OUTPUT);
  digitalWrite(TFT_CS, HIGH);
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);

  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI, SD_CS);

  // 1. SDカード初期化
  if (!SD.begin(SD_CS, SPI, 4000000)) {
    Serial.println("SDカード初期化失敗");
    while (1);
  }

  // 2. TFT初期化
  tft.begin(20000000);
  tft.setRotation(ROTATION_LANDSCAPE);
  tft.fillScreen(ILI9341_BLACK);

  // 3. 6桁のYYYYMMフォルダをすべて検索
  scanFolders();
  if (folderList.empty()) {
    showError("No YYYYMM folders!");
    while (1);
  }

  // 4. 初期フォルダをランダムに選択
  currentFolderIdx = esp_random() % folderList.size();
  loadFolderFiles(folderList[currentFolderIdx]);

  // 画像が存在するフォルダが見つかるまで探す
  int checked = 0;
  while (fileList.empty() && checked < folderList.size()) {
    currentFolderIdx = (currentFolderIdx + 1) % folderList.size();
    loadFolderFiles(folderList[currentFolderIdx]);
    checked++;
  }

  if (fileList.empty()) {
    showError("No BMP files found!");
    while (1);
  }

  // 5. 最初の画像を表示
  currentFileIdx = 0;
  displayCurrentImage();
  lastSlideTime = millis();
}

void loop() {
  // 指定秒数経過したら次の画像へ
  if (millis() - lastSlideTime >= (unsigned long)SLIDE_INTERVAL_SEC * 1000UL) {
    nextImage();
    lastSlideTime = millis();
  }
}

// 次の画像へ進む（フォルダの最後まで行ったら次のフォルダへ）
void nextImage() {
  currentFileIdx++;
  if (currentFileIdx >= fileList.size()) {
    currentFileIdx = 0;
    // 次のフォルダへ移動（画像があるフォルダを探す）
    int checked = 0;
    do {
      currentFolderIdx = (currentFolderIdx + 1) % folderList.size();
      loadFolderFiles(folderList[currentFolderIdx]);
      checked++;
    } while (fileList.empty() && checked < folderList.size());
  }
  displayCurrentImage();
}

// ルート直下の「6桁の数字フォルダ」を収集してソート
void scanFolders() {
  folderList.clear();
  File root = SD.open("/");
  if (!root) return;

  File entry = root.openNextFile();
  while (entry) {
    if (entry.isDirectory()) {
      String name = String(entry.name());
      // パス先頭に '/' が付く場合の除去
      if (name.startsWith("/")) name = name.substring(1);

      if (isSixDigits(name)) {
        folderList.push_back(name);
      }
    }
    entry.close();
    entry = root.openNextFile();
  }
  root.close();

  // 年月順（昇順）に並び替え
  std::sort(folderList.begin(), folderList.end());
  Serial.printf("検出フォルダ数: %d\n", folderList.size());
}

// 指定フォルダ内の .bmp ファイルを収集してソート
void loadFolderFiles(const String& folderName) {
  fileList.clear();
  String path = "/" + folderName;
  File dir = SD.open(path);
  if (!dir) return;

  File entry = dir.openNextFile();
  while (entry) {
    if (!entry.isDirectory()) {
      String name = String(entry.name());
      int slashIdx = name.lastIndexOf('/');
      if (slashIdx >= 0) name = name.substring(slashIdx + 1);

      // 隠しファイル(._など)を除外し、.bmp / .BMP を対象にする
      String lowerName = name;
      lowerName.toLowerCase();
      if (!name.startsWith(".") && lowerName.endsWith(".bmp")) {
        fileList.push_back(name);
      }
    }
    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();

  // ファイル名順（001.bmp, 002.bmp...）に並び替え
  std::sort(fileList.begin(), fileList.end());
}

// 6桁の半角数字かどうか判定
bool isSixDigits(const String& s) {
  if (s.length() != 6) return false;
  for (int i = 0; i < 6; i++) {
    if (!isDigit(s[i])) return false;
  }
  return true;
}

// 画像描画とステータス文字のオーバーレイ表示
void displayCurrentImage() {
  String folderName = folderList[currentFolderIdx];
  String fileName = fileList[currentFileIdx];
  String fullPath = "/" + folderName + "/" + fileName;

  Serial.printf("表示中: %s (%d/%d)\n", fullPath.c_str(), currentFileIdx + 1, fileList.size());

  // BMPを描画（内部で縦横を判別して回転を設定）
  if (drawBmpAutoRotate(fullPath.c_str())) {
    // 画面上部に「フォルダ名 / ファイル名」と「現在枚数 / 総枚数」を表示
    drawOverlayInfo(folderName, fileName, currentFileIdx + 1, fileList.size());
  }
}

// 画面の隅に情報を表示（文字が見やすいよう黒背景帯を描画）
void drawOverlayInfo(const String& folder, const String& file, int currentNum, int totalNum) {
  String leftText = folder + " / " + file;
  String rightText = String(currentNum) + "/" + String(totalNum);

  int16_t screenW = tft.width();

  // 上端に高さ14pxの半透明風（黒）背景バーを引く
  tft.fillRect(0, 0, screenW, 22, ILI9341_BLACK);

  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE);

  // 左上：フォルダ名 / ファイル名
  tft.setCursor(4, 3);
  tft.print(leftText);

  // 右上：現在枚数 / 総枚数（右寄せ計算）
  int16_t x1, y1;
  uint16_t w, h;
  tft.getTextBounds(rightText, 0, 0, &x1, &y1, &w, &h);
  tft.setCursor(screenW - w - 4, 3);
  tft.print(rightText);
}

// 縦横自動判別付き 24-bit BMP描画関数
bool drawBmpAutoRotate(const char *filename) {
  File bmpFile = SD.open(filename);
  if (!bmpFile) {
    Serial.println("ファイルオープン失敗");
    return false;
  }

  if (read16(bmpFile) != 0x4D42) {
    bmpFile.close();
    return false;
  }

  read32(bmpFile);
  read32(bmpFile);
  uint32_t bmpImageoffset = read32(bmpFile);
  read32(bmpFile);

  int32_t bmpWidth  = read32(bmpFile);
  int32_t bmpHeight = read32(bmpFile);

  if (read16(bmpFile) != 1 || read16(bmpFile) != 24 || read32(bmpFile) != 0) {
    Serial.println("24-bit非圧縮BMPではありません");
    bmpFile.close();
    return false;
  }

  bool flip = true;
  if (bmpHeight < 0) {
    bmpHeight = -bmpHeight;
    flip = false;
  }

  // 画像の縦横を判別して画面の向きを自動切り替え
  if (bmpWidth >= bmpHeight) {
    tft.setRotation(ROTATION_LANDSCAPE); // 横型 (320x240)
  } else {
    tft.setRotation(ROTATION_PORTRAIT);  // 縦型 (240x320)
  }

  uint32_t rowSize = (bmpWidth * 3 + 3) & ~3;
  int16_t w = bmpWidth;
  int16_t h = bmpHeight;
  if (w > tft.width())  w = tft.width();
  if (h > tft.height()) h = tft.height();

  // 画面サイズより小さい画像の場合に備えて中央寄せオフセット計算
  int16_t offsetX = (tft.width() - w) / 2;
  int16_t offsetY = (tft.height() - h) / 2;
  if (offsetX > 0 || offsetY > 0) {
    tft.fillScreen(ILI9341_BLACK);
  }

  uint8_t sdbuffer[rowSize];
  uint16_t lineBuffer[w];

  tft.startWrite();
  tft.setAddrWindow(offsetX, offsetY, w, h);
  tft.endWrite();

  for (int16_t row = 0; row < h; row++) {
    uint32_t pos = bmpImageoffset + (flip ? (bmpHeight - 1 - row) * rowSize : row * rowSize);
    bmpFile.seek(pos);
    bmpFile.read(sdbuffer, rowSize);

    for (int16_t col = 0; col < w; col++) {
      uint8_t b = sdbuffer[col * 3];
      uint8_t g = sdbuffer[col * 3 + 1];
      uint8_t r = sdbuffer[col * 3 + 2];
      lineBuffer[col] = tft.color565(r, g, b);
    }

    tft.startWrite();
    tft.writePixels(lineBuffer, w);
    tft.endWrite();
  }

  bmpFile.close();
  return true;
}

void showError(const char* msg) {
  tft.fillScreen(ILI9341_BLACK);
  tft.setCursor(10, 10);
  tft.setTextColor(ILI9341_RED);
  tft.setTextSize(2);
  tft.println(msg);
  Serial.println(msg);
}

uint16_t read16(File &f) {
  uint16_t result;
  ((uint8_t *)&result)[0] = f.read();
  ((uint8_t *)&result)[1] = f.read();
  return result;
}

uint32_t read32(File &f) {
  uint32_t result;
  ((uint8_t *)&result)[0] = f.read();
  ((uint8_t *)&result)[1] = f.read();
  ((uint8_t *)&result)[2] = f.read();
  ((uint8_t *)&result)[3] = f.read();
  return result;
}

