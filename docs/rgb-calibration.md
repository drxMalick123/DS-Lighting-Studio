# RGB calibration

Use this guide when the displayed RGB color does not match the physical LED.

1. Confirm the RGB output pin assignments in the firmware.
2. Confirm the LED type (common-anode or common-cathode).
3. Confirm whether the firmware uses active-low PWM.
4. Test red, green, and blue channels individually at low brightness.
5. Adjust calibration values only after confirming the wiring and polarity.
6. Test mixed colors and brightness levels.

Keep a note of the final pin mapping and calibration values for each hardware revision. Do not assume that settings from an older board revision apply to a new one.
