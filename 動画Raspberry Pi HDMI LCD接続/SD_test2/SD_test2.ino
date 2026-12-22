#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <vector>
#include <algorithm>

// ==========================================
// 【設定項目】
// ==========================================
#define SLIDE_INTERVAL_SEC  5    // 自動切り替え秒数（5秒）

// 画面の向き設定（逆さまになる場合は 1⇔3、0⇔2 で入れ替え）
#define ROTATION_LANDSCAPE  1    // 横型 (320x240)
#define ROTATION_PORTRAIT   0    // 縦型 (240x320)

// ==========================================
// ピン定義（TFT・SD）
// ==========================================
#define SPI_SCK   12
#define SPI_MOSI  11
#define SPI_MISO  13

#define TFT_CS    10
#define TFT_DC     7
#define TFT_RST    6

#define SD_CS      4

// ==========================================
// タクトスイッチ ピン定義（確定版）
// ==========================================
#define SW_YEAR_NEXT   37  // SW 1: 西暦年：次（未来へ）
#define SW_YEAR_PREV   38  // SW 2: 西暦年：前（過去へ）
#define SW_MONTH_NEXT  39  // SW 3: 月別フォルダ：次
#define SW_MONTH_PREV  40  // SW 4: 月別フォルダ：前
#define SW_IMG_NEXT    41  // SW 5: 画像ファイル：次
#define SW_IMG_PREV    42  // SW 6: 画像ファイル：前
#define SW_FIRST_JUMP  2   // SW 7: 先頭フォルダの先頭画像へ
#define SW_LAST_JUMP   1   // SW 8: 最終フォルダの先頭画像へ

const uint8_t SW_PINS[8] = {
  SW_YEAR_NEXT, SW_YEAR_PREV,
  SW_MONTH_NEXT, SW_MONTH_PREV,
  SW_IMG_NEXT, SW_IMG_PREV,
  SW_FIRST_JUMP, SW_LAST_JUMP
};

Adafruit_ILI9341 tft = Adafruit_ILI9341(&SPI, TFT_DC, TFT_CS, TFT_RST);

std::vector<String> validFolders;
std::vector<String> fileList;

int currentFolderIdx = 0;
int currentFileIdx = 0;
unsigned long lastSlideTime = 0;
unsigned long lastButtonTime = 0;

void setup() {
  Serial.begin(115200);
  delay(1000);

  for (int i = 0; i < 8; i++) {
    pinMode(SW_PINS[i], INPUT_PULLUP);
  }

  pinMode(TFT_CS, OUTPUT);
  digitalWrite(TFT_CS, HIGH);
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);

  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI, SD_CS);

  if (!SD.begin(SD_CS, SPI, 4000000)) {
    Serial.println("SDカード初期化失敗");
    while (1);
  }

  tft.begin(20000000);
  tft.setRotation(ROTATION_LANDSCAPE);
  tft.fillScreen(ILI9341_BLACK);

  scanValidFolders();
  if (validFolders.empty()) {
    showError("No valid folders/BMPs!");
    while (1);
  }

  currentFolderIdx = esp_random() % validFolders.size();
  loadFolderFiles(validFolders[currentFolderIdx]);
  currentFileIdx = 0;

  displayCurrentImage();
  lastSlideTime = millis();
}

void loop() {
  unsigned long now = millis();

  if (now - lastButtonTime > 250) {
    bool actionTriggered = false;

    if (digitalRead(SW_YEAR_NEXT) == LOW) {
      moveYear(1);
      actionTriggered = true;
    } else if (digitalRead(SW_YEAR_PREV) == LOW) {
      moveYear(-1);
      actionTriggered = true;
    } else if (digitalRead(SW_MONTH_NEXT) == LOW) {
      moveMonth(1);
      actionTriggered = true;
    } else if (digitalRead(SW_MONTH_PREV) == LOW) {
      moveMonth(-1);
      actionTriggered = true;
    } else if (digitalRead(SW_IMG_NEXT) == LOW) {
      moveImage(1);
      actionTriggered = true;
    } else if (digitalRead(SW_IMG_PREV) == LOW) {
      moveImage(-1);
      actionTriggered = true;
    } else if (digitalRead(SW_FIRST_JUMP) == LOW) {
      jumpToEdgeFolder(true);
      actionTriggered = true;
    } else if (digitalRead(SW_LAST_JUMP) == LOW) {
      jumpToEdgeFolder(false);
      actionTriggered = true;
    }

    if (actionTriggered) {
      lastButtonTime = millis();
      lastSlideTime = millis();
    }
  }

  if (now - lastSlideTime >= (unsigned long)SLIDE_INTERVAL_SEC * 1000UL) {
    moveImage(1);
    lastSlideTime = millis();
  }
}

