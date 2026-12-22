#ifndef DS_WEB_UI_H
#define DS_WEB_UI_H
#include
const char PAGE[] PROGMEM = R"HTML(
DS Lighting Studio — 260 RGB + 50 Chaser Effects
DS LIGHTING STUDIO
ULTIMATE ANIMATION CONSOLE · 260 RGB & 50 CHASER EFFECTS
● ESP8266 HARDWARE
Chaser channels0 / 12
Chaser effects50
RGB effects260
Playlist0
◈ Studio🌈 RGB Effects▶ Auto Playlist⚙ Customization🎯 RGB Calibration
LIVE OUTPUT PREVIEW
RGB 01 · THREE SHARED CHANNELS (R / G / B)
#000000
CHASER OUTPUTS · CHANNEL CONTROL
MANUAL
Quick enable profileCUSTOM — LED 4, 6, 8, 10, 12ENABLE LED 1–4ENABLE LED 1–8ENABLE LED 1–10ENABLE LED 1–12Individual channel enable / disable
Only checked channels can be used by chaser effects. Quick profiles enable the first 4, 8, 10 or 12 channels. CUSTOM restores LED 4, 6, 8, 10 and 12.
ALL ENABLED ONALL OFFRANDOM ENABLEDⅡ PAUSE CHASER
▶ MASTER START■ MASTER STOP
CHASER EFFECTS (50)
Speed 150 ms
▶ PLAY■ STOP＋ ADD CHASER TO PLAYLIST
Choose any of 50 chaser effects running on the ESP8266 and add it as its own playlist step.
💡 CUSTOM LED CHASER SEQUENCE EDITOR
0 / 8 SAVED
Create a sequence by selecting exactly which of the 12 LEDs should turn ON in each step. Each step has its own duration. Saved sequences run directly on ESP8266 and remain in LittleFS.
Sequence name
Saved sequences— New sequence —
＋ ADD STEP👁 PREVIEW■ STOP PREVIEW＋ ADD CUSTOM CHASER TO PLAYLIST
1
2
3
4
5
6
7
8
9
10
11
12
Preview idle.
💾 SAVE TO LITTLEFS▶ RUN ON ESP8266🗑 DELETE■ STOP HARDWARE
RGB EFFECT BROWSER & CONTROLS
PWM MODE: AUTO
RGB Operating Mode
Normal Mode — Single Effect
Playlist Mode — Automated Sequence
Layer Mode — Dual Effect Blending
Custom Mode — LittleFS Sequence
Physical RGB output slot
RGB 01 (Single Physical Output)
Browse & select RGB effect (001–260)
Selected RGB effect
#001 · Prism Rainbow (Preview)
RGB PWM mode (AUTO / OFF / ON)
AUTO — Normal PWM
OFF — Digital ON/OFF (PWM Off)
ON — Normal PWM
RGB channel combination
RGB — Red + Green + Blue
R — Red only
G — Green only
B — Blue only
RG — Red + Green
RB — Red + Blue
GB — Green + Blue
▶ PLAY
Ⅱ PAUSE
↻ RESUME
■ STOP
Master brightness 100%
🎛 RGB LIGHTING STUDIO & CUSTOM SEQUENCE EDITOR
EXPAND
DirectionForwardReverse
Repeat Count (0=Infinite) 0
Fade Time 400 ms
Delay Time 0 ms
Layer Mode (Native ESP8266 Blend) Enable Layer
Secondary Effect
Blend ModeAdditiveMultiplyBreathe ModPulse ModHue Shift
Layer Intensity 50%
Layer Speed 50%
Custom RGB Visual Sequence Editor (LittleFS)0 Saved
Saved Custom Effects
-- New Custom Effect --
Effect Name
Sequence Speed 50%
Sequence Brightness 100%
Repeat Count (0=Loop) 0
＋ ADD STEP
👁 LIVE PREVIEW
Ⅱ PAUSE PREVIEW
▶ RESUME PREVIEW
■ STOP PREVIEW
💾 SAVE TO LITTLEFS
▶ RUN ON ESP8266
⧉ DUPLICATE
🗑 DELETE
Preview idle · browser only
Single physical RGB output on ESP8266. All animations execute natively on ESP8266 firmware.
ACTIVITY LOG
Studio ready. Select an effect to begin.
CLEAR LOG
HARDWARE PROFILE
NodeMCU ESP8266 · PCF8574T · 12 chaser LEDs · 1 common-anode RGB LED with MOSFET drivers.
Connected to ESP8266 hardware at 192.168.4.1. All 260 RGB and 50 chaser effects run directly on the ESP8266.
260 BUILT-IN + CUSTOM RGB EFFECTS
260 + CUSTOM
Physical RGB output slotRGB 01 (Single Physical Output)
Search effect
🔗 SYNC MODE: OFF
ADD ALL 260 + CUSTOM RGB TO PLAYLISTSTOP RGB
Hardware drives 1 physical RGB output; speed, brightness, smoothness, scale, direction, fade, delay, and repeat apply independently.
SELECTED RGB CUSTOMIZATION
Effect speed 50%
Brightness 100%
Smoothness 75%
Effect scale 50%
▶ STARTⅡ PAUSEOFF▶ START EFFECT
MASTER PLAYBACK CONTROL
READY
Ready — choose a playlist below
0.0 sec10 sec per step
Time per step3 seconds5 seconds10 seconds15 seconds30 seconds60 seconds
TransitionSmoothInstantFade
Playlist orderIn orderShuffle
When finishedStop after one runRepeat continuously
▶ PLAY PLAYLIST🌈 PLAY RGB ONLY💡 PLAY CHASER ONLY■ STOP ALL
Save Current Playlist Name
Saved LittleFS Playlists
💾 SAVE PLAYLIST📂 LOAD PLAYLIST🗑 DELETE PLAYLIST
Master mode runs the RGB and chaser queues side-by-side on the ESP8266. If one queue has fewer items, it wraps around while the other continues.
🌈 RGB EFFECT PLAYLIST
0 effects
Choose an effect here and press ADD. You can also press the ＋ beside any effect in the RGB Effects library. Adding an effect does not require starting it first.
Choose RGB effect to add
Selected effect preview
Prism Rainbow
RGB playlist step modeDIRECT — queue step effectOFFSET — step + offset effect
Physical RGB outputRGB 01 (Single Physical Output)RGB 01 (Selected)RGB 01 (Single Physical Output)RGB 01 (Single Physical Output)
RGB speed modeManual — use sliderAuto — sweep slow to fastRandom — new speed each step
RGB manual speed 50%
RGB brightness
Transition smoothness
Offset step shift
＋ ADD CHOSEN RGB EFFECT＋ ADD ALL 260 + CUSTOM RGB EFFECTS⇄ SHUFFLE RGB QUEUECLEAR RGB QUEUE
No RGB effects added yet.
💡 LED CHASER PLAYLIST
0 patterns
Build a separate LED animation show. Each step uses the chaser pattern selected below.
Chaser pattern
Chaser speed modeManual — use sliderAuto — sweep slow to fastRandom — new speed each step
Chaser manual speed 150 ms
DirectionForwardReverseBounceAlternate
LED density / trail
Chaser brightness
Pattern repeats per step1 cycle2 cycles3 cycles5 cycles
＋ ADD SELECTED PATTERN＋ ADD ALL PATTERNS⇄ SHUFFLE CHASER QUEUECLEAR CHASER QUEUE
No chaser patterns added yet.
MANUAL RGB MIXER
Physical RGB output slotRGB 01 (Single Physical Output)
APPLY MANUAL COLOURSAVE PRESET
LITTLEFS BACKUP & RESTORE
Export or import custom RGB effects and playlists safely without silent overwrites.
⬇ DOWNLOAD BACKUP JSON⬆ IMPORT BACKUP JSON
Overwrite matching names on restore (unchecked keeps both)
GLOBAL OPTIONS
Master brightness 100%Default effect speedEffect transition smoothness
SAVED PRESETS
No saved presets.
RESET DEMO
🎯 RGB COLOUR CALIBRATION
CALIBRATION ONSAVED
Enable RGB Colour Calibration (applies to all effects, custom sequences & playlists)
PHYSICAL COMMON-ANODE RGB OUTPUT (ACTIVE-LOW PWM)
#000000
RGB(0, 0, 0) · PWM(0, 0, 0)
💾 SAVE CALIBRATION TO LITTLEFS↺ RESET ALL CALIBRATION
Live adjustments update the physical RGB LED immediately in RAM. Press SAVE CALIBRATION TO LITTLEFS to persist across ESP8266 restarts without unnecessary flash wear.
GLOBAL RGB CHANNEL CALIBRATION
↺ RESET 100%
Balance Red, Green and Blue LED efficiency globally across all 260 built-in effects, custom sequences, layer blends and playlists.
Red channel calibration 100%
Green channel calibration 100%
Blue channel calibration 100%
PHYSICAL RGB LIVE TESTING
TEST IDLE
Test colours directly on the physical LED. Starting a test pauses any running RGB effect safely without overwriting it; stopping restores your previous effect.
HEX colour & picker
Quick test actions
👁 TEST LED■ STOP TEST
Test Red 255 (100%)
Test Green 100 (39%)
Test Blue 0 (0%)
RED 100%
GREEN 100%
BLUE 100%
WHITE TEST
ORANGE TEST (100/4/0%)
CUSTOM TEST
↻ RESTORE PREVIOUS RUNNING EFFECT
INDIVIDUAL COLOUR PRESETS (14 + CUSTOM)
0 / 12 CUSTOM
Select any colour preset below to fine-tune its exact R, G and B values for your physical LED, test it live, or save custom colour presets.
Selected: OrangeBUILT-IN PRESET
Preset / Custom Name
Preset HEX & Picker
Preset Red 255 (100%)
Preset Green 100 (39%)
Preset Blue 0 (0%)
👁 TEST PRESET ON LED
✓ UPDATE PRESET
↺ RESTORE DEFAULT
＋ SAVE AS NEW CUSTOM PRESET
🗑 DELETE CUSTOM PRESET
DS LIGHTING STUDIO · 260 RGB & 50 Chaser effects · Running on ESP8266 firmware
)HTML";
#endif