# Installation

## Requirements

- Arduino IDE
- ESP8266 board support package
- Libraries included by or required by the firmware source

## Setup

1. Install and open Arduino IDE.
2. Add ESP8266 board support using the Boards Manager.
3. Install the libraries referenced by the firmware. Check the include statements at the top of the sketch for the exact library names.
4. Open `firmware/DS_Lighting_Studio_Calibrated/DS_Lighting_Studio_Calibrated.ino`.
5. Select the ESP8266 board that matches your hardware.
6. Select the correct serial port.
7. Compile the sketch.
8. Connect the device and upload after checking the wiring and power requirements.

## Troubleshooting

- If compilation fails, check that every required library is installed and that the selected board is correct.
- If upload fails, check the USB cable, serial port, driver, and boot mode.
- If the device starts but lighting does not work, disconnect power and re-check the pin mapping, common-anode/common-cathode type, and supply connections.

Do not connect or disconnect LED power wiring while the circuit is energized.
