# DriveGuard Wireless

## Setup

1. Upload esp32/DriveGuard/DriveGuard.ino once via Arduino IDE using ESP32 Dev Module. Then power the ESP32 and L293D from suitable supplies. The ESP32 still requires power when USB data is disconnected.
2. Join **DriveGuard-ESP32** in Windows Wi-Fi settings with password **DG-7m49K2qN**. Stay connected if Windows says the network has no internet. This is a direct Wi-Fi network, so no router is needed. On a single Wi-Fi adapter it can replace your normal Wi-Fi connection.
3. Launch DriveGuard.exe, select **Wi-Fi (DriveGuard-ESP32)** and click **Connect**. Check for a Wi-Fi ACK. You can still choose a USB COM port when bench testing. Only one transport controls alerts at a time.
4. While safely parked, stop monitoring and click **Test alerts (3 s)**. Confirm the red LED, buzzer, extra LED and motor respond. Restart monitoring afterward.

The Wi-Fi access point is 192.168.4.1, TCP port 4210. Use this on a trusted bench setup. Change AP_PASSWORD in the sketch if needed and reflash. The Wi-Fi password controls access to the network. DG1 acknowledges commands and is shared with USB. The firmware stops the motor if it loses a valid heartbeat for 1.5 seconds or detects a Wi-Fi controller disconnect.

## Wiring

The two L293D pairs were swapped in firmware. Move no wires if the motor is already on GPIO26/25 and the extra LED is already on GPIO33/32.

| Device | First input | Second input |
|---|---|---|
| Vibration motor | GPIO26 | GPIO25 |
| Extra alert LED | GPIO33 | GPIO32 |

Original active-low outputs are yellow GPIO15, green GPIO5, red GPIO22 and buzzer GPIO23. When active, the first input of an L293D pair is HIGH and the second LOW. The motor pulses during WARNING and CRITICAL/TEST. The extra LED is steady during WARNING and CRITICAL/TEST, and blinks on a fault. Both are off during REST, NORMAL and CALIBRATING.

The optional test sketch under esp32/DriveGuardPeripheralTest uses the swapped pins. It temporarily replaces the wireless firmware and runs on serial command t at 115200 baud.

## Build

Run build_windows.bat for the portable folder. Open installer.iss in Inno Setup and compile if you want an installer. Keep _internal beside DriveGuard.exe when using the portable version.
