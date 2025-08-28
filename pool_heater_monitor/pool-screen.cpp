#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <math.h>
#include "pool-screen.h"

static MatrixPanel_I2S_DMA *display = NULL;
static bool useDoubleBuffer = false;  // Track when to use double buffering

#define PANEL_RES_X 64
#define PANEL_RES_Y 64
#define PANEL_CHAIN 2

// Pre-calculated colors to avoid repeated color444 calls
static uint16_t COLOR_POOL_TEMP;
static uint16_t COLOR_BOILER_TEMP;
static uint16_t COLOR_CYAN_TEXT;
static uint16_t COLOR_RED_DELTA;
static uint16_t COLOR_WHITE_LINE;

// Cache for previous values to enable smart redraws
struct DisplayCache {
  double poolIn = -999;
  double deltaT = -999;
  double boiler = -999;
  double heatExchangerIn = -999;
  double heatExchangerOut = -999;
  bool needsFullRedraw = true;
  bool initialized = false;
} cache;

// Original simple printTemp function  
static void printTemp(double temp, int16_t size, uint16_t color) {
  char text[32];
  snprintf(text, sizeof(text), "%.1f", temp);

  display->setTextSize(size);
  display->setTextColor(color);
  for (char c : text) {
    if (c == '\0') {
      break;
    }

    if (c == '.') {
      int pad = size == 1 ? 0 : 1;
      display->fillRect(display->getCursorX() - pad, display->getCursorY() + static_cast<int16_t>(size * 7) - size, size, size, color);
      display->setCursor(display->getCursorX() + 2 * size - 2 * pad, display->getCursorY());
    }
    else {
      display->print(c);
    }
  }

  int degreeVerticalOffset = size == 1 ? 0 : 1;
  display->drawRoundRect(display->getCursorX() - 1, display->getCursorY() + degreeVerticalOffset, size + 2, size + 2, 1, color);
}

// Original simple drawTemps function
static void drawTemps(double poolIn, double deltaT, double boiler, double heatChangerIn, double heatChangerOut) {
  display->setTextWrap(false);

  int16_t leftCol = 1;
  display->setCursor(leftCol, 1);

  printTemp(poolIn, 6, display->color444(15, 4, 0));

  int16_t afterPoolTemp = 1 + (7 * 6) + 2;
  display->drawLine(0, afterPoolTemp, PANEL_RES_X * PANEL_CHAIN, afterPoolTemp, display->color444(15, 15, 15));
  display->setCursor(leftCol, afterPoolTemp + 2);

  display->setTextSize(1);

  display->setTextColor(display->color444(4, 15, 15));
  display->print("Kedel:");
  printTemp(boiler, 1, display->color444(0, 15, 0));
  display->setCursor(display->getCursorX() + 7, display->getCursorY());

  display->setTextColor(display->color444(15, 4, 4));
  display->drawLine(display->getCursorX(), display->getCursorY() + 6, display->getCursorX() + 4, display->getCursorY(), display->color444(15, 4, 4));
  display->drawLine(display->getCursorX() + 4, display->getCursorY(), display->getCursorX() + 8, display->getCursorY() + 6, display->color444(15, 4, 4));
  display->drawLine(display->getCursorX(), display->getCursorY() + 6, display->getCursorX() + 8, display->getCursorY() + 6, display->color444(15, 4, 4));

  display->setCursor(display->getCursorX() + 9, display->getCursorY());
  display->print("T:");
  printTemp(deltaT, 1, display->color444(15, 4, 0));
  display->setCursor(display->getCursorX() + 2, display->getCursorY());
  display->print("/h");

  display->setCursor(leftCol, afterPoolTemp + 2 + 7 + 2);
  display->setTextColor(display->color444(4, 15, 15));
  display->print("Veksler");
  display->setCursor(display->getCursorX() + 3, display->getCursorY());
  display->print("I/O:");
  printTemp(heatChangerIn, 1, display->color444(0, 15, 0));
  display->setTextColor(display->color444(4, 15, 15));
  display->setCursor(display->getCursorX() + 2, display->getCursorY());
  display->print("/");
  printTemp(heatChangerOut, 1, display->color444(0, 15, 0));
}

// Pin configuration with wire color annotations
static int8_t TestBoardPins[] = {
    25, // R1_PIN (brown/red tape)
    26, // G1_PIN (red/green tape)  
    27, // B1_PIN (orange/blue tape)
    14, // R2_PIN (green) - thermocouple disabled
    12, // G2_PIN (blue) - thermocouple disabled
    13, // B2_PIN (purple/blue tape) - thermocouple disabled
    23, // A_PIN (white)
    22, // B_PIN (black)
    5,  // C_PIN (brown)
    18, // D_PIN (red)
    32, // E_PIN (grey)
    4,  // LAT_PIN (yellow) - DS18B20 moved to GPIO 33
    15, // OE_PIN (green)
    2,  // CLK_PIN (orange)
};

