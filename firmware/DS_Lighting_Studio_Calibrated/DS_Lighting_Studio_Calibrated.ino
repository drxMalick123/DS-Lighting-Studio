/* DS Lighting Studio hardware bridge: NodeMCU ESP8266 (Optimized)
   PCF8574 0x20 P0-P7 = LEDs 1-8, active LOW
   D6,D7,D5,D0 = LEDs 9-12, active LOW
   RGB GPIO2, GPIO15, GPIO0, common-anode active LOW PWM.
*/
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Wire.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <math.h>
#include <string.h>
#include "ds_rgb_engine.h"

const char* AP_SSID = "ESP_LED_Controller";
const char* AP_PASS = "12345678";
static const char* STATE_FILE = "/ds_state.json";
static const char* STATE_TMP_FILE = "/ds_state.tmp";
static const char* CUSTOM_EFFECTS_FILE = "/ds_custom_effects.json";
static const char* CUSTOM_EFFECTS_TMP_FILE = "/ds_custom_effects.tmp";
static const char* SAVED_PLAYLISTS_FILE = "/ds_playlists.json";
static const char* SAVED_PLAYLISTS_TMP_FILE = "/ds_playlists.tmp";
static const char* CUSTOM_CHASER_FILE = "/ds_custom_chasers.json";
static const char* CUSTOM_CHASER_TMP_FILE = "/ds_custom_chasers.tmp";
static const char* CALIB_FILE = "/ds_rgb_calibration.json";
static const char* CALIB_TMP_FILE = "/ds_rgb_calibration.tmp";

ESP8266WebServer server(80);

#define SDA_PIN D2
#define SCL_PIN D1
#define PCF_ADDR 0x20

// RGB wiring: preserved exact pin mapping from existing firmware
#define RED_PIN   0   // GPIO2
#define GREEN_PIN 2   // GPIO15
#define BLUE_PIN  1   // GPIO0

#define PWM_MAX 1023

const uint8_t extraPins[4] = { D6, D7, D5, D0 };
static uint16_t enabledChannelMask = (1U << 3) | (1U << 5) | (1U << 7) | (1U << 9) | (1U << 11);

struct PlaylistConfig {
  uint16_t stepDurationSec;  // 3..60
  uint16_t rgbOffset;        // 1..249
  uint16_t chSpeedMs;        // 35..1000
  uint8_t rgbSpeed;          // 1..100
  uint8_t rgbBright;         // 0..100
  uint8_t rgbSmooth;         // 0..100
  uint8_t chDensity;         // 1..10
  uint8_t chBrightness;      // 10..100
  uint8_t chRepeats;         // 1, 2, 3, 5
  bool autoRun;
  char playMode[12];
  char transition[12];
  char playlistOrder[12];
  char loopMode[12];
  char rgbMode[12];
  char rgbEngines[12];
  char rgbSpeedMode[12];
  char chSpeedMode[12];
  char chDirection[14];
};

RgbEngineState rgbEnginesState[2];
RgbLayerConfig rgbLayerCfg;
CustomRgbEffect customEffects[MAX_CUSTOM_EFFECTS];
uint8_t customEffectCount = 0;
int8_t activeCustomEffectIdx = -1;
uint8_t customStepIdx = 0;
unsigned long customStepStartMs = 0;
unsigned long customPausedElapsedMs = 0;
uint16_t customRepeatsDone = 0;
uint8_t customPrevColor[3] = { 0, 0, 0 };
uint8_t customLastRendered[3] = { 0, 0, 0 };
bool customInDelay = false;
unsigned long customDelayStartMs = 0;
uint32_t customIdSeq = 1;

SavedPlaylistEntry savedPlaylists[MAX_SAVED_PLAYLISTS];
uint8_t savedPlaylistCount = 0;

RgbOperatingMode rgbOpMode = RGB_MODE_NORMAL;
uint8_t selectedRgb = 0;
uint16_t browsedRgbEffect = 0;
uint8_t masterBright = 100;
uint8_t pwmThreshold = 128;
RgbPwmMode rgbPwmMode = RGB_PWM_AUTO;
RgbColorMode rgbColorMode = RGB_COLOR_RGB;

bool chaserEnabled = false;
uint16_t chaserEffect = 0;
uint16_t chaserInterval = 150;
int16_t chaserPosition = 0;
int8_t chaserDir = 1;
uint32_t chaserStepCounter = 0;
unsigned long lastChaser = 0;

bool rgbEnabled = true;
bool rgbOutputStopped = false;
int rgbR = 0, rgbG = 0, rgbB = 0;
// Hardware dirty-tracking caches to eliminate redundant PWM & I2C writes
int lastHwR = -1, lastHwG = -1, lastHwB = -1;
uint8_t lastHwPwmMode = 255;
uint16_t lastHwMask = 0xFFFF;

uint16_t ledMask = 0;
bool ledsState[12] = { false };
bool pcfOnline = false;

PlaylistConfig plCfg;
uint16_t rgbQueue[MAX_QUEUE_LEN];
uint16_t rgbQueueLen = 0;
uint16_t chaserQueue[MAX_CHASER_QUEUE_LEN];
uint16_t chaserQueueLen = 0;

uint16_t orderRgb[MAX_QUEUE_LEN];
uint16_t orderRgbLen = 0;
uint16_t orderCh[MAX_CHASER_QUEUE_LEN];
uint16_t orderChLen = 0;

uint16_t playStepIndex = 0;
unsigned long stepStartMs = 0;
unsigned long lastRgbTickMs = 0;
unsigned long lastPersistMs = 0;
bool persistDirty = false;
bool customDirty = false;
bool playlistsDirty = false;
bool fsReady = false;

static const uint8_t MAX_CUSTOM_CHASERS = 8;
static const uint8_t MAX_CUSTOM_CHASER_STEPS = 24;
struct CustomChaserStep { uint16_t mask; uint16_t durationMs; uint8_t transition; };
struct CustomChaserSequence { char name[32]; uint8_t stepCount; CustomChaserStep steps[MAX_CUSTOM_CHASER_STEPS]; };
CustomChaserSequence customChasers[MAX_CUSTOM_CHASERS];
uint8_t customChaserCount = 0;
int8_t activeCustomChaser = -1;
uint8_t activeCustomChaserStep = 0;
unsigned long customChaserStepStarted = 0;
bool customChaserRunning = false;

inline bool isValidChaserQueueItem(int value) {
  return value >= 0 && value < ((int)CHASER_COUNT + (int)MAX_CUSTOM_CHASERS);
}

inline bool isValidRgbQueueItem(int value) {
  return value >= 0 && value < ((int)EFFECT_COUNT + (int)MAX_CUSTOM_EFFECTS);
}

char lastStorageError[96] = "";

// Advanced RGB Colour Calibration runtime state
RgbCalibrationConfig rgbCalib;
bool calibDirty = false;

struct CalibTestState {
  bool active;
  bool wasAutoRun;
  bool wasRunning;
  bool wasPaused;
  bool wasOutputStopped;
  RgbOperatingMode prevOpMode;
  int16_t prevEffect;
  int8_t prevCustomIdx;
  uint8_t prevManual[3];
  uint8_t testR;
  uint8_t testG;
  uint8_t testB;
  bool testIsPreset;
  int8_t testPresetIndex;
};
CalibTestState calibTest = { false, false, false, false, false, RGB_MODE_NORMAL, -1, -1, {0,0,0}, 255, 255, 255, false, -1 };


