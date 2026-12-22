# Wiring notes

The exact wiring must match the pin definitions in the firmware and the hardware revision being used.

Before connecting the circuit:

1. Open the main `.ino` file and inspect its pin definitions.
2. Confirm the I2C address and pin mapping of the I/O expander.
3. Confirm whether the RGB LED or strip is common-anode or common-cathode and whether its outputs are active-low.
4. Confirm the LED supply voltage and current requirements independently of the ESP8266 logic supply.
5. Join grounds where the circuit design requires a common reference.
6. Use suitable driver stages for loads that exceed GPIO or expander ratings.

**Safety:** Never power high-current LED loads directly from ESP8266 GPIO pins. Verify polarity and voltage before applying power.