void moveYear(int dir) {
  int total = validFolders.size();
  if (total <= 1) return;

  String currentYear = validFolders[currentFolderIdx].substring(0, 4);

  if (dir > 0) {
    for (int i = 1; i <= total; i++) {
      int idx = (currentFolderIdx + i) % total;
      String targetYear = validFolders[idx].substring(0, 4);
      if (targetYear != currentYear) {
        int firstMonthIdx = idx;
        while (firstMonthIdx > 0 && validFolders[firstMonthIdx - 1].substring(0, 4) == targetYear) {
          firstMonthIdx--;
        }
        currentFolderIdx = firstMonthIdx;
        loadFolderFiles(validFolders[currentFolderIdx]);
        currentFileIdx = 0;
        displayCurrentImage();
        return;
      }
    }
  } else {
    for (int i = 1; i <= total; i++) {
      int idx = (currentFolderIdx - i + total) % total;
      String targetYear = validFolders[idx].substring(0, 4);
      if (targetYear != currentYear) {
        int firstMonthIdx = idx;
        while (firstMonthIdx > 0 && validFolders[firstMonthIdx - 1].substring(0, 4) == targetYear) {
          firstMonthIdx--;
        }
        currentFolderIdx = firstMonthIdx;
        loadFolderFiles(validFolders[currentFolderIdx]);
        currentFileIdx = 0;
        displayCurrentImage();
        return;
      }
    }
  }
}

void moveMonth(int dir) {
  int total = validFolders.size();
  currentFolderIdx = (currentFolderIdx + dir + total) % total;
  loadFolderFiles(validFolders[currentFolderIdx]);
  currentFileIdx = 0;
  displayCurrentImage();
}

void moveImage(int dir) {
  int totalFolders = validFolders.size();
  currentFileIdx += dir;

  if (currentFileIdx >= (int)fileList.size()) {
    currentFolderIdx = (currentFolderIdx + 1) % totalFolders;
    loadFolderFiles(validFolders[currentFolderIdx]);
    currentFileIdx = 0;
  } else if (currentFileIdx < 0) {
    currentFolderIdx = (currentFolderIdx - 1 + totalFolders) % totalFolders;
    loadFolderFiles(validFolders[currentFolderIdx]);
    currentFileIdx = fileList.size() - 1;
  }

  displayCurrentImage();
}

void jumpToEdgeFolder(bool isFirst) {
  currentFolderIdx = isFirst ? 0 : (validFolders.size() - 1);
  loadFolderFiles(validFolders[currentFolderIdx]);
  currentFileIdx = 0;
  displayCurrentImage();
}

void scanValidFolders() {
  std::vector<String> candidates;
  File root = SD.open("/");
  if (!root) return;

  File entry = root.openNextFile();
  while (entry) {
    if (entry.isDirectory()) {
      String name = String(entry.name());
      if (name.startsWith("/")) name = name.substring(1);
      if (isSixDigits(name)) {
        candidates.push_back(name);
      }
    }
    entry.close();
    entry = root.openNextFile();
  }
  root.close();

  std::sort(candidates.begin(), candidates.end());

  validFolders.clear();
  for (const String& folder : candidates) {
    loadFolderFiles(folder);
    if (!fileList.empty()) {
      validFolders.push_back(folder);
    }
  }
}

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

  std::sort(fileList.begin(), fileList.end());
}

bool isSixDigits(const String& s) {
  if (s.length() != 6) return false;
  for (int i = 0; i < 6; i++) {
    if (!isDigit(s[i])) return false;
  }
  return true;
}

void displayCurrentImage() {
  String folderName = validFolders[currentFolderIdx];
  String fileName = fileList[currentFileIdx];
  String fullPath = "/" + folderName + "/" + fileName;

  if (drawBmpAutoRotate(fullPath.c_str())) {
    drawOverlayInfo(folderName, fileName, currentFileIdx + 1, fileList.size());
  }
}

void drawOverlayInfo(const String& folder, const String& file, int currentNum, int totalNum) {
  String leftText = folder + "/" + file;
  String rightText = String(currentNum) + "/" + String(totalNum);

  int16_t screenW = tft.width();

  tft.fillRect(0, 0, screenW, 22, ILI9341_BLACK);

  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE);

  tft.setCursor(4, 3);
  tft.print(leftText);

  int16_t x1, y1;
  uint16_t w, h;
  tft.getTextBounds(rightText, 0, 0, &x1, &y1, &w, &h);
  tft.setCursor(screenW - w - 4, 3);
  tft.print(rightText);
}

bool drawBmpAutoRotate(const char *filename) {
  File bmpFile = SD.open(filename);
  if (!bmpFile) return false;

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
    bmpFile.close();
    return false;
  }

  bool flip = true;
  if (bmpHeight < 0) {
    bmpHeight = -bmpHeight;
    flip = false;
  }

  if (bmpWidth >= bmpHeight) {
    tft.setRotation(ROTATION_LANDSCAPE);
  } else {
    tft.setRotation(ROTATION_PORTRAIT);
  }

  uint32_t rowSize = (bmpWidth * 3 + 3) & ~3;
  int16_t w = bmpWidth;
  int16_t h = bmpHeight;
  if (w > tft.width())  w = tft.width();
  if (h > tft.height()) h = tft.height();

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
uint8_t *p = (uint8_t *)&result;
p[0] = f.read();
p[1] = f.read();
return result;
}
uint32_t read32(File &f) {
uint32_t result;
uint8_t *p = (uint8_t *)&result;
p[0] = f.read();
p[1] = f.read();
p[2] = f.read();
p[3] = f.read();
return result;
}
