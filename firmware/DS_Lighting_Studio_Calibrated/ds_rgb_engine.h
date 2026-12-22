#ifndef DS_RGB_ENGINE_H
#define DS_RGB_ENGINE_H

#include <Arduino.h>
#include <pgmspace.h>
#include <math.h>
#include <string.h>

static const uint16_t EFFECT_COUNT = 260;
static const uint16_t CHASER_COUNT = 50;
static const uint8_t MAX_CUSTOM_EFFECTS = 32;
static const uint16_t MAX_QUEUE_LEN = EFFECT_COUNT + MAX_CUSTOM_EFFECTS;
static const uint16_t MAX_CHASER_QUEUE_LEN = CHASER_COUNT + 8; // 50 built-in + up to 8 custom chaser sequences
static const uint8_t MAX_CUSTOM_STEPS = 24;
static const uint8_t MAX_SAVED_PLAYLISTS = 16;

enum RgbPwmMode : uint8_t {
  RGB_PWM_AUTO = 0,
  RGB_PWM_OFF = 1,
  RGB_PWM_ON = 2
};

enum RgbColorMode : uint8_t {
  RGB_COLOR_RGB = 0,
  RGB_COLOR_R,
  RGB_COLOR_G,
  RGB_COLOR_B,
  RGB_COLOR_RG,
  RGB_COLOR_RB,
  RGB_COLOR_GB
};

enum RgbOperatingMode : uint8_t {
  RGB_MODE_NORMAL = 0,
  RGB_MODE_PLAYLIST = 1,
  RGB_MODE_LAYER = 2,
  RGB_MODE_CUSTOM = 3
};

enum RgbLayerBlend : uint8_t {
  LAYER_BLEND_ADDITIVE = 0,
  LAYER_BLEND_MULTIPLY = 1,
  LAYER_BLEND_BREATHE_MOD = 2,
  LAYER_BLEND_PULSE_MOD = 3,
  LAYER_BLEND_HUE_SHIFT = 4
};

// Alignment-optimized structs to minimize ESP8266 DRAM footprint
struct RgbEngineState {
  unsigned long transStart;
  unsigned long delayStartMs;
  float phase;          // 0..100
  float smoothed[3];    // smoothed channel float state (0..255)
  int16_t effect;       // -1 = manual/off, 0..259 = effect index
  uint16_t fadeMs;      // 0..5000 ms
  uint16_t delayMs;     // 0..5000 ms
  uint16_t repeatCount; // 0 = infinite, 1..999 = finite repeats
  uint16_t repeatsDone;
  uint16_t transDuration;
  uint8_t speed;        // 1..100
  uint8_t bright;       // 0..100
  uint8_t smooth;       // 0..100
  uint8_t scale;        // 1..100
  int8_t direction;     // 1 = forward, -1 = reverse
  uint8_t color[3];     // current active RGB (0..255)
  uint8_t manual[3];    // manual RGB (0..255)
  uint8_t transFrom[3];
  uint8_t transMode;    // 0=Smooth, 1=Instant, 2=Fade
  bool running;
  bool paused;
  bool hasTransition;
  bool inDelay;
};

struct RgbLayerConfig {
  float phase;              // 0..100
  uint16_t secondaryEffect; // 0..259
  uint8_t blendMode;        // RgbLayerBlend
  uint8_t intensity;        // 0..100
  uint8_t speed;            // 1..100
  bool enabled;
};

struct CustomStep {
  uint16_t durationMs; // 50..60000
  uint16_t fadeMs;     // 0..10000
  uint8_t color[3];
  uint8_t transition;  // 0=fade, 1=instant, 2=flash, 3=pulse
  uint8_t brightness;  // 0..100
  uint8_t chMask;      // bit0=R, bit1=G, bit2=B (default 7 = RGB)
};

struct CustomRgbEffect {
  CustomStep steps[MAX_CUSTOM_STEPS];
  char id[24];
  char name[40];
  uint16_t repeatCount;    // 0 = loop forever
  uint16_t fadeMs;         // 0..5000 default fade time
  uint16_t delayMs;        // 0..5000 inter-step delay time
  uint16_t layerSecondary; // 0..259
  uint8_t stepCount;
  uint8_t speed;           // 1..100
  uint8_t brightness;      // 0..100
  int8_t direction;        // 1 or -1
  uint8_t layerBlend;      // RgbLayerBlend
  uint8_t layerIntensity;  // 0..100
  uint8_t layerSpeed;      // 1..100
  RgbPwmMode pwmMode;
  RgbColorMode colorMode;
  bool layerEnabled;
};

struct SavedPlaylistEntry {
  uint16_t rgbItems[MAX_QUEUE_LEN];
  uint16_t chItems[MAX_CHASER_QUEUE_LEN];
  uint16_t rgbCount;
  uint16_t chCount;
  uint16_t stepDurationSec;
  char name[40];
  char playMode[12];
  char transition[12];
  char playlistOrder[12];
  char loopMode[12];
};

