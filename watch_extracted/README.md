# Screenless AI Tracker Pod - EasyEDA Import Instructions

This is the screenless, cellular-enabled version of the kids AI tracker. You can import these files directly into EasyEDA to continue routing your PCB for JLCPCB fabrication.

## How to Import into EasyEDA Pro
1. Open EasyEDA Pro.
2. Go to `File` > `Import` > `KiCad`.
3. Select this `watch.zip` file.

## JLCPCB BOM & Component Placement
The `watch_bom.csv` file contains the exact LCSC Part Numbers for the components so JLCPCB's assembly service can automatically pick them.

### LCSC Part Numbers Included:
- **ESP32-S3-WROOM-1:** C2913202
- **SIM7080G (Cellular LTE):** C515354
- **MAX-M10S (GPS):** C2924151
- **MPU-6050 (Motion):** C24112
- **MAX30102 (Health):** C110291
- **MAX98357A (Audio Amp):** C83190
- **INMP441 (Microphone):** C112260
- **TP4056 (Charger):** C16581
- **IP5306 (Power Boost):** C190772

## Wiring "Cheat Sheet" for EasyEDA
When you open the schematic, you will need to wire these chips to the ESP32. Here is how they connect:

**📡 Cellular (SIM7080G) - UART:**
*   TXD ➡️ GPIO 17
*   RXD ➡️ GPIO 18
*   PWRKEY ➡️ GPIO 4

**📍 GPS (MAX-M10S) & 🏃 Motion (MPU-6050) & ❤️ Health (MAX30102) - I2C:**
*(These all share the same two I2C lines)*
*   SDA ➡️ GPIO 21
*   SCL ➡️ GPIO 22

**🔊 Speaker Amp (MAX98357A) - I2S Out:**
*   LRCLK ➡️ GPIO 15
*   BCLK ➡️ GPIO 16
*   DIN (Data In) ➡️ GPIO 7

**🎤 Microphone (INMP441) - I2S In:**
*   WS ➡️ GPIO 10
*   SCK ➡️ GPIO 11
*   SD (Data Out) ➡️ GPIO 12

**🕹️ Extras:**
*   Vibration Motor ➡️ GPIO 8
*   Status LED (RGB) ➡️ GPIO 48
