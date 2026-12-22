#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <TFT_eSPI.h>
#include <vector>
#include <algorithm>
#include <stdlib.h>

// ===== 設定値（ここを変更して自動送り秒数を調整） =====
static const uint32_t AUTO_ADVANCE_SECONDS = 10;
static const uint32_t DEBOUNCE_MS = 180;

// ===== ピン定義 =====
static const int PIN_SD_CS = 4;

static const int PIN_YEAR_NEXT  = 1;
static const int PIN_YEAR_PREV  = 2;
static const int PIN_MONTH_NEXT = 5;
static const int PIN_MONTH_PREV = 8;
static const int PIN_IMG_NEXT   = 9;
static const int PIN_IMG_PREV   = 14;
static const int PIN_FIRST_TOP  = 15;
static const int PIN_LAST_TOP   = 16;

TFT_eSPI tft = TFT_eSPI();
SPIClass spiBus(FSPI);

struct FolderEntry {
  String name; // "YYYYMM"
  int year;
  int month;
  std::vector<String> files; // "001.bmp" ...
};

std::vector<FolderEntry> folders;
int curFolderIdx = 0;
int curFileIdx   = 0;
uint32_t lastActivityMs = 0;

bool isValidYYYYMM(const String& name, int& y, int& m) {
  if (name.length() != 6) return false;
  for (int i = 0; i < 6; i++) {
    if (!isDigit(name[i])) return false;
  }
  y = name.substring(0, 4).toInt();
  m = name.substring(4, 6).toInt();
  return (m >= 1 && m <= 12);
}

void scanFolders() {
  folders.clear();
  File root = SD.open("/");
  if (!root) return;

  while (true) {
    File entry = root.openNextFile();
    if (!entry) break;
    if (entry.isDirectory()) {
      String name = String(entry.name());
      int slash = name.lastIndexOf('/');
      if (slash >= 0) name = name.substring(slash + 1);

      int y = 0, m = 0;
      if (isValidYYYYMM(name, y, m)) {
        FolderEntry fe{name, y, m, {}};
        File dir = SD.open("/" + name);
        if (dir) {
          while (true) {
            File f = dir.openNextFile();
            if (!f) break;
            if (!f.isDirectory()) {
              String fn = String(f.name());
              int s = fn.lastIndexOf('/');
              if (s >= 0) fn = fn.substring(s + 1);
              String lower = fn;
              lower.toLowerCase();
              if (lower.endsWith(".bmp")) {
                fe.files.push_back(fn);
              }
            }
            f.close();
          }
          dir.close();
        }
        if (!fe.files.empty()) {
          std::sort(fe.files.begin(), fe.files.end());
          folders.push_back(fe);
        }
      }
    }
    entry.close();
  }
  root.close();

  std::sort(folders.begin(), folders.end(), [](const FolderEntry& a, const FolderEntry& b) {
    return a.name < b.name;
  });
}

uint16_t readLE16(File& f) {
  uint8_t b[2];
  f.read(b, 2);
  return (uint16_t)b[0] | ((uint16_t)b[1] << 8);
}