// Stored in Flash (PROGMEM) so 0 bytes of DRAM are consumed by name tables
static const char* const EFFECT_NAMES[EFFECT_COUNT] PROGMEM = {
  "Prism Rainbow", "Reverse Rainbow", "Triangle Hue Drift", "Stepped Spectrum", "Color Pulse",
  "Double Heartbeat", "Dual-Color Split", "Soft Breathing", "Strobe Burst", "RGB Phase Waves",
  "Fire Ember", "Ocean Ripple", "Police Alternation", "Lightning Flash", "Pastel Fade",
  "Green Wave", "Purple Pulse", "Sunset Sweep", "Matrix Levels", "Color Jump",
  "Color Flow", "Interference Wave", "RGB Phase Offset", "Square-Wave Flash", "Prism Fold",
  "Golden Hour", "Arctic Aurora", "Candy Swirl", "Lava Flow", "Deep Sea Glow",
  "Neon Scanner", "Cyan Comet", "Rose Gold Fade", "Toxic Lime Flash", "Violet Storm",
  "Amber Beacon", "Glacier Pulse", "Rainbow Orbit", "Color Pendulum", "Solar Flare",
  "Blue Flame", "Magenta Rain", "Emerald Sweep", "Copper Wave", "Spectrum Steps",
  "Twilight Drift", "Polar Shift", "Neon Stairs", "Crimson Spark", "Opal Shimmer",
  "Ruby Breathing", "Lemon Glow", "Aqua Wash", "Violet Breathing", "Warm Candle",
  "RGB Crossfade", "Red Alert Doublet", "Green Signal Pulse", "Blue Signal Pulse", "White Strobe",
  "Color Wheel Rock", "Mint to Teal", "Peach to Pink", "Deep Indigo Fade", "Triple Beat Flash",
  "Soft RGB Cycle", "Amber to Ice", "Emerald to Violet", "Cool White Pulse", "RGB Sweep Fade",
  "Crimson Breathing", "Emerald Breathing", "Cobalt Breathing", "Cyan Breathing", "Magenta Breathing",
  "Gold Breathing", "Deep Pulse R", "Deep Pulse G", "Deep Pulse B", "Rapid Pulse RG",
  "Rapid Pulse RB", "Rapid Pulse GB", "Single Heartbeat", "Quad Heartbeat", "Slow Sine Breath",
  "Fast Sine Breath", "Triangle Breath", "Sawtooth Rise Breath", "Sawtooth Fall Breath", "Bell Curve Pulse",
  "Red Double Flash", "Green Double Flash", "Blue Double Flash", "Yellow Double Flash", "Cyan Double Flash",
  "Magenta Double Flash", "Red Triple Strobe", "Green Triple Strobe", "Blue Triple Strobe", "White Triple Strobe",
  "RG Alternator", "RB Alternator", "GB Alternator", "RG Slow Fade", "RB Slow Fade",
  "GB Slow Fade", "RG Fast Pulse", "RB Fast Pulse", "GB Fast Pulse", "RG Heartbeat",
  "RB Heartbeat", "GB Heartbeat", "RG Saw Sweep", "RB Saw Sweep", "GB Saw Sweep",
  "RG Bell Wave", "RB Bell Wave", "GB Bell Wave", "RG Step Jump", "RB Step Jump",
  "GB Step Jump", "RG Twin Beat", "RB Twin Beat", "GB Twin Beat", "RG Breath Pair",
  "RB Breath Pair", "GB Breath Pair", "RG Strobe Pair", "RB Strobe Pair", "GB Strobe Pair",
  "RGB Forward Roll", "RGB Reverse Roll", "RGB Triangle Cycle", "RGB Cosine Wave", "RGB Quad Step",
  "RGB Six Step", "RGB Dual Sine", "RGB Saw Cascade", "RGB Pulse Train", "RGB Harmonic Mix",
  "RGB Pendulum Sweep", "RGB Mirror Fold", "RGB Staggered Gate", "RGB Slow Drift", "RGB Fast Drift",
  "RGB Warm Bias", "RGB Cool Bias", "RGB High Contrast", "RGB Soft Pastel", "RGB Neon Punch",
  "Ember Hearth", "Campfire Gusts", "Forge Spark", "Siren Dual Tone", "Emergency Quad Flash",
  "SOS Morse Beacon", "Storm Arc Flash", "Solar Corona Pulse", "Abyssal Trench Glow", "Lagoon Swell",
  "Pine Canopy Drift", "Jade Pulse", "Dusk Horizon", "Dawn Breaker", "Thundercloud Surge",
  "Cyber Neon Pulse", "Sodium Vapor Glow", "Polar Ice Wave", "Frostbite Fade", "Cotton Candy Drift",
  "Rose Quartz Pulse", "Copper Patina Wave", "Bronze Lantern", "Sapphire Surge", "Amethyst Wave",
  "Topaz Flash", "Turquoise Pulse", "Coral Reef Drift", "Plum Twilight", "Lime Electric Pulse",
  "Metronome 2/4", "Waltz 3/4", "March 4/4", "Polyrhythm 3 vs 2", "Syncopated Offbeat",
  "Double Tap Beat", "Triple Tap Beat", "Quad Tap Beat", "Long-Short Strobe", "Short-Long Strobe",
  "Accelerating Beat", "Decelerating Beat", "Swing Groove", "Staccato Tick", "Legato Swell",
  "Cadence Burst", "Tempo Step Up", "Tempo Step Down", "Clave Pattern", "Backbeat Pulse",
  "Hue Swing Narrow", "Hue Swing Wide", "Staircase Ascend", "Staircase Descend", "Phase Beat Interference",
  "Chromatic Burst", "Color Sweep Fast", "Color Sweep Slow", "RGB Invert Pulse", "RGB Complement Swap",
  "Warm-to-Cool Pendulum", "Cool-to-Warm Pendulum", "Pastel Rainbow Slow", "Pastel Triangle", "Chromatic Saw",
  "Chromatic Triangle", "Dual Hue Beat", "Triad Hue Step", "Split Complement Fade", "Tetrad Hue Drift",
  "Scarlet Ember", "Chartreuse Pulse", "Prussian Deep Pulse", "Teal Horizon Fade", "Orchid Heartbeat",
  "Afternoon Sun Glow", "Pure White Breathing", "Random RGB Burst", "Gentle Crossfade", "Master Loop Sequence",
  "Burgundy Candle", "Spring Leaf Wave", "Midnight Cobalt", "Lagoon Mist", "Velvet Violet Pulse",
  "Honey Amber Fade", "Glacier Mist", "Bubblegum Fade", "Terracotta Glow", "Electric Cyan Pulse",
  "Fuchsia Beat", "Mint Breeze", "Peach Dawn", "Ultraviolet Surge", "Triplet Strobe",
  "Calm Horizon", "Solar Amber Beat", "Forest Emerald Drift", "Arctic White Pulse", "Full Spectrum Glide",
  "Crimson Pulse Slow", "Lime Strobe Burst", "Deep Blue Drift", "Turquoise Shimmer", "Royal Purple Pulse",
  "Golden Sunbeam", "Soft White Glow", "Burst Flash RGB", "Silk Fade RGB", "Grand Finale Cycle"
};