#include "ds_web_ui.h"

// Zero-heap-allocation buffered chunked Print adapter for ESP8266WebServer
class ChunkedWebPrint : public Print {
  ESP8266WebServer& srv;
  char buf[513];
  size_t pos;
public:
  explicit ChunkedWebPrint(ESP8266WebServer& s) : srv(s), pos(0) {}
  void flushBuf() {
    if (pos > 0) {
      buf[pos] = '\0';
      srv.sendContent(buf);
      pos = 0;
      yield();
    }
  }
  size_t write(uint8_t b) override {
    if (pos >= 512) flushBuf();
    buf[pos++] = (char)b;
    return 1;
  }
  size_t write(const uint8_t* data, size_t len) override {
    size_t written = 0;
    while (len > 0) {
      size_t space = 512 - pos;
      size_t chunk = (len < space) ? len : space;
      memcpy(buf + pos, data, chunk);
      pos += chunk;
      data += chunk;
      len -= chunk;
      written += chunk;
      if (pos >= 512) flushBuf();
    }
    return written;
  }
};

static void writeJsonEscaped(Print& p, const char* s) {
  p.write('"');
  if (s) {
    while (*s) {
      unsigned char c = (unsigned char)(*s++);
      switch (c) {
        case '"':  p.print(F("\\\"")); break;
        case '\\': p.print(F("\\\\")); break;
        case '\b': p.print(F("\\b")); break;
        case '\f': p.print(F("\\f")); break;
        case '\n': p.print(F("\\n")); break;
        case '\r': p.print(F("\\r")); break;
        case '\t': p.print(F("\\t")); break;
        default:
          if (c < 0x20) {
            char esc[8];
            snprintf(esc, sizeof(esc), "\\u%04x", (unsigned)c);
            p.print(esc);
          } else {
            p.write(c);
          }
          break;
      }
    }
  }
  p.write('"');
}

static const char* rgbPwmModeToStr(RgbPwmMode m) {
  switch (m) {
    case RGB_PWM_OFF: return "OFF";
    case RGB_PWM_ON: return "ON";
    case RGB_PWM_AUTO:
    default: return "AUTO";
  }
}

static RgbPwmMode parseRgbPwmMode(const char* s) {
  if (!s) return RGB_PWM_AUTO;
  if (strcasecmp(s, "OFF") == 0) return RGB_PWM_OFF;
  if (strcasecmp(s, "ON") == 0) return RGB_PWM_ON;
  return RGB_PWM_AUTO;
}

static const char* rgbColorModeToStr(RgbColorMode m) {
  switch (m) {
    case RGB_COLOR_R: return "R";
    case RGB_COLOR_G: return "G";
    case RGB_COLOR_B: return "B";
    case RGB_COLOR_RG: return "RG";
    case RGB_COLOR_RB: return "RB";
    case RGB_COLOR_GB: return "GB";
    case RGB_COLOR_RGB:
    default: return "RGB";
  }
}

static RgbColorMode parseRgbColorMode(const char* s) {
  if (!s) return RGB_COLOR_RGB;
  if (strcasecmp(s, "R") == 0) return RGB_COLOR_R;
  if (strcasecmp(s, "G") == 0) return RGB_COLOR_G;
  if (strcasecmp(s, "B") == 0) return RGB_COLOR_B;
  if (strcasecmp(s, "RG") == 0) return RGB_COLOR_RG;
  if (strcasecmp(s, "RB") == 0) return RGB_COLOR_RB;
  if (strcasecmp(s, "GB") == 0) return RGB_COLOR_GB;
  return RGB_COLOR_RGB;
}

static const char* rgbOpModeToStr(RgbOperatingMode m) {
  switch (m) {
    case RGB_MODE_PLAYLIST: return "playlist";
    case RGB_MODE_LAYER: return "layer";
    case RGB_MODE_CUSTOM: return "custom";
    case RGB_MODE_NORMAL:
    default: return "normal";
  }
}

static RgbOperatingMode parseRgbOpMode(const char* s) {
  if (!s) return RGB_MODE_NORMAL;
  if (strcasecmp(s, "playlist") == 0) return RGB_MODE_PLAYLIST;
  if (strcasecmp(s, "layer") == 0) return RGB_MODE_LAYER;
  if (strcasecmp(s, "custom") == 0) return RGB_MODE_CUSTOM;
  return RGB_MODE_NORMAL;
}

static void writeCustomEffectJson(Print& p, const CustomRgbEffect& ce) {
  p.print(F("{\"id\":")); writeJsonEscaped(p, ce.id);
  p.print(F(",\"name\":")); writeJsonEscaped(p, ce.name);
  p.print(F(",\"speed\":")); p.print(ce.speed);
  p.print(F(",\"brightness\":")); p.print(ce.brightness);
  p.print(F(",\"direction\":")); p.print((int)ce.direction);
  p.print(F(",\"repeatCount\":")); p.print(ce.repeatCount);
  p.print(F(",\"fadeMs\":")); p.print(ce.fadeMs);
  p.print(F(",\"delayMs\":")); p.print(ce.delayMs);
  p.print(F(",\"pwmMode\":")); writeJsonEscaped(p, rgbPwmModeToStr(ce.pwmMode));
  p.print(F(",\"colorMode\":")); writeJsonEscaped(p, rgbColorModeToStr(ce.colorMode));
  p.print(F(",\"layer\":{\"enabled\":")); p.print(ce.layerEnabled ? F("true") : F("false"));
  p.print(F(",\"secondaryEffect\":")); p.print(ce.layerSecondary);
  p.print(F(",\"blendMode\":")); p.print(ce.layerBlend);
  p.print(F(",\"intensity\":")); p.print(ce.layerIntensity);
  p.print(F(",\"speed\":")); p.print(ce.layerSpeed);
  p.print(F("},\"steps\":["));
  for (uint8_t s = 0; s < ce.stepCount; s++) {
    if (s > 0) p.write(',');
    const CustomStep& st = ce.steps[s];
    p.print(F("{\"color\":["));
    p.print(st.color[0]); p.write(',');
    p.print(st.color[1]); p.write(',');
    p.print(st.color[2]);
    p.print(F("],\"durationMs\":")); p.print(st.durationMs);
    p.print(F(",\"fadeMs\":")); p.print(st.fadeMs);
    p.print(F(",\"transition\":")); p.print(st.transition);
    p.print(F(",\"brightness\":")); p.print(st.brightness);
    p.print(F(",\"chMask\":")); p.print(st.chMask);
    p.write('}');
  }
  p.print(F("]}"));
}