uint32_t readLE32(File& f) {
  uint8_t b[4];
  f.read(b, 4);
  return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

void drawHud(const String& folderName, const String& fileName, int idx, int total) {
  tft.setRotation(0); // 縦向き基準で隅に表示
  String line1 = folderName + " / " + fileName;
  String line2 = String(idx + 1) + "/" + String(total);

  tft.fillRect(4, 4, 232, 34, TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(1);
  tft.setCursor(8, 8);
  tft.print(line1);
  tft.setCursor(8, 22);
  tft.print(line2);
}

bool drawBmp24AutoPortrait(const String& path, const FolderEntry& fe, int fileIdx) {
  File f = SD.open(path);
  if (!f) return false;

  if (readLE16(f) != 0x4D42) { f.close(); return false; } // "BM"
  f.seek(10);
  uint32_t pixelOffset = readLE32(f);
  f.seek(18);
  int32_t width  = (int32_t)readLE32(f);
  int32_t height = (int32_t)readLE32(f);
  f.seek(28);
  uint16_t bpp = readLE16(f);
  uint32_t comp = readLE32(f);

  if (bpp != 24 || comp != 0 || width <= 0 || height == 0) {
    f.close();
    return false;
  }

  bool topDown = (height < 0);
  int32_t absH = abs(height);
  bool srcIsLandscape = (width >= absH);

  // 横型(320x240)も縦型(240x320)も縦向き表示に合わせる
  tft.setRotation(srcIsLandscape ? 0 : 2);
  tft.fillScreen(TFT_BLACK);

  int16_t dispW = tft.width();
  int16_t dispH = tft.height();
  uint32_t rowSize = ((width * 3 + 3) / 4) * 4;

  std::vector<uint8_t> rowBuf(rowSize);
  std::vector<uint16_t> lineBuf(dispW);

  for (int y = 0; y < dispH; y++) {
    int srcY = (y * absH) / dispH;
    int fileRow = topDown ? srcY : (absH - 1 - srcY);
    f.seek(pixelOffset + (uint32_t)fileRow * rowSize);
    f.read(rowBuf.data(), rowSize);

    for (int x = 0; x < dispW; x++) {
      int srcX = (x * width) / dispW;
      uint8_t b = rowBuf[srcX * 3 + 0];
      uint8_t g = rowBuf[srcX * 3 + 1];
      uint8_t r = rowBuf[srcX * 3 + 2];
      lineBuf[x] = tft.color565(r, g, b);
    }
    tft.pushImage(0, y, dispW, 1, lineBuf.data());
  }
  f.close();

  drawHud(fe.name, fe.files[fileIdx], fileIdx, (int)fe.files.size());
  return true;
}

void showCurrentImage() {
  if (folders.empty()) return;
  FolderEntry& fe = folders[curFolderIdx];
  if (fe.files.empty()) return;
  curFileIdx = constrain(curFileIdx, 0, (int)fe.files.size() - 1);

  String path = "/" + fe.name + "/" + fe.files[curFileIdx];
  drawBmp24AutoPortrait(path, fe, curFileIdx);
  lastActivityMs = millis();
}

void stepImage(int delta) {
  if (folders.empty()) return;
  curFileIdx += delta;
  while (curFileIdx >= (int)folders[curFolderIdx].files.size()) {
    curFileIdx -= (int)folders[curFolderIdx].files.size();
    curFolderIdx = (curFolderIdx + 1) % (int)folders.size();
  }
  while (curFileIdx < 0) {
    curFolderIdx = (curFolderIdx - 1 + (int)folders.size()) % (int)folders.size();
    curFileIdx += (int)folders[curFolderIdx].files.size();
  }
  showCurrentImage();
}

void stepMonth(int delta) {
  if (folders.empty()) return;
  curFolderIdx = (curFolderIdx + delta + (int)folders.size()) % (int)folders.size();
  curFileIdx = 0;
  showCurrentImage();
}

void stepYear(int delta) {
  if (folders.empty()) return;
  int curYear = folders[curFolderIdx].year;
  int n = (int)folders.size();

  if (delta > 0) {
    for (int i = 1; i <= n; i++) {
      int idx = (curFolderIdx + i) % n;
      if (folders[idx].year != curYear) {
        int targetYear = folders[idx].year;
        while (true) {
          int prev = (idx - 1 + n) % n;
          if (folders[prev].year == targetYear) idx = prev;
          else break;
        }
        curFolderIdx = idx;
        curFileIdx = 0;
        showCurrentImage();
        return;
      }
    }
  } else {
    for (int i = 1; i <= n; i++) {
      int idx = (curFolderIdx - i + n) % n;
      if (folders[idx].year != curYear) {
        int targetYear = folders[idx].year;
        while (true) {
          int prev = (idx - 1 + n) % n;
          if (folders[prev].year == targetYear) idx = prev;
          else break;
        }
        curFolderIdx = idx;
        curFileIdx = 0;
        showCurrentImage();
        return;
      }
    }
  }
}

bool pressed(int pin, uint32_t& lastMs) {
  if (digitalRead(pin) == LOW && (millis() - lastMs) > DEBOUNCE_MS) {
    lastMs = millis();
    return true;
  }
  return false;
}

void setup() {
  Serial.begin(115200);

  const int btns[] = {
    PIN_YEAR_NEXT, PIN_YEAR_PREV, PIN_MONTH_NEXT, PIN_MONTH_PREV,
    PIN_IMG_NEXT, PIN_IMG_PREV, PIN_FIRST_TOP, PIN_LAST_TOP
  };
  for (int p : btns) pinMode(p, INPUT_PULLUP);

  spiBus.begin(12, 13, 11, -1);
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);

  tft.init();
  tft.setRotation(0);
  tft.fillScreen(TFT_BLACK);

  if (!SD.begin(PIN_SD_CS, spiBus, 10000000)) {
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.setCursor(10, 20);
    tft.print("SD init failed");
    return;
  }

  scanFolders();
  if (folders.empty()) {
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.setCursor(10, 20);
    tft.print("No YYYYMM folders");
    return;
  }

  randomSeed(esp_random());
  curFolderIdx = random(0, (int)folders.size());
  curFileIdx = 0;
  showCurrentImage();
}

void loop() {
  static uint32_t tYn = 0, tYp = 0, tMn = 0, tMp = 0, tIn = 0, tIp = 0, tFt = 0, tLt = 0;

  if (pressed(PIN_YEAR_NEXT, tYn))  stepYear(+1);
  if (pressed(PIN_YEAR_PREV, tYp))  stepYear(-1);
  if (pressed(PIN_MONTH_NEXT, tMn)) stepMonth(+1);
  if (pressed(PIN_MONTH_PREV, tMp)) stepMonth(-1);
  if (pressed(PIN_IMG_NEXT, tIn))   stepImage(+1);
  if (pressed(PIN_IMG_PREV, tIp))   stepImage(-1);

  if (pressed(PIN_FIRST_TOP, tFt) && !folders.empty()) {
    curFolderIdx = 0;
    curFileIdx = 0;
    showCurrentImage();
  }
  if (pressed(PIN_LAST_TOP, tLt) && !folders.empty()) {
    curFolderIdx = (int)folders.size() - 1;
    curFileIdx = 0;
    showCurrentImage();
  }

  if (!folders.empty() && (millis() - lastActivityMs) >= AUTO_ADVANCE_SECONDS * 1000UL) {
    stepImage(+1);
  }
}