static const char* const CHASER_BASE_NAMES[CHASER_COUNT] PROGMEM = {
  "Forward Chase", "Reverse Chase", "Bounce Sweep", "Comet Tail", "Double Runner",
  "Alternate Flash", "Sine-Wave Sweep", "Sparkle Burst", "Progressive Fill", "Scanner Bar",
  "Ping-Pong Pixel", "All-LED Strobe", "Twin Comet", "Center-Out Fill", "Outside-In Fill",
  "Three-Point Runner", "Random Single Pixel", "Meteor Tail", "Split Pair", "Fill and Clear",
  "Odd-Even Flash", "Cluster Burst", "Knight Rider", "Breathing Bar", "Cascade Steps",
  "Zigzag Runner", "Three-Lane Sweep", "Center Pulse", "Edge Pulse", "Four-Corner Jump",
  "Random Pair", "Triple Bounce", "Growing Diamond", "Shrinking Diamond", "Double Scanner",
  "Chase and Hold", "Wavefront Fill", "Reverse Wavefront", "Alternating Groups", "Rolling Blocks",
  "Crossfire", "Split Bounce", "Staggered Chase", "Ripple Rings", "Marching Pairs",
  "Rapid Spark", "Tail-to-Head", "Full Bar Sweep", "Single Dot Orbit", "Five-Step Cascade"
};

inline void hsvToRgb(float h, float s, float v, uint8_t out[3]) {
  h = fmodf(h, 360.0f);
  if (h < 0.0f) h += 360.0f;
  s = constrain(s, 0.0f, 1.0f);
  v = constrain(v, 0.0f, 1.0f);

  float c = v * s;
  float x = c * (1.0f - fabsf(fmodf(h * (1.0f / 60.0f), 2.0f) - 1.0f));
  float m = v - c;
  float rf = 0.0f, gf = 0.0f, bf = 0.0f;

  if (h < 60.0f) { rf = c; gf = x; }
  else if (h < 120.0f) { rf = x; gf = c; }
  else if (h < 180.0f) { gf = c; bf = x; }
  else if (h < 240.0f) { gf = x; bf = c; }
  else if (h < 300.0f) { rf = x; bf = c; }
  else { rf = c; bf = x; }

  out[0] = (uint8_t)constrain((int)lroundf((rf + m) * 255.0f), 0, 255);
  out[1] = (uint8_t)constrain((int)lroundf((gf + m) * 255.0f), 0, 255);
  out[2] = (uint8_t)constrain((int)lroundf((bf + m) * 255.0f), 0, 255);
}