static void writeSavedPlaylistJson(Print& p, const SavedPlaylistEntry& sp) {
  p.print(F("{\"name\":")); writeJsonEscaped(p, sp.name);
  p.print(F(",\"playMode\":")); writeJsonEscaped(p, sp.playMode);
  p.print(F(",\"stepDurationSec\":")); p.print(sp.stepDurationSec);
  p.print(F(",\"transition\":")); writeJsonEscaped(p, sp.transition);
  p.print(F(",\"playlistOrder\":")); writeJsonEscaped(p, sp.playlistOrder);
  p.print(F(",\"loopMode\":")); writeJsonEscaped(p, sp.loopMode);
  p.print(F(",\"rgbItems\":["));
  for (uint16_t j = 0; j < sp.rgbCount; j++) {
    if (j > 0) p.write(',');
    p.print(sp.rgbItems[j]);
  }
  p.print(F("],\"chItems\":["));
  for (uint16_t j = 0; j < sp.chCount; j++) {
    if (j > 0) p.write(',');
    p.print(sp.chItems[j]);
  }
  p.print(F("]}"));
}

static bool verifyJsonFile(const char* path) {
  File vf = LittleFS.open(path, "r");
  if (!vf) return false;
  size_t sz = vf.size();
  if (sz < 2) {
    vf.close();
    return false;
  }
  int first = vf.read();
  vf.seek(sz - 1, SeekSet);
  int last = vf.read();
  vf.close();
  return (first == '{' && last == '}');
}

static bool commitTmpFile(const char* tmpPath, const char* finalPath, const char* label) {
  if (!verifyJsonFile(tmpPath)) {
    LittleFS.remove(tmpPath);
    snprintf(lastStorageError, sizeof(lastStorageError), "Read-back validation failed for %s", label);
    return false;
  }
  if (LittleFS.exists(finalPath)) {
    if (!LittleFS.remove(finalPath)) {
      LittleFS.remove(tmpPath);
      snprintf(lastStorageError, sizeof(lastStorageError), "Failed replacing old %s", label);
      return false;
    }
  }
  if (!LittleFS.rename(tmpPath, finalPath)) {
    LittleFS.remove(tmpPath);
    snprintf(lastStorageError, sizeof(lastStorageError), "Failed committing %s", label);
    return false;
  }
  lastStorageError[0] = '\0';
  return true;
}

static int findCustomEffectById(const char* id, int ignoreIdx = -1) {
  if (!id || id[0] == '\0') return -1;
  for (uint8_t i = 0; i < customEffectCount; i++) {
    if ((int)i == ignoreIdx) continue;
    if (strcmp(customEffects[i].id, id) == 0) return (int)i;
  }
  return -1;
}

static void ensureUniqueCustomId(char* idBuf, size_t bufSize, int ignoreIdx = -1) {
  if (idBuf[0] != '\0' && findCustomEffectById(idBuf, ignoreIdx) < 0) return;
  for (uint16_t attempt = 0; attempt < 256; attempt++) {
    snprintf(idBuf, bufSize, "ce_%lu_%u", (unsigned long)millis(), (unsigned)(customIdSeq++));
    if (findCustomEffectById(idBuf, ignoreIdx) < 0) return;
  }
}

static void applyRgbColorMask(int& r, int& g, int& b) {
  switch (rgbColorMode) {
    case RGB_COLOR_R:  g = 0; b = 0; break;
    case RGB_COLOR_G:  r = 0; b = 0; break;
    case RGB_COLOR_B:  r = 0; g = 0; break;
    case RGB_COLOR_RG: b = 0; break;
    case RGB_COLOR_RB: g = 0; break;
    case RGB_COLOR_GB: r = 0; break;
    case RGB_COLOR_RGB:
    default: break;
  }
}

static void driveRgbPinsDigitalChannelStates(int r, int g, int b) {
  digitalWrite(RED_PIN,   (r >= (int)pwmThreshold) ? LOW : HIGH);
  digitalWrite(GREEN_PIN, (g >= (int)pwmThreshold) ? LOW : HIGH);
  digitalWrite(BLUE_PIN,  (b >= (int)pwmThreshold) ? LOW : HIGH);
}

static void driveRgbPinsPwmActive(uint16_t rDuty, uint16_t gDuty, uint16_t bDuty) {
  analogWrite(RED_PIN,   PWM_MAX - constrain(rDuty, (uint16_t)0, (uint16_t)PWM_MAX));
  analogWrite(GREEN_PIN, PWM_MAX - constrain(gDuty, (uint16_t)0, (uint16_t)PWM_MAX));
  analogWrite(BLUE_PIN,  PWM_MAX - constrain(bDuty, (uint16_t)0, (uint16_t)PWM_MAX));
}

void writePCF(uint8_t v) {
  Wire.beginTransmission(PCF_ADDR);
  Wire.write(v);
  pcfOnline = (Wire.endTransmission() == 0);
}

void applyMask(uint16_t mask, bool force = false) {
  uint16_t masked = mask & enabledChannelMask;
  if (!force && masked == lastHwMask) return;
  lastHwMask = masked;
  ledMask = masked;
  for (uint8_t i = 0; i < 12; i++) {
    ledsState[i] = (ledMask & (1U << i)) != 0;
  }
  uint8_t p = 0xFF;
  for (uint8_t i = 0; i < 8; i++) {
    if (ledMask & (1U << i)) p &= ~(uint8_t)(1U << i);
  }
  writePCF(p);
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(extraPins[i], (ledMask & (1U << (i + 8))) ? LOW : HIGH);
  }
}

void setRGB(int r, int g, int b, bool force = false) {
  r = constrain(r, 0, 255);
  g = constrain(g, 0, 255);
  b = constrain(b, 0, 255);
  rgbR = r; rgbG = g; rgbB = b;

  if (!force && r == lastHwR && g == lastHwG && b == lastHwB && (uint8_t)rgbPwmMode == lastHwPwmMode) {
    return;
  }
  lastHwR = r; lastHwG = g; lastHwB = b;
  lastHwPwmMode = (uint8_t)rgbPwmMode;

  if (rgbPwmMode == RGB_PWM_OFF) {
    driveRgbPinsDigitalChannelStates(r, g, b);
    return;
  }
  driveRgbPinsPwmActive(rgb8ToPwm10(r, PWM_MAX),
                        rgb8ToPwm10(g, PWM_MAX),
                        rgb8ToPwm10(b, PWM_MAX));
}

void applyCurrentRgbOutput() {
  uint8_t safeMaster = constrain(masterBright, (uint8_t)0, (uint8_t)100);

  if (calibTest.active) {
    int inR = calibTest.testR;
    int inG = calibTest.testG;
    int inB = calibTest.testB;
    bool presetOverride = calibTest.testIsPreset;
    if (presetOverride && !rgbCalib.enabled &&
        calibTest.testPresetIndex >= 0 && calibTest.testPresetIndex < (int8_t)CALIB_BUILTIN_PRESET_COUNT) {
      inR = CALIB_PRESET_DEFAULTS[calibTest.testPresetIndex][0];
      inG = CALIB_PRESET_DEFAULTS[calibTest.testPresetIndex][1];
      inB = CALIB_PRESET_DEFAULTS[calibTest.testPresetIndex][2];
    }
    int r = 0, g = 0, b = 0;
    applyRgbCalibrationPipeline(inR, inG, inB, rgbCalib, presetOverride, (float)safeMaster * 0.01f, r, g, b);
    applyRgbColorMask(r, g, b);
    setRGB(r, g, b);
    return;
  }

  if (rgbOutputStopped || !rgbEnabled) {
    setRGB(0, 0, 0);
    return;
  }
  RgbEngineState& o = rgbEnginesState[0];
  uint8_t safeBright = constrain(o.bright, (uint8_t)0, (uint8_t)100);
  float scaleFactor = ((float)safeBright * 0.01f) * ((float)safeMaster * 0.01f);
  int r = 0, g = 0, b = 0;
  applyRgbCalibrationPipeline(o.color[0], o.color[1], o.color[2], rgbCalib, false, scaleFactor, r, g, b);
  applyRgbColorMask(r, g, b);
  setRGB(r, g, b);
}

