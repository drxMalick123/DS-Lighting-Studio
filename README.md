# DS Lighting Studio

A browser-controlled lighting project built around an ESP8266. The repository contains the Arduino firmware, RGB effect engine, and embedded web interface.

## Project contents

- **Firmware** — ESP8266 application sketch.
- **RGB engine** — lighting effect implementation.
- **Web UI** — browser interface served by the device.

## Repository layout

```text
DS-Lighting-Studio/
├── firmware/
│   └── DS_Lighting_Studio_Calibrated/
│       ├── DS_Lighting_Studio_Calibrated.ino
│       ├── ds_rgb_engine.h
│       └── ds_web_ui.h
├── docs/
│   ├── installation.md
│   ├── wiring.md
│   └── rgb-calibration.md
├── examples/
├── .gitignore
└── README.md
```

## Getting started

1. Install the Arduino IDE.
2. Install the ESP8266 board support package.
3. Install the libraries required by the firmware.
4. Open `firmware/DS_Lighting_Studio_Calibrated/DS_Lighting_Studio_Calibrated.ino`.
5. Review the wiring and configuration in the source before connecting hardware.
6. Select the correct ESP8266 board and port, then compile and upload.

See the [installation guide](docs/installation.md), [wiring notes](docs/wiring.md), and [RGB calibration notes](docs/rgb-calibration.md).

## Important

This repository organization keeps the existing firmware source intact. Hardware wiring, board settings, and library requirements should be checked against the current source and the actual hardware revision before powering the circuit.

## Contributions

Bug reports and improvement suggestions are welcome. Include the board model, wiring revision, Arduino IDE version, library versions, and complete compiler or runtime logs when reporting an issue.