inline void colorForEffect(uint16_t effectId, float p, uint8_t out[3]) {
  if (effectId >= EFFECT_COUNT) effectId = 0;

  if (effectId < 70U) {
    uint8_t fam = (uint8_t)effectId;
    float baseHue = (float)((effectId * 53U) % 360U);
    float sat = 0.42f + (float)(fam % 6U) * 0.11f;

    float tNorm = fmodf(p, 100.0f) * 0.01f;
    if (tNorm < 0.0f) tNorm += 1.0f;
    float rad = tNorm * 6.2831853f;
    float sineEnv = 0.5f * (sinf(rad) + 1.0f);
    float triEnv = (tNorm < 0.5f) ? (tNorm * 2.0f) : ((1.0f - tNorm) * 2.0f);
    float sawEnv = tNorm;
    float revSawEnv = 1.0f - tNorm;
    float pulseEnv = (fmodf(p, 18.0f) < 2.0f) ? 1.0f : 0.0f;
    float stepEnv = (float)(((int)floorf(tNorm * 3.0f)) % 3) * 0.5f;

    switch (fam) {
      case 0: hsvToRgb(baseHue + p * 0.9f, sat, fminf(1.0f, 0.18f + 0.82f * sineEnv), out); break;
      case 1: hsvToRgb(baseHue - p * 0.9f, sat, fminf(1.0f, 0.15f + 0.85f * revSawEnv), out); break;
      case 2: hsvToRgb(baseHue + triEnv * 90.0f, sat, 0.20f + 0.80f * triEnv, out); break;
      case 3: hsvToRgb(baseHue + stepEnv * 260.0f, 0.85f, 0.18f + 0.82f * stepEnv, out); break;
      case 4: hsvToRgb(baseHue, 0.95f, pulseEnv, out); break;
      case 5: {
        float d1 = (tNorm - 0.20f) * 12.0f;
        float d2 = (tNorm - 0.44f) * 14.0f;
        float b1 = expf(-(d1 * d1));
        float b2 = expf(-(d2 * d2));
        float v = fminf(1.0f, 0.06f + 0.94f * fmaxf(b1, b2 * 0.55f));
        hsvToRgb(baseHue, 0.88f, v, out);
        break;
      }
      case 6: {
        float sRad = sinf(rad);
        float hSplit = (sRad >= 0.0f) ? baseHue : fmodf(baseHue + 180.0f, 360.0f);
        hsvToRgb(hSplit, 0.90f, 0.22f + 0.78f * fabsf(sRad), out);
        break;
      }
      case 7: hsvToRgb(baseHue + 25.0f * sinf(rad * 0.5f), 0.80f, powf(sineEnv, 1.6f), out); break;
      case 8: {
        bool burst = tNorm < 0.28f;
        bool tick = (((int)floorf(p * 1.1f)) & 1) == 0;
        if (burst && tick) hsvToRgb(baseHue, 0.30f, 1.0f, out);
        else { out[0] = 0; out[1] = 0; out[2] = 0; }
        break;
      }
      case 9: {
        out[0] = (uint8_t)lroundf(127.5f * (sinf(rad) + 1.0f));
        out[1] = (uint8_t)lroundf(127.5f * (sinf(rad * 1.5f + 1.1f) + 1.0f));
        out[2] = (uint8_t)lroundf(127.5f * (sinf(rad * 2.5f + 2.2f) + 1.0f));
        break;
      }
      case 10: {
        float decay = powf(revSawEnv, 1.3f);
        out[0] = (uint8_t)lroundf(255.0f * (0.20f + 0.80f * decay));
        out[1] = (uint8_t)lroundf(110.0f * powf(decay, 1.5f));
        out[2] = (uint8_t)lroundf(15.0f * powf(decay, 2.8f));
        break;
      }
      case 11: {
        float ripple = 0.5f + 0.5f * sinf(p * 0.85f);
        hsvToRgb(175.0f + 20.0f * sinf(rad), 0.42f + 0.42f * ripple, 0.30f + 0.70f * ripple, out);
        break;
      }
      case 12: {
        uint8_t seg = (uint8_t)(((int)floorf(tNorm * 6.0f)) & 3);
        if (seg == 0) { out[0] = 255; out[1] = 0; out[2] = 0; }
        else if (seg == 2) { out[0] = 0; out[1] = 25; out[2] = 255; }
        else { out[0] = 0; out[1] = 0; out[2] = 0; }
        break;
      }
      case 13: {
        float spike = powf(fmaxf(0.0f, sinf(rad * 2.0f)), 10.0f);
        out[0] = (uint8_t)lroundf(160.0f + 95.0f * spike);
        out[1] = (uint8_t)lroundf(185.0f + 70.0f * spike);
        out[2] = (uint8_t)lroundf(70.0f + 185.0f * spike);
        break;
      }
      case 14: hsvToRgb(baseHue + 60.0f * triEnv, 0.22f + 0.28f * sineEnv, 0.72f + 0.28f * sineEnv, out); break;
      case 15: hsvToRgb(95.0f + 25.0f * sinf(rad), 0.85f, 0.18f + 0.82f * triEnv, out); break;
      case 16: {
        float pend = sinf(rad);
        hsvToRgb(275.0f + pend * 35.0f, 0.88f, 0.22f + 0.78f * fabsf(pend), out);
        break;
      }
      case 17: hsvToRgb(5.0f + sawEnv * 180.0f, 0.85f, 0.30f + 0.70f * sineEnv, out); break;
      case 18: {
        uint8_t lvl = (uint8_t)(((int)floorf(p * 0.45f)) % 3);
        float vMat = (lvl == 0) ? 0.08f : ((lvl == 1) ? 0.45f : 1.0f);
        hsvToRgb(120.0f + (float)(lvl * 12), 0.92f, vMat, out);
        break;
      }
      case 19: {
        uint8_t slot = (uint8_t)floorf(tNorm * 6.0f);
        hsvToRgb(fmodf(baseHue + (float)slot * 57.0f, 360.0f), 0.95f, ((slot & 1U) == 0) ? 1.0f : 0.42f, out);
        break;
      }
      case 20: hsvToRgb(baseHue + sawEnv * 120.0f, 0.85f, 0.15f + 0.85f * sawEnv, out); break;
      case 21: {
        float w = 0.5f * (sinf(rad) + sinf(rad * 1.3f + 1.2f));
        hsvToRgb(baseHue + w * 85.0f, 0.80f, 0.12f + 0.88f * fabsf(w), out);
        break;
      }
      case 22: {
        out[0] = (uint8_t)lroundf(191.25f * (0.5f + 0.5f * sinf(rad)));
        out[1] = (uint8_t)lroundf(191.25f * (0.5f + 0.5f * sinf(rad + 1.6f)));
        out[2] = (uint8_t)lroundf(191.25f * (0.5f + 0.5f * sinf(rad + 3.2f)));
        break;
      }
      case 23: hsvToRgb(baseHue + triEnv * 130.0f, 1.0f, (sinf(rad * 3.0f) >= 0.0f) ? 1.0f : 0.0f, out); break;
      case 24: {
        float fold = fabsf(fmodf(tNorm * 3.0f, 2.0f) - 1.0f);
        hsvToRgb(baseHue + fold * 220.0f, 0.75f, 0.20f + 0.80f * fold, out);
        break;
      }
      case 25: hsvToRgb(18.0f + 22.0f * tNorm, 0.95f, 0.35f + 0.65f * (0.5f + 0.5f * sinf(rad * 0.55f)), out); break;
      case 26: {
        float a = 0.5f + 0.5f * sinf(rad * 0.7f), b = 0.5f + 0.5f * sinf(rad * 1.31f + 1.7f);
        hsvToRgb(145.0f + 65.0f * a, 0.55f + 0.35f * b, 0.18f + 0.82f * b, out);
        break;
      }
      case 27: {
        float q = floorf(tNorm * 8.0f);
        hsvToRgb(fmodf(320.0f + q * 47.0f, 360.0f), 0.72f, ((int)q & 1) ? 0.72f : 1.0f, out);
        break;
      }
      case 28: {
        float s = fmaxf(0.0f, sinf(rad * 1.7f));
        float hot = s * s * s;
        out[0] = (uint8_t)(65 + 190 * hot); out[1] = (uint8_t)(4 + 112 * hot); out[2] = (uint8_t)(hot * 12);
        break;
      }
      case 29: {
        float v = powf(0.5f + 0.5f * sinf(rad * 0.8f), 1.8f);
        hsvToRgb(190.0f + 28.0f * sinf(rad * 0.31f), 0.88f, 0.08f + 0.92f * v, out);
        break;
      }
      case 30: hsvToRgb(285.0f + 70.0f * tNorm, 1.0f, (fmodf(tNorm * 5.0f, 1.0f) < 0.22f) ? 1.0f : 0.06f, out); break;
      case 31: {
        float tail = powf(0.5f + 0.5f * sinf(rad * 1.4f), 5.0f);
        hsvToRgb(188.0f + 18.0f * tail, 0.95f, 0.08f + 0.92f * tail, out);
        break;
      }
      case 32: hsvToRgb(345.0f + 15.0f * sinf(rad * 0.2f), 0.42f, 0.25f + 0.75f * (0.5f + 0.5f * sinf(rad * 0.42f)), out); break;
      case 33: hsvToRgb(88.0f, 1.0f, (fmodf(p, 23.0f) < 5.0f) ? 1.0f : 0.12f, out); break;
      case 34: {
        float z = fabsf(sinf(rad * 2.7f) * sinf(rad * 0.73f + 1.0f));
        hsvToRgb(268.0f + 35.0f * z, 0.95f, 0.12f + 0.88f * powf(z, 7.0f), out);
        break;
      }
      case 35: hsvToRgb(38.0f, 0.98f, (fmodf(tNorm * 4.0f, 1.0f) < 0.18f) ? 1.0f : 0.18f, out); break;
      case 36: hsvToRgb(202.0f, 0.36f, 0.15f + 0.85f * fmaxf(0.0f, sinf(rad) * sinf(rad * 0.47f + 0.6f)), out); break;
      case 37: hsvToRgb(360.0f * (0.5f - 0.5f * cosf(rad)), 1.0f, 0.35f + 0.65f * sinf((float)M_PI * tNorm), out); break;
      case 38: hsvToRgb(35.0f + 285.0f * (0.5f + 0.5f * sinf(rad * 0.5f)), 0.9f, 0.8f, out); break;
      case 39: {
        float s = fmaxf(0.0f, sinf(rad * 1.1f));
        float s2 = s * s; float s4 = s2 * s2; float flare = s4 * s4;
        out[0] = 255; out[1] = (uint8_t)(55 + 200 * flare); out[2] = (uint8_t)(2 + 110 * flare);
        break;
      }
      case 40: {
        float flame = 0.5f + 0.5f * sinf(rad * 2.2f);
        out[0] = (uint8_t)(12 + 35 * flame); out[1] = (uint8_t)(35 + 170 * flame); out[2] = (uint8_t)(110 + 145 * flame);
        break;
      }
      case 41: hsvToRgb(315.0f, 0.95f, (fmodf(tNorm * 9.0f, 1.0f) < 0.16f) ? 1.0f : 0.08f, out); break;
      case 42: {
        float s = 0.5f + 0.5f * sinf(rad * 0.6f);
        hsvToRgb(135.0f, 0.95f, 0.12f + 0.88f * s * s, out);
        break;
      }
      case 43: {
        float v = 0.25f + 0.75f * (0.5f + 0.5f * sinf(rad * 0.9f));
        hsvToRgb(22.0f + 13.0f * v, 0.78f, v, out);
        break;
      }
      case 44: hsvToRgb((float)((uint8_t)floorf(tNorm * 7.0f) * 51U), 1.0f, 0.95f, out); break;
      case 45: hsvToRgb(245.0f + 85.0f * (0.5f + 0.5f * sinf(rad * 0.35f)), 0.62f, 0.25f + 0.75f * tNorm, out); break;
      case 46: hsvToRgb(((int)floorf(tNorm * 10.0f) & 1) ? 155.0f : 195.0f, 0.72f, 0.35f + 0.65f * sineEnv, out); break;
      case 47: hsvToRgb(300.0f, 1.0f, fminf(1.0f, 0.18f + 0.16f * floorf(tNorm * 6.0f)), out); break;
      case 48: {
        float spark = (fmodf(p * 1.7f, 17.0f) < 1.2f) ? 1.0f : 0.0f;
        out[0] = 255; out[1] = (uint8_t)(8 + 247 * spark); out[2] = (uint8_t)(18 + 237 * spark);
        break;
      }
      case 49: {
        float sh = 0.5f + 0.5f * sinf(rad * 1.23f + 0.8f * cosf(rad * 0.37f));
        hsvToRgb(170.0f + 150.0f * sh, 0.28f + 0.34f * sh, 0.65f + 0.35f * sh, out);
        break;
      }
      case 50: {
        float v = 0.12f + 0.88f * (0.5f + 0.5f * sinf(rad * 0.72f));
        out[0] = (uint8_t)lroundf(255.0f * v); out[1] = (uint8_t)lroundf(8.0f * v); out[2] = (uint8_t)lroundf(18.0f * v);
        break;
      }
      case 51: {
        float v = 0.15f + 0.85f * powf(0.5f + 0.5f * sinf(rad * 0.9f), 1.4f);
        out[0] = (uint8_t)lroundf(255.0f * v); out[1] = (uint8_t)lroundf(190.0f * v); out[2] = (uint8_t)lroundf(5.0f * v);
        break;
      }
      case 52: {
        float v = 0.18f + 0.82f * (0.5f + 0.5f * sinf(rad * 1.15f));
        out[0] = (uint8_t)lroundf(5.0f * v); out[1] = (uint8_t)lroundf(205.0f * v); out[2] = (uint8_t)lroundf(190.0f * v);
        break;
      }
      case 53: hsvToRgb(278.0f, 0.78f, 0.12f + 0.88f * (0.5f + 0.5f * sinf(rad * 0.63f)), out); break;
      case 54: {
        float flicker = 0.68f + 0.32f * fabsf(sinf(rad * 3.7f) * sinf(rad * 1.17f));
        out[0] = (uint8_t)lroundf(255.0f * flicker); out[1] = (uint8_t)lroundf(112.0f * flicker); out[2] = (uint8_t)lroundf(22.0f * flicker);
        break;
      }
      case 55: {
        float a = rad * 0.38f;
        out[0] = (uint8_t)lroundf(127.5f * (1.0f + sinf(a)));
        out[1] = (uint8_t)lroundf(127.5f * (1.0f + sinf(a - 2.094f)));
        out[2] = (uint8_t)lroundf(127.5f * (1.0f + sinf(a + 2.094f)));
        break;
      }
      case 56: {
        float m = fmodf(p, 34.0f);
        bool beat = (m < 5.0f) || (m >= 10.0f && m < 14.0f);
        out[0] = beat ? 255 : 0; out[1] = 0; out[2] = 0;
        break;
      }
      case 57: {
        float pulse = powf(fmaxf(0.0f, sinf(rad * 1.4f)), 5.0f);
        out[0] = 0; out[1] = (uint8_t)lroundf(255.0f * pulse); out[2] = (uint8_t)lroundf(38.0f * pulse);
        break;
      }
      case 58: {
        float s = fmaxf(0.0f, sinf(rad * 1.1f)); float s2 = s * s; float pulse = s2 * s2;
        out[0] = 0; out[1] = (uint8_t)lroundf(35.0f * pulse); out[2] = (uint8_t)lroundf(255.0f * pulse);
        break;
      }
      case 59: {
        bool on = fmodf(p, 22.0f) < 3.0f;
        out[0] = out[1] = out[2] = on ? 255 : 0;
        break;
      }
      case 60: {
        float rock = 0.5f + 0.5f * sinf(rad * 0.52f + sinf(rad * 0.17f) * 1.8f);
        hsvToRgb(360.0f * rock, 1.0f, 0.25f + 0.75f * fabsf(sinf(rad * 0.52f)), out);
        break;
      }
      case 61: {
        float v = 0.18f + 0.82f * (0.5f + 0.5f * sinf(rad * 0.8f));
        out[0] = (uint8_t)lroundf(70.0f * v); out[1] = (uint8_t)lroundf(255.0f * v); out[2] = (uint8_t)lroundf(190.0f * v);
        break;
      }
      case 62: {
        float v = 0.2f + 0.8f * (0.5f + 0.5f * sinf(rad * 0.66f));
        out[0] = (uint8_t)lroundf(255.0f * v); out[1] = (uint8_t)lroundf(105.0f * v); out[2] = (uint8_t)lroundf(75.0f * v);
        break;
      }
      case 63: {
        float v = 0.12f + 0.88f * (0.5f + 0.5f * sinf(rad * 0.48f));
        out[0] = (uint8_t)lroundf(42.0f * v); out[1] = (uint8_t)lroundf(28.0f * v); out[2] = (uint8_t)lroundf(180.0f * v);
        break;
      }
      case 64: {
        bool beat = sinf(rad * 2.4f) > 0.72f;
        out[0] = beat ? 255 : 0; out[1] = beat ? (uint8_t)lroundf(70.0f + 185.0f * fabsf(sinf(rad))) : 0; out[2] = 0;
        break;
      }
      case 65: hsvToRgb(fmodf(p * 1.8f, 360.0f), 0.72f, 0.45f + 0.55f * (0.5f + 0.5f * sinf(rad * 0.42f)), out); break;
      case 66: {
        float mix = 0.5f + 0.5f * sinf(rad * 0.58f);
        out[0] = (uint8_t)lroundf(255.0f * mix);
        out[1] = (uint8_t)lroundf(145.0f + 110.0f * (1.0f - mix));
        out[2] = (uint8_t)lroundf(190.0f + 65.0f * (1.0f - mix));
        break;
      }
      case 67: {
        float mix = 0.5f + 0.5f * sinf(rad * 0.7f);
        out[0] = (uint8_t)lroundf(20.0f + 80.0f * mix);
        out[1] = (uint8_t)lroundf(130.0f + 100.0f * (1.0f - mix));
        out[2] = (uint8_t)lroundf(190.0f + 65.0f * mix);
        break;
      }
      case 68: {
        float v = 0.2f + 0.8f * (0.5f + 0.5f * sinf(rad * 0.55f));
        out[0] = (uint8_t)lroundf(210.0f * v); out[1] = (uint8_t)lroundf(230.0f * v); out[2] = (uint8_t)lroundf(255.0f * v);
        break;
      }
      case 69:
      default: {
        float a = rad * 0.33f;
        out[0] = (uint8_t)lroundf(127.5f * (1.0f + sinf(a)));
        out[1] = (uint8_t)lroundf(127.5f * (1.0f + sinf(a - 2.1f)));
        out[2] = (uint8_t)lroundf(127.5f * (1.0f + sinf(a + 2.1f)));
        break;
      }
    }
    return;
  }

  // Extended 190 native 3-channel RGB effects (IDs 70..259)
  uint16_t ext = effectId - 70U;
  uint8_t bank = (uint8_t)(ext / 30U);
  uint8_t slot = (uint8_t)(ext % 30U);
  float t = fmodf(p, 100.0f) * 0.01f;
  if (t < 0.0f) t += 1.0f;
  const float twoPi = 6.2831853f;
  float freq = 1.0f + (float)(slot % 6U) * 0.5f + (float)(bank % 3U) * 0.25f;
  float phaseShift = (float)slot * 0.27f + (float)bank * 0.85f;
  float w1 = 0.5f + 0.5f * sinf(t * twoPi * freq + phaseShift);
  float w2 = 0.5f + 0.5f * sinf(t * twoPi * (freq * 1.5f) - phaseShift * 0.7f);

  switch (bank) {
    case 0: {
      float hueBase = fmodf((float)slot * 12.0f, 360.0f);
      float env = powf(w1, 1.0f + (float)(slot & 3U) * 0.6f);
      if (slot % 5U == 0U) env = (fmodf(t * (2.0f + (slot % 3U)), 1.0f) < 0.22f) ? 1.0f : 0.04f;
      hsvToRgb(hueBase + 25.0f * sinf(t * twoPi + phaseShift), 0.85f, 0.08f + 0.92f * env, out);
      break;
    }
    case 1: {
      uint8_t pair = slot % 3U;
      float gate = ((slot & 3U) == 0U) ? ((fmodf(t * 6.0f, 1.0f) < 0.25f) ? 1.0f : 0.0f) : w1;
      float alt = ((slot & 1U) == 0U) ? w1 : (1.0f - w1);
      float cA = gate * (0.25f + 0.75f * alt);
      float cB = gate * (0.25f + 0.75f * (1.0f - alt * 0.7f));
      out[0] = out[1] = out[2] = 0;
      if (pair == 0U) { out[0] = (uint8_t)lroundf(255.0f * cA); out[1] = (uint8_t)lroundf(255.0f * cB); }
      else if (pair == 1U) { out[0] = (uint8_t)lroundf(255.0f * cA); out[2] = (uint8_t)lroundf(255.0f * cB); }
      else { out[1] = (uint8_t)lroundf(255.0f * cA); out[2] = (uint8_t)lroundf(255.0f * cB); }
      break;
    }
    case 2: {
      float nSteps = 3.0f + (float)(slot % 5U);
      float stepPos = floorf(t * nSteps) / nSteps;
      float a = t * twoPi * freq;
      float rV = (slot % 3U == 0U) ? stepPos : (0.5f + 0.5f * sinf(a));
      float gV = (slot % 3U == 1U) ? stepPos : (0.5f + 0.5f * sinf(a + 2.094f + phaseShift * 0.2f));
      float bV = (slot % 3U == 2U) ? stepPos : (0.5f + 0.5f * sinf(a + 4.188f - phaseShift * 0.2f));
      out[0] = (uint8_t)lroundf(255.0f * constrain(rV, 0.0f, 1.0f));
      out[1] = (uint8_t)lroundf(255.0f * constrain(gV, 0.0f, 1.0f));
      out[2] = (uint8_t)lroundf(255.0f * constrain(bV, 0.0f, 1.0f));
      break;
    }
    case 3: {
      uint8_t theme = slot % 6U;
      if (theme == 0U) {
        float f = powf(w1 * 0.7f + w2 * 0.3f, 1.4f);
        out[0] = (uint8_t)lroundf(255.0f * (0.25f + 0.75f * f));
        out[1] = (uint8_t)lroundf(140.0f * f * w2);
        out[2] = (uint8_t)lroundf(16.0f * powf(f, 2.5f));
      } else if (theme == 1U) {
        hsvToRgb(182.0f + 36.0f * w2, 0.75f, 0.15f + 0.85f * w1, out);
      } else if (theme == 2U) {
        hsvToRgb(118.0f + 42.0f * w1, 0.85f, 0.12f + 0.88f * w2, out);
      } else if (theme == 3U) {
        float flash = powf(fmaxf(0.0f, sinf(t * twoPi * 4.0f + phaseShift)), 12.0f);
        hsvToRgb(255.0f + 45.0f * w2, 0.55f - 0.4f * flash, 0.15f + 0.85f * fmaxf(w1 * 0.4f, flash), out);
      } else if (theme == 4U) {
        hsvToRgb(345.0f + 55.0f * w1, 0.65f, 0.22f + 0.78f * w2, out);
      } else {
        hsvToRgb(290.0f + 90.0f * floorf(t * 6.0f) * (1.0f / 6.0f), 1.0f, 0.25f + 0.75f * w1, out);
      }
      break;
    }
    case 4: {
      float beats = (float)(2U + (slot & 3U));
      float beatPhase = fmodf(t * beats, 1.0f);
      float hit = expf(-beatPhase * (5.5f + (float)(slot & 3U)));
      float h = fmodf(30.0f + (float)slot * 11.0f + floorf(t * beats) * 28.0f, 360.0f);
      hsvToRgb(h, 0.9f, 0.06f + 0.94f * hit, out);
      break;
    }
    case 5:
    default: {
      float interf = fabsf(sinf(t * twoPi * (1.0f + (slot % 3U)) + phaseShift) - 0.5f * cosf(t * twoPi * 2.0f - phaseShift));
      float h = fmodf((float)slot * 13.0f + (float)bank * 29.0f + interf * 240.0f, 360.0f);
      hsvToRgb(h, 0.82f, 0.14f + 0.86f * constrain(interf, 0.0f, 1.0f), out);
      break;
    }
  }
}