void poolScreenInit(const InitParams* params) {
  int8_t* pins = params->Pins == nullptr ? TestBoardPins : params->Pins;
  HUB75_I2S_CFG::i2s_pins pinsStruct = {
    pins[0], pins[1], pins[2], pins[3],
    pins[4], pins[5], pins[6], pins[7],
    pins[8], pins[9], pins[10], pins[11],
    pins[12], pins[13]
  };

  HUB75_I2S_CFG mxconfig(
    PANEL_RES_X,
    PANEL_RES_Y,
    PANEL_CHAIN,
    pinsStruct
  );
  
  // Enable double buffering for flicker-free updates
  mxconfig.double_buff = true;
  mxconfig.clkphase = false;
  
  display = new MatrixPanel_I2S_DMA(mxconfig);
  if (!display->begin()) {
    Serial.println("ERROR: Matrix panel failed to initialize!");
    return;
  }
  display->setBrightness8(96); // Slightly reduced for power saving
  
  // Pre-calculate colors
  COLOR_POOL_TEMP = display->color444(15, 4, 0);
  COLOR_BOILER_TEMP = display->color444(0, 15, 0);
  COLOR_CYAN_TEXT = display->color444(4, 15, 15);
  COLOR_RED_DELTA = display->color444(15, 4, 4);
  COLOR_WHITE_LINE = display->color444(15, 15, 15);
  
  // Simple test pattern like the original (without double buffering)
  display->clearScreen();
  display->fillScreen(display->color565(255, 255, 255));
  display->flipDMABuffer(); // Show on both buffers during init
  display->fillScreen(display->color565(255, 255, 255));
  delay(100);
  
  // fill the screen with green
  display->fillRect(0, 0, display->width(), display->height(), display->color444(0, 15, 0));
  display->flipDMABuffer();
  display->fillRect(0, 0, display->width(), display->height(), display->color444(0, 15, 0));
  delay(500);
  
  // draw a box in yellow  
  display->drawRect(0, 0, display->width(), display->height(), display->color444(15, 15, 0));
  display->flipDMABuffer();
  display->drawRect(0, 0, display->width(), display->height(), display->color444(15, 15, 0));
  delay(500);
  
  // Clear both buffers for normal operation
  display->fillScreen(display->color444(0, 0, 0));
  display->flipDMABuffer();
  display->fillScreen(display->color444(0, 0, 0));
  
  // Enable double buffering for normal operation
  useDoubleBuffer = true;
  
  // Force full redraw on first update
  cache.needsFullRedraw = true;
}

void poolScreenDraw(const DrawParams* params) {
  // Check if values changed to avoid unnecessary redraws
  bool needsUpdate = !cache.initialized || cache.needsFullRedraw ||
      fabs(params->PoolIn - cache.poolIn) > 0.05 ||
      fabs(params->PoolInDeltaT - cache.deltaT) > 0.05 ||
      fabs(params->Boiler - cache.boiler) > 0.05 ||
      fabs(params->HeatExchangerIn - cache.heatExchangerIn) > 0.05 ||
      fabs(params->HeatExchangerOut - cache.heatExchangerOut) > 0.05;
  
  if (!needsUpdate) {
    return; // Nothing changed, skip redraw
  }
  
  // Clear and redraw everything
  display->clearScreen();
  drawTemps(params->PoolIn, params->PoolInDeltaT, params->Boiler, params->HeatExchangerIn, params->HeatExchangerOut);
  
  // Only flip buffer if we're using double buffering
  if (useDoubleBuffer) {
    // Flip buffer to show the newly drawn content
    display->flipDMABuffer();
  }
  
  // Update cache
  cache.poolIn = params->PoolIn;
  cache.deltaT = params->PoolInDeltaT;
  cache.boiler = params->Boiler;
  cache.heatExchangerIn = params->HeatExchangerIn;
  cache.heatExchangerOut = params->HeatExchangerOut;
  cache.needsFullRedraw = false;
  cache.initialized = true;
}

void poolScreenClear() {
  if (display == nullptr) return;
  display->clearScreen();
  if (useDoubleBuffer) {
    display->flipDMABuffer(); // Show cleared screen
    display->clearScreen(); // Clear the other buffer too
  }
  display->setCursor(0, 0);
  cache.needsFullRedraw = true;
  cache.initialized = false;
}

void poolScreenLog(const char* text) {
  if (display == nullptr) return;
  
  static int logY = 0;
  
  // Clear and reset if we've reached the bottom
  if (logY > PANEL_RES_Y - 8) {
    display->clearScreen();
    logY = 0;
  }
  
  display->setTextWrap(false); // Prevent wrap, truncate instead
  display->setTextSize(1);
  display->setTextColor(display->color444(8, 8, 8)); // Dimmer for logs
  
  display->setCursor(0, logY);
  
  // Simplified timestamp
  char line[64];
  snprintf(line, sizeof(line), "[%lu] %s", millis()/1000, text);
  
  // Truncate if too long
  if (strlen(line) > 21) {
    line[21] = '\0';
  }
  
  display->print(line);
  logY += 8;
  
  // Only flip buffer if using double buffering
  if (useDoubleBuffer) {
    display->flipDMABuffer();
  }
}