void startCalibrationTest(uint8_t r, uint8_t g, uint8_t b, bool isPreset, int8_t presetIndex) {
  if (!calibTest.active) {
    calibTest.wasAutoRun = plCfg.autoRun;
    calibTest.wasRunning = rgbEnginesState[0].running;
    calibTest.wasPaused = rgbEnginesState[0].paused;
    calibTest.wasOutputStopped = rgbOutputStopped;
    calibTest.prevOpMode = rgbOpMode;
    calibTest.prevEffect = rgbEnginesState[0].effect;
    calibTest.prevCustomIdx = activeCustomEffectIdx;
    calibTest.prevManual[0] = rgbEnginesState[0].manual[0];
    calibTest.prevManual[1] = rgbEnginesState[0].manual[1];
    calibTest.prevManual[2] = rgbEnginesState[0].manual[2];
    calibTest.active = true;
  }
  calibTest.testR = r;
  calibTest.testG = g;
  calibTest.testB = b;
  calibTest.testIsPreset = isPreset;
  calibTest.testPresetIndex = presetIndex;
  applyCurrentRgbOutput();
}

void stopCalibrationTest() {
  if (!calibTest.active) return;
  calibTest.active = false;
  plCfg.autoRun = calibTest.wasAutoRun;
  rgbOpMode = calibTest.prevOpMode;
  activeCustomEffectIdx = calibTest.prevCustomIdx;
  rgbEnginesState[0].effect = calibTest.prevEffect;
  rgbEnginesState[0].running = calibTest.wasRunning;
  rgbEnginesState[0].paused = calibTest.wasPaused;
  rgbEnginesState[0].manual[0] = calibTest.prevManual[0];
  rgbEnginesState[0].manual[1] = calibTest.prevManual[1];
  rgbEnginesState[0].manual[2] = calibTest.prevManual[2];
  rgbOutputStopped = calibTest.wasOutputStopped;
  if (rgbOpMode == RGB_MODE_CUSTOM && activeCustomEffectIdx >= 0) {
    customStepStartMs = millis();
  }
  applyCurrentRgbOutput();
}

void selectRgbEffect(uint8_t target, uint16_t effectId) {
  if (target > 1) target = 0;
  if (effectId >= EFFECT_COUNT) effectId = 0;
  browsedRgbEffect = effectId;
  RgbEngineState& o = rgbEnginesState[target];
  if (o.running && o.fadeMs > 0U) {
    o.transFrom[0] = o.color[0];
    o.transFrom[1] = o.color[1];
    o.transFrom[2] = o.color[2];
    o.transStart = millis();
    o.transDuration = o.fadeMs;
    o.transMode = 0;
    o.hasTransition = true;
  }
  o.effect = (int16_t)effectId;
  o.phase = (o.direction < 0) ? 100.0f : 0.0f;
  o.repeatsDone = 0;
  o.inDelay = false;
  uint8_t c[3];
  colorForEffect(effectId, o.phase, c);
  if (!o.hasTransition) {
    o.color[0] = c[0]; o.color[1] = c[1]; o.color[2] = c[2];
    o.smoothed[0] = (float)c[0]; o.smoothed[1] = (float)c[1]; o.smoothed[2] = (float)c[2];
  }
  if (o.running && target == 0) applyCurrentRgbOutput();
}

void setEngineEffect(uint8_t target, int16_t effectId, bool startNow = true) {
  if (target > 1) target = 0;
  RgbEngineState& o = rgbEnginesState[target];
  o.paused = false;
  o.repeatsDone = 0;
  o.inDelay = false;
  if (effectId < 0) {
    o.effect = -1;
    o.running = false;
    o.hasTransition = false;
    o.color[0] = o.manual[0]; o.color[1] = o.manual[1]; o.color[2] = o.manual[2];
    o.smoothed[0] = (float)o.manual[0]; o.smoothed[1] = (float)o.manual[1]; o.smoothed[2] = (float)o.manual[2];
  } else {
    rgbOutputStopped = false;
    uint16_t eid = (uint16_t)effectId;
    if (eid >= EFFECT_COUNT) eid = 0;
    browsedRgbEffect = eid;
    if (o.fadeMs > 0U && !o.hasTransition) {
      o.transFrom[0] = o.color[0];
      o.transFrom[1] = o.color[1];
      o.transFrom[2] = o.color[2];
      o.transStart = millis();
      o.transDuration = o.fadeMs;
      o.transMode = 0;
      o.hasTransition = true;
    }
    o.effect = (int16_t)eid;
    o.phase = (o.direction < 0) ? 100.0f : 0.0f;
    o.running = startNow;
    uint8_t c[3];
    colorForEffect(eid, o.phase, c);
    if (!o.hasTransition) {
      o.color[0] = c[0]; o.color[1] = c[1]; o.color[2] = c[2];
      o.smoothed[0] = (float)c[0]; o.smoothed[1] = (float)c[1]; o.smoothed[2] = (float)c[2];
    }
  }
  if (target == 0) applyCurrentRgbOutput();
}

static inline int wrap12(int idx) {
  int r = idx % 12;
  return (r < 0) ? (r + 12) : r;
}

void stepChaserPattern(uint16_t mode, uint8_t density, uint8_t brightnessPct) {
  if (mode >= CHASER_COUNT) mode = 0;
  bool nextLeds[12] = { false };
  uint8_t d = constrain(density, (uint8_t)1, (uint8_t)10);
  uint8_t fam = (uint8_t)(mode % 50U);
  int pos = wrap12((int)chaserPosition);
  uint32_t step = chaserStepCounter++;

  switch (fam) {
    case 0: { uint8_t w = (uint8_t)(1U + (d % 4U)); for (uint8_t j = 0; j < w; j++) nextLeds[wrap12(pos + (int)j)] = true; chaserPosition = (int16_t)wrap12(pos + 1); break; }
    case 1: { uint8_t w = (uint8_t)(1U + (d % 4U)); for (uint8_t j = 0; j < w; j++) nextLeds[wrap12(pos - (int)j)] = true; chaserPosition = (int16_t)wrap12(pos - 1); break; }
    case 2: { nextLeds[wrap12(pos)] = true; int np = pos + (int)chaserDir; if (np >= 11) { np = 11; chaserDir = -1; } else if (np <= 0) { np = 0; chaserDir = 1; } chaserPosition = (int16_t)np; break; }
    case 3: { uint8_t tr = (uint8_t)min<int>(11, (int)d); for (uint8_t j = 0; j < tr; j++) if (j < 2U || (((int)step + (int)j) & 1) == 0) nextLeds[wrap12(pos - (int)j)] = true; chaserPosition = (int16_t)wrap12(pos + 1); break; }
    case 4: { int off = 3 + (int)(d % 6U); nextLeds[wrap12(pos)] = true; nextLeds[wrap12(pos + off)] = true; chaserPosition = (int16_t)wrap12(pos + 1); break; }
    case 5: { uint8_t grp = (uint8_t)(1U + ((d / 3U) % 4U)); uint8_t pg = (uint8_t)(step & 1U); for (int i = 0; i < 12; i++) if ((((uint8_t)(i / (int)grp)) & 1U) == pg) nextLeds[i] = true; chaserPosition = (int16_t)wrap12(pos + 1); break; }
    case 6: { float c = 5.5f + 5.5f * sinf((float)step * 0.18f); float hw = 0.7f + 0.35f * (float)d; for (int i = 0; i < 12; i++) if (fabsf((float)i - c) <= hw) nextLeds[i] = true; chaserPosition = (int16_t)wrap12((int)lroundf(c)); break; }
    case 7: { uint8_t cnt = (uint8_t)constrain((int)d / 2 + 1, 1, 8); for (uint8_t j = 0; j < cnt; j++) { uint32_t h = (step * 1103515245UL + (uint32_t)j * 2654435761UL + (uint32_t)mode * 977UL) >> 16; nextLeds[h % 12U] = true; } chaserPosition = (int16_t)wrap12(pos + 1); break; }
    case 8: { int fc = (int)(step % 13U); for (int i = 0; i < fc; i++) nextLeds[i] = true; chaserPosition = (int16_t)wrap12(fc); break; }
    case 9: { for (int j = 0; j < 2; j++) nextLeds[wrap12(pos + j)] = true; int np = pos + (int)chaserDir; if (np > 10) { np = 10; chaserDir = -1; } else if (np < 0) { np = 0; chaserDir = 1; } chaserPosition = (int16_t)np; break; }
    case 10: { nextLeds[pos] = true; int np = pos + (int)chaserDir; if (np >= 11) { np = 11; chaserDir = -1; } else if (np <= 0) { np = 0; chaserDir = 1; } chaserPosition = (int16_t)np; break; }
    case 11: { if ((step & 1U) == 0U) for (int i = 0; i < 12; i++) nextLeds[i] = true; chaserPosition = (int16_t)wrap12(pos + 1); break; }
    case 12: { int pA = wrap12((int)step), pB = wrap12(11 - (int)step), tL = 1 + (int)(d / 3U); for (int j = 0; j < tL; j++) { nextLeds[wrap12(pA - j)] = true; nextLeds[wrap12(pB + j)] = true; } chaserPosition = (int16_t)pA; break; }
    case 13: { int sp = (int)(step % 6U); for (int j = 0; j <= sp; j++) { nextLeds[6 + j] = true; nextLeds[5 - j] = true; } chaserPosition = (int16_t)wrap12(6 + sp); break; }
    case 14: { int inw = (int)(step % 6U), sp = 1 + (int)(d / 5U); for (int j = 0; j < sp; j++) { nextLeds[wrap12(inw + j)] = true; nextLeds[wrap12(11 - inw - j)] = true; } chaserPosition = (int16_t)wrap12(inw); break; }
    case 15: { for (int k = 0; k < 3; k++) nextLeds[wrap12(pos + k * 4)] = true; chaserPosition = (int16_t)wrap12(pos + 1); break; }
    case 16: { uint32_t h = (step * 48271UL + (uint32_t)mode * 131UL) % 12UL; nextLeds[h] = true; chaserPosition = (int16_t)h; break; }
    case 17: { int len = max(2, (int)d); for (int j = 0; j < len; j++) if (j == 0 || (j & 1) == 0) nextLeds[wrap12(pos - j)] = true; chaserPosition = (int16_t)wrap12(pos + 1); break; }
    case 18: { int lp = wrap12((int)step) % 6, rp = 6 + (wrap12((int)step + 2) % 6); nextLeds[lp] = true; nextLeds[rp] = true; chaserPosition = (int16_t)lp; break; }
    case 19: { int c24 = (int)(step % 24U), ac = (c24 <= 12) ? c24 : (24 - c24); for (int i = 0; i < ac; i++) nextLeds[i] = true; chaserPosition = (int16_t)wrap12(ac); break; }
    case 20: { bool op = (step & 1U) == 1U; for (int i = 0; i < 12; i++) if (((i & 1) == 1) == op) nextLeds[i] = true; chaserPosition = (int16_t)(op ? 1 : 0); break; }
    case 21: { int piv = wrap12((int)step), rs = (int)min<uint8_t>(4, (uint8_t)(1U + d / 3U)); for (int j = -rs; j <= rs; j++) nextLeds[wrap12(piv + j)] = true; chaserPosition = (int16_t)piv; break; }
    case 22: { for (int j = 0; j < 2; j++) nextLeds[wrap12(pos + j * (int)chaserDir)] = true; int np = pos + (int)chaserDir; if (np >= 11) { np = 11; chaserDir = -1; } else if (np <= 0) { np = 0; chaserDir = 1; } chaserPosition = (int16_t)np; break; }
    case 23: { int hb = constrain((int)lroundf(2.5f + 2.5f * sinf((float)step * 0.28f)), 0, 5); for (int i = 5 - hb; i <= 6 + hb; i++) nextLeds[i] = true; chaserPosition = (int16_t)wrap12(6 + hb); break; }
    case 24: { int st = (int)(step % 6U); for (int i = 0; i < 12; i++) if (((i + st) & 3) == 0) nextLeds[i] = true; chaserPosition = (int16_t)wrap12(st * 2); break; }
    case 25: { int q = (int)(step % 24U), x = (q < 12) ? q : 23 - q, y = 11 - x; nextLeds[(step / 11U) & 1U ? y : x] = true; nextLeds[(step / 11U) & 1U ? x : y] = ((step & 1U) == 0U); chaserPosition = (int16_t)x; break; }
    case 26: { int ph = (int)(step % 4U); for (int i = 0; i < 12; i++) if ((i % 3) == ph % 3) nextLeds[i] = true; chaserPosition = (int16_t)ph; break; }
    case 27: { int r = (int)(step % 7U); if (r > 3) r = 6 - r; nextLeds[5 - r] = true; nextLeds[6 + r] = true; chaserPosition = (int16_t)(6 + r); break; }
    case 28: { int r = (int)(step % 7U); if (r > 5) r = 10 - r; nextLeds[r] = true; nextLeds[11 - r] = true; chaserPosition = (int16_t)r; break; }
    case 29: { int q = (int)(step & 3U); nextLeds[q * 3] = true; nextLeds[11 - q * 3] = true; chaserPosition = (int16_t)(q * 3); break; }
    case 30: { uint32_t a = (step * 1664525UL + 1013904223UL) % 12UL; uint32_t b = (a + 1U + (step * 7U) % 11U) % 12UL; nextLeds[a] = true; nextLeds[b] = true; chaserPosition = (int16_t)a; break; }
    case 31: { for (int k = 0; k < 3; k++) { int q = (int)((step + k * 4U) % 22U); nextLeds[(q < 11) ? q : 21 - q] = true; } chaserPosition = (int16_t)((step % 22U < 11U) ? step % 22U : 21U - step % 22U); break; }
    case 32: { int r = (int)(step % 7U); if (r > 5) r = 10 - r; nextLeds[5 - r] = true; nextLeds[6 + r] = true; if (r > 1) { nextLeds[5 - r + 1] = true; nextLeds[6 + r - 1] = true; } chaserPosition = (int16_t)(6 + r); break; }
    case 33: { int r = 5 - (int)(step % 6U); nextLeds[r] = true; nextLeds[11 - r] = true; nextLeds[r + 1] = true; nextLeds[10 - r] = true; chaserPosition = (int16_t)r; break; }
    case 34: { int q = (int)(step % 24U), a = (q < 12) ? q : 23 - q, b = 11 - a; nextLeds[a] = true; nextLeds[b] = true; nextLeds[wrap12(a + 1)] = true; chaserPosition = (int16_t)a; break; }
    case 35: { int q = (int)((step / 3U) % 12U); nextLeds[q] = true; nextLeds[wrap12(q - 1)] = true; chaserPosition = (int16_t)q; break; }
    case 36: { int n = (int)(step % 13U); for (int i = 0; i < n; i++) nextLeds[i] = true; chaserPosition = (int16_t)wrap12(n); break; }
    case 37: { int n = (int)(step % 13U); for (int i = 0; i < n; i++) nextLeds[11 - i] = true; chaserPosition = (int16_t)wrap12(11 - n); break; }
    case 38: { int ph = (int)(step & 3U); for (int i = 0; i < 12; i++) if (((i / 3) & 1) == (ph & 1)) nextLeds[i] = true; chaserPosition = (int16_t)(ph * 3); break; }
    case 39: { int a = (int)(step % 12U); for (int j = 0; j < 3; j++) { nextLeds[wrap12(a + j)] = true; nextLeds[wrap12(a + 6 + j)] = true; } chaserPosition = (int16_t)a; break; }
    case 40: { int q = (int)(step % 12U); nextLeds[q] = true; nextLeds[11 - q] = true; chaserPosition = (int16_t)q; break; }
    case 41: { int a = (int)(step % 12U), x = (a < 6) ? a : 11 - a, y = 6 + ((a < 6) ? (5 - a) : (a - 6)); nextLeds[x] = true; nextLeds[y] = true; chaserPosition = (int16_t)x; break; }
    case 42: { int ph = (int)(step % 3U); for (int i = 0; i < 12; i++) if ((i % 3) == ph) nextLeds[i] = true; chaserPosition = (int16_t)ph; break; }
    case 43: { int r = (int)(step % 6U); nextLeds[5 - r] = true; nextLeds[6 + r] = true; if ((step / 6U) & 1U) { nextLeds[5 + r] = true; nextLeds[6 - r] = true; } chaserPosition = (int16_t)r; break; }
    case 44: { int a = (int)(step % 12U); nextLeds[a] = true; nextLeds[wrap12(a + 1)] = true; chaserPosition = (int16_t)a; break; }
    case 45: { for (int j = 0; j < 3; j++) { uint32_t h = (step * 747796405UL + (uint32_t)j * 2891336453UL + 1U) % 12UL; nextLeds[h] = true; } chaserPosition = (int16_t)(step % 12U); break; }
    case 46: { int a = (int)(step % 12U); for (int j = 0; j < 5; j++) nextLeds[wrap12(a - j)] = true; chaserPosition = (int16_t)a; break; }
    case 47: { int q = (int)(step % 14U), a = (q < 7) ? q : 13 - q; for (int j = 0; j < 6; j++) if (a + j < 12) nextLeds[a + j] = true; chaserPosition = (int16_t)a; break; }
    case 48: { int a = (int)((step >> 1) % 12U); nextLeds[a] = true; chaserPosition = (int16_t)a; break; }
    case 49:
    default: { int ph = (int)(step % 5U); for (int j = 0; j < 5; j++) nextLeds[wrap12(ph * 2 + j * 3)] = true; chaserPosition = (int16_t)ph; break; }
  }

  if (brightnessPct < 35 && (step & 1U) == 1U) {
    applyMask(0);
    return;
  }
  uint8_t channelList[12];
  uint8_t channelCount = 0;
  for (uint8_t i = 0; i < 12; i++) {
    if (enabledChannelMask & (1U << i)) channelList[channelCount++] = i;
  }
  if (channelCount == 0) { applyMask(0); return; }
  uint16_t mask = 0;
  for (uint8_t i = 0; i < 12; i++) {
    if (nextLeds[i]) {
      uint8_t mapped = (channelCount == 1) ? 0 : (uint8_t)(((uint16_t)i * (channelCount - 1U) + 5U) / 11U);
      mask |= (uint16_t)(1U << channelList[mapped]);
    }
  }
  applyMask(mask);
}

void startChaserImmediate(uint16_t effect, uint16_t intervalMs) {
  chaserEffect = (uint16_t)constrain((int)effect, 0, (int)CHASER_COUNT - 1);
  chaserInterval = (uint16_t)constrain((int)intervalMs, 35, 1000);
  chaserPosition = (strcmp(plCfg.chDirection, "reverse") == 0) ? 11 : 0;
  chaserDir = (strcmp(plCfg.chDirection, "reverse") == 0) ? -1 : 1;
  chaserStepCounter = 0;
  customChaserRunning = false;
  activeCustomChaser = -1;
  chaserEnabled = true;
  lastChaser = millis();
  stepChaserPattern(chaserEffect, plCfg.chDensity, plCfg.chBrightness);
}

void stopChaserImmediate(bool clearPhysicalOutput = true) {
  chaserEnabled = false;
  customChaserRunning = false;
  activeCustomChaser = -1;
  if (clearPhysicalOutput) applyMask(0);
}

void startCustomSequence(int8_t idx) {
  if (idx < 0 || idx >= (int8_t)customEffectCount || customEffects[idx].stepCount == 0) return;
  const CustomRgbEffect& ce = customEffects[idx];
  rgbOutputStopped = false;
  activeCustomEffectIdx = idx;
  customStepIdx = (ce.direction < 0 && ce.stepCount > 0) ? (uint8_t)(ce.stepCount - 1U) : 0U;
  customStepStartMs = millis();
  customPausedElapsedMs = 0;
  customRepeatsDone = 0;
  customInDelay = false;
  customDelayStartMs = 0;
  customPrevColor[0] = rgbEnginesState[0].color[0];
  customPrevColor[1] = rgbEnginesState[0].color[1];
  customPrevColor[2] = rgbEnginesState[0].color[2];

  rgbOpMode = RGB_MODE_CUSTOM;
  plCfg.autoRun = false;

  RgbEngineState& o = rgbEnginesState[0];
  o.effect = -1;
  o.running = true;
  o.paused = false;
  o.bright = ce.brightness;
  o.speed = ce.speed;
  o.direction = ce.direction;
  o.repeatCount = ce.repeatCount;
  o.fadeMs = ce.fadeMs;
  o.delayMs = ce.delayMs;
  rgbPwmMode = ce.pwmMode;
  rgbColorMode = ce.colorMode;

  rgbLayerCfg.enabled = ce.layerEnabled;
  rgbLayerCfg.secondaryEffect = (ce.layerSecondary < EFFECT_COUNT) ? ce.layerSecondary : 7U;
  rgbLayerCfg.blendMode = constrain(ce.layerBlend, (uint8_t)0, (uint8_t)4);
  rgbLayerCfg.intensity = constrain(ce.layerIntensity, (uint8_t)0, (uint8_t)100);
  rgbLayerCfg.speed = constrain(ce.layerSpeed, (uint8_t)1, (uint8_t)100);

  const CustomStep& st = ce.steps[customStepIdx];
  float stepBright = (float)st.brightness * 0.01f;
  uint8_t initCol[3] = {
    (uint8_t)lroundf((float)st.color[0] * stepBright * ((st.chMask & 1U) ? 1.0f : 0.0f)),
    (uint8_t)lroundf((float)st.color[1] * stepBright * ((st.chMask & 2U) ? 1.0f : 0.0f)),
    (uint8_t)lroundf((float)st.color[2] * stepBright * ((st.chMask & 4U) ? 1.0f : 0.0f))
  };
  if (st.transition == 0U && ((st.fadeMs > 0U) || (ce.fadeMs > 0U))) {
    o.color[0] = customPrevColor[0]; o.color[1] = customPrevColor[1]; o.color[2] = customPrevColor[2];
  } else {
    o.color[0] = initCol[0]; o.color[1] = initCol[1]; o.color[2] = initCol[2];
  }
  customLastRendered[0] = o.color[0];
  customLastRendered[1] = o.color[1];
  customLastRendered[2] = o.color[2];
  applyCurrentRgbOutput();
  persistDirty = true;
}

void stopCustomSequence() {
  activeCustomEffectIdx = -1;
  customRepeatsDone = 0;
  customInDelay = false;
  customPausedElapsedMs = 0;
  if (rgbOpMode == RGB_MODE_CUSTOM) {
    rgbOpMode = rgbLayerCfg.enabled ? RGB_MODE_LAYER : RGB_MODE_NORMAL;
  }
}

uint16_t computePlaylistSpeed(bool isRgb, uint16_t stepIdx) {
  if (isRgb) {
    if (strcmp(plCfg.rgbSpeedMode, "manual") == 0) return constrain(plCfg.rgbSpeed, (uint8_t)1, (uint8_t)100);
    if (strcmp(plCfg.rgbSpeedMode, "random") == 0) return (uint16_t)random(1, 101);
    uint16_t span = max((uint16_t)2, rgbQueueLen);
    float cycle = (float)(stepIdx % (span * 2U)) / (float)(span * 2U);
    float tri = (cycle < 0.5f) ? (cycle * 2.0f) : (1.0f - cycle) * 2.0f;
    return (uint16_t)lroundf(1.0f + tri * 99.0f);
  } else {
    if (strcmp(plCfg.chSpeedMode, "manual") == 0) return constrain(plCfg.chSpeedMs, (uint16_t)35, (uint16_t)1000);
    if (strcmp(plCfg.chSpeedMode, "random") == 0) return (uint16_t)random(35, 1001);
    uint16_t span = max((uint16_t)2, chaserQueueLen);
    float cycle = (float)(stepIdx % (span * 2U)) / (float)(span * 2U);
    float tri = (cycle < 0.5f) ? (cycle * 2.0f) : (1.0f - cycle) * 2.0f;
    return (uint16_t)lroundf(35.0f + tri * 965.0f);
  }
}

void rebuildExecutionOrder() {
  orderRgbLen = rgbQueueLen;
  memcpy(orderRgb, rgbQueue, rgbQueueLen * sizeof(uint16_t));
  orderChLen = chaserQueueLen;
  memcpy(orderCh, chaserQueue, chaserQueueLen * sizeof(uint16_t));

  if (strcmp(plCfg.playlistOrder, "shuffle") == 0) {
    for (int i = (int)orderRgbLen - 1; i > 0; i--) {
      int j = random(0, i + 1);
      uint16_t tmp = orderRgb[i]; orderRgb[i] = orderRgb[j]; orderRgb[j] = tmp;
    }
    for (int i = (int)orderChLen - 1; i > 0; i--) {
      int j = random(0, i + 1);
      uint16_t tmp = orderCh[i]; orderCh[i] = orderCh[j]; orderCh[j] = tmp;
    }
  }
}

void stopPlaylistEngine(bool markDirty = true) {
  plCfg.autoRun = false;
  rgbOutputStopped = true;
  setRGB(0, 0, 0);
  if (rgbOpMode == RGB_MODE_PLAYLIST) rgbOpMode = RGB_MODE_NORMAL;
  stopChaserImmediate(true);
  rgbEnginesState[0].running = false;
  rgbEnginesState[1].running = false;
  if (markDirty) persistDirty = true;
}