inline void applyLayerToColor(const RgbLayerConfig& layer, const uint8_t baseCol[3], const uint8_t layerCol[3], uint8_t outCol[3]) {
  if (!layer.enabled || layer.intensity == 0U) {
    outCol[0] = baseCol[0];
    outCol[1] = baseCol[1];
    outCol[2] = baseCol[2];
    return;
  }
  float amt = (float)constrain((int)layer.intensity, 0, 100) * 0.01f;
  switch (layer.blendMode) {
    case LAYER_BLEND_MULTIPLY: {
      for (uint8_t i = 0; i < 3; i++) {
        float prod = (float)baseCol[i] * ((float)layerCol[i] * (1.0f / 255.0f));
        outCol[i] = (uint8_t)constrain((int)lroundf((float)baseCol[i] * (1.0f - amt) + prod * amt), 0, 255);
      }
      break;
    }
    case LAYER_BLEND_BREATHE_MOD: {
      float mod = 0.20f + 0.80f * (0.5f + 0.5f * sinf(layer.phase * 0.06283185f));
      float scale = (1.0f - amt) + amt * mod;
      for (uint8_t i = 0; i < 3; i++) {
        outCol[i] = (uint8_t)constrain((int)lroundf((float)baseCol[i] * scale), 0, 255);
      }
      break;
    }
    case LAYER_BLEND_PULSE_MOD: {
      float pEnv = (fmodf(layer.phase, 25.0f) < (4.0f + amt * 12.0f)) ? 1.0f : (1.0f - amt * 0.85f);
      for (uint8_t i = 0; i < 3; i++) {
        outCol[i] = (uint8_t)constrain((int)lroundf((float)baseCol[i] * pEnv), 0, 255);
      }
      break;
    }
    case LAYER_BLEND_HUE_SHIFT: {
      for (uint8_t i = 0; i < 3; i++) {
        uint8_t shifted = layerCol[(i + 1U) % 3U];
        outCol[i] = (uint8_t)constrain((int)lroundf((float)baseCol[i] * (1.0f - amt) + (float)shifted * amt), 0, 255);
      }
      break;
    }
    case LAYER_BLEND_ADDITIVE:
    default: {
      for (uint8_t i = 0; i < 3; i++) {
        int sum = (int)baseCol[i] + (int)lroundf((float)layerCol[i] * amt);
        outCol[i] = (uint8_t)constrain(sum, 0, 255);
      }
      break;
    }
  }
}


// ============================================================================
// ADVANCED RGB COLOUR CALIBRATION ENGINE
// ============================================================================
static const uint8_t CALIB_VERSION = 1;
static const uint8_t CALIB_BUILTIN_PRESET_COUNT = 14;
static const uint8_t CALIB_MAX_CUSTOM_PRESETS = 12;

static const char* const CALIB_PRESET_NAMES[CALIB_BUILTIN_PRESET_COUNT] = {
  "Red", "Orange", "Yellow", "Green", "Lime", "Cyan", "Sky Blue",
  "Blue", "Purple", "Magenta", "Pink", "Warm White", "Cool White", "Custom Colour"
};

static const uint8_t CALIB_PRESET_DEFAULTS[CALIB_BUILTIN_PRESET_COUNT][3] = {
  { 255,   0,   0 }, // 0: Red
  { 255, 100,   0 }, // 1: Orange
  { 255, 255,   0 }, // 2: Yellow
  {   0, 255,   0 }, // 3: Green
  { 128, 255,   0 }, // 4: Lime
  {   0, 255, 255 }, // 5: Cyan
  {   0, 160, 255 }, // 6: Sky Blue
  {   0,   0, 255 }, // 7: Blue
  { 128,   0, 255 }, // 8: Purple
  { 255,   0, 255 }, // 9: Magenta
  { 255,  80, 160 }, // 10: Pink
  { 255, 200, 140 }, // 11: Warm White
  { 220, 240, 255 }, // 12: Cool White
  { 255, 255, 255 }  // 13: Custom Colour
};