void applyPlaylistStep(uint16_t stepIdx) {
  bool useR = (strcmp(plCfg.playMode, "chaser") != 0) && (orderRgbLen > 0);
  bool useC = (strcmp(plCfg.playMode, "rgb") != 0) && (orderChLen > 0);
  if (!useR && !useC) { stopPlaylistEngine(true); return; }

  uint16_t maxSteps = max(useR ? orderRgbLen : (uint16_t)0, useC ? orderChLen : (uint16_t)0);
  if (maxSteps == 0) { stopPlaylistEngine(true); return; }

  if (stepIdx >= maxSteps) {
    if (strcmp(plCfg.loopMode, "loop") != 0) { stopPlaylistEngine(true); return; }
    stepIdx = 0;
  }

  playStepIndex = stepIdx;
  stepStartMs = millis();

  if (useR) {
    uint16_t rId = orderRgb[stepIdx % orderRgbLen];
    RgbEngineState& o = rgbEnginesState[0];
    if (rId >= EFFECT_COUNT) {
      int customIndex = (int)rId - (int)EFFECT_COUNT;
      if (customIndex >= 0 && customIndex < (int)customEffectCount && customEffects[customIndex].stepCount > 0) {
        const CustomRgbEffect& ce = customEffects[customIndex];
        activeCustomEffectIdx = (int8_t)customIndex;
        customStepIdx = (ce.direction < 0 && ce.stepCount) ? (uint8_t)(ce.stepCount - 1U) : 0U;
        customStepStartMs = millis();
        customPausedElapsedMs = 0;
        customRepeatsDone = 0;
        customInDelay = false;
        customPrevColor[0] = o.color[0]; customPrevColor[1] = o.color[1]; customPrevColor[2] = o.color[2];
        rgbOutputStopped = false;
        rgbOpMode = RGB_MODE_CUSTOM;
        o.effect = -1; o.running = true; o.paused = false;
        o.speed = ce.speed; o.bright = ce.brightness; o.direction = ce.direction;
        o.fadeMs = ce.fadeMs; o.delayMs = ce.delayMs; o.repeatCount = ce.repeatCount;
        rgbPwmMode = ce.pwmMode; rgbColorMode = ce.colorMode;
        rgbLayerCfg.enabled = ce.layerEnabled;
        rgbLayerCfg.secondaryEffect = (ce.layerSecondary < EFFECT_COUNT) ? ce.layerSecondary : 7U;
        rgbLayerCfg.blendMode = ce.layerBlend; rgbLayerCfg.intensity = ce.layerIntensity; rgbLayerCfg.speed = ce.layerSpeed;
        const CustomStep& first = ce.steps[customStepIdx];
        o.color[0] = first.color[0]; o.color[1] = first.color[1]; o.color[2] = first.color[2];
        applyCurrentRgbOutput();
      } else {
        stopCustomSequence();
        setEngineEffect(0, 0, true);
      }
    } else {
      if (activeCustomEffectIdx >= 0) stopCustomSequence();
      uint16_t effId = rId;
      if (strcmp(plCfg.rgbMode, "nonsync") == 0) effId = (rId + plCfg.rgbOffset) % EFFECT_COUNT;
      o.transFrom[0] = o.color[0]; o.transFrom[1] = o.color[1]; o.transFrom[2] = o.color[2];
      o.transStart = millis();
      o.transDuration = (o.fadeMs > 0U) ? o.fadeMs : 650U;
      o.transMode = (strcmp(plCfg.transition, "Instant") == 0) ? 1 : ((strcmp(plCfg.transition, "Fade") == 0) ? 2 : 0);
      o.hasTransition = true;
      o.speed = (uint8_t)computePlaylistSpeed(true, stepIdx);
      o.bright = plCfg.rgbBright;
      o.smooth = plCfg.rgbSmooth;
      rgbOpMode = RGB_MODE_PLAYLIST;
      setEngineEffect(0, (int16_t)effId, true);
    }
  } else {
    rgbEnginesState[0].running = false;
  }

  if (useC) {
    const uint16_t chId = orderCh[stepIdx % orderChLen];
    if (chId >= CHASER_COUNT) {
      const uint16_t customIdx = chId - CHASER_COUNT;
      chaserEnabled = false;
      if (customIdx < customChaserCount && customChasers[customIdx].stepCount) {
        activeCustomChaser = (int8_t)customIdx;
        activeCustomChaserStep = 0;
        customChaserStepStarted = millis();
        customChaserRunning = true;
        applyMask(customChasers[customIdx].steps[0].mask);
      } else {
        customChaserRunning = false; activeCustomChaser = -1; applyMask(0);
      }
    } else {
      customChaserRunning = false; activeCustomChaser = -1;
      chaserEffect = chId;
      chaserInterval = computePlaylistSpeed(false, stepIdx);
      chaserPosition = (strcmp(plCfg.chDirection, "reverse") == 0) ? 11 : 0;
      chaserDir = (strcmp(plCfg.chDirection, "reverse") == 0) ? -1 : 1;
      chaserStepCounter = 0;
      chaserEnabled = true;
      lastChaser = millis();
      stepChaserPattern(chaserEffect, plCfg.chDensity, plCfg.chBrightness);
    }
  } else {
    customChaserRunning = false; activeCustomChaser = -1;
    stopChaserImmediate(true);
  }
}

void startPlaylistFromBeginning(const char* modeStr) {
  if (modeStr && modeStr[0] != '\0') strlcpy(plCfg.playMode, modeStr, sizeof(plCfg.playMode));
  bool hasR = rgbQueueLen > 0, hasC = chaserQueueLen > 0;
  if ((strcmp(plCfg.playMode, "both") == 0 && !hasR && !hasC) ||
      (strcmp(plCfg.playMode, "rgb") == 0 && !hasR) ||
      (strcmp(plCfg.playMode, "chaser") == 0 && !hasC)) {
    plCfg.autoRun = false;
    persistDirty = true;
    return;
  }
  stopCustomSequence();
  rgbOpMode = RGB_MODE_PLAYLIST;
  rebuildExecutionOrder();
  plCfg.autoRun = true;
  persistDirty = true;
  applyPlaylistStep(0);
}

bool saveCustomEffectsToFlash() {
  if (!fsReady) { strlcpy(lastStorageError, "LittleFS not mounted", sizeof(lastStorageError)); return false; }
  File f = LittleFS.open(CUSTOM_EFFECTS_TMP_FILE, "w");
  if (!f) { strlcpy(lastStorageError, "Failed opening custom effects temp file for write", sizeof(lastStorageError)); return false; }
  size_t w = 0;
  w += f.print(F("{\"version\":2,\"effects\":["));
  for (uint8_t i = 0; i < customEffectCount; i++) {
    if (i > 0) w += f.write(',');
    writeCustomEffectJson(f, customEffects[i]);
    yield();
  }
  w += f.print(F("]}"));
  f.flush();
  size_t sz = f.size();
  f.close();
  if (w == 0 || sz < 20) {
    LittleFS.remove(CUSTOM_EFFECTS_TMP_FILE);
    strlcpy(lastStorageError, "LittleFS write returned 0 bytes for custom effects", sizeof(lastStorageError));
    return false;
  }
  return commitTmpFile(CUSTOM_EFFECTS_TMP_FILE, CUSTOM_EFFECTS_FILE, "custom effects");
}

static bool parseCustomEffectObject(JsonObject obj, CustomRgbEffect& ce) {
  JsonArray steps = obj["steps"].as<JsonArray>();
  if (steps.isNull() || steps.size() == 0) return false;
  memset(&ce, 0, sizeof(ce));
  strlcpy(ce.id, obj["id"] | "", sizeof(ce.id));
  strlcpy(ce.name, obj["name"] | "Custom Effect", sizeof(ce.name));
  size_t len = strlen(ce.name);
  while (len > 0 && (ce.name[len - 1] == ' ' || ce.name[len - 1] == '\t')) ce.name[--len] = '\0';
  if (ce.name[0] == '\0') strlcpy(ce.name, "Custom Effect", sizeof(ce.name));

  ce.speed = (uint8_t)constrain((int)(obj["speed"] | 50), 1, 100);
  ce.brightness = (uint8_t)constrain((int)(obj["brightness"] | 100), 0, 100);
  ce.direction = ((int)(obj["direction"] | 1) < 0) ? -1 : 1;
  ce.repeatCount = (uint16_t)constrain((int)(obj["repeatCount"] | 0), 0, 999);
  ce.fadeMs = (uint16_t)constrain((int)(obj["fadeMs"] | 400), 0, 5000);
  ce.delayMs = (uint16_t)constrain((int)(obj["delayMs"] | 0), 0, 5000);
  ce.pwmMode = parseRgbPwmMode(obj["pwmMode"] | "AUTO");
  ce.colorMode = parseRgbColorMode(obj["colorMode"] | "RGB");

  JsonObject lyr = obj["layer"].as<JsonObject>();
  if (!lyr.isNull()) {
    ce.layerEnabled = lyr["enabled"] | false;
    ce.layerSecondary = (uint16_t)constrain((int)(lyr["secondaryEffect"] | 7), 0, (int)EFFECT_COUNT - 1);
    ce.layerBlend = (uint8_t)constrain((int)(lyr["blendMode"] | 0), 0, 4);