struct RgbCalibrationPreset {
  char name[24];
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

struct RgbCalibrationConfig {
  uint8_t presets[CALIB_BUILTIN_PRESET_COUNT][3];
  RgbCalibrationPreset customPresets[CALIB_MAX_CUSTOM_PRESETS];
  uint8_t version;
  uint8_t globalR;     // 0..100%
  uint8_t globalG;     // 0..100%
  uint8_t globalB;     // 0..100%
  uint8_t customCount; // 0..CALIB_MAX_CUSTOM_PRESETS
  bool enabled;
};

inline void resetCalibrationPreset(RgbCalibrationConfig& cal, uint8_t idx) {
  if (idx >= CALIB_BUILTIN_PRESET_COUNT) return;
  cal.presets[idx][0] = CALIB_PRESET_DEFAULTS[idx][0];
  cal.presets[idx][1] = CALIB_PRESET_DEFAULTS[idx][1];
  cal.presets[idx][2] = CALIB_PRESET_DEFAULTS[idx][2];
}

inline void initDefaultRgbCalibration(RgbCalibrationConfig& cal) {
  memset(&cal, 0, sizeof(cal));
  cal.version = CALIB_VERSION;
  cal.enabled = true;
  cal.globalR = 100;
  cal.globalG = 100;
  cal.globalB = 100;
  cal.customCount = 0;
  for (uint8_t i = 0; i < CALIB_BUILTIN_PRESET_COUNT; i++) {
    resetCalibrationPreset(cal, i);
  }
}

// Single-pass RGB calibration pipeline:
// 1. Clamp input RGB (0..255)
// 2. If calibration is enabled and input is not already an individually calibrated preset,
//    apply global R/G/B channel calibration ONCE.
// 3. Apply brightness scaling (effect brightness * master brightness).
// 4. Clamp output safely to 0..255. Active-LOW PWM inversion is performed ONCE in setRGB().
inline void applyRgbCalibrationPipeline(
    int inR, int inG, int inB,
    const RgbCalibrationConfig& cal,
    bool isPresetOverride,
    float brightnessScale,
    int& outR, int& outG, int& outB) {
  float r = (float)constrain(inR, 0, 255);
  float g = (float)constrain(inG, 0, 255);
  float b = (float)constrain(inB, 0, 255);

  if (cal.enabled && !isPresetOverride) {
    r *= (float)constrain((int)cal.globalR, 0, 100) * 0.01f;
    g *= (float)constrain((int)cal.globalG, 0, 100) * 0.01f;
    b *= (float)constrain((int)cal.globalB, 0, 100) * 0.01f;
  }

  float bScale = constrain(brightnessScale, 0.0f, 1.0f);
  outR = constrain((int)lroundf(r * bScale), 0, 255);
  outG = constrain((int)lroundf(g * bScale), 0, 255);
  outB = constrain((int)lroundf(b * bScale), 0, 255);
}

// Exact 8-bit (0..255) to 10-bit PWM (0..PWM_MAX) conversion without truncation loss
inline uint16_t rgb8ToPwm10(int v, uint16_t pwmMax) {
  uint32_t clamped = (uint32_t)constrain(v, 0, 255);
  return (uint16_t)((clamped * (uint32_t)pwmMax + 127U) / 255U);
}

#endif