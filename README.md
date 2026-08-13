# ESP32 DevKit V1 + ADXL335 dashboard

Self-contained ESP32 web dashboard for a three-axis ADXL335 analog accelerometer. It samples at approximately 200 Hz and updates the browser at 25 Hz.

## Wiring

| ADXL335 | ESP32 DevKit V1 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| XOUT | GPIO 32 |
| YOUT | GPIO 33 |
| ZOUT | GPIO 34 |
| ST | Leave disconnected |

Do not power the ADXL335 from 5 V. GPIO 34 is input-only, which is suitable here. GPIOs 32–34 are ADC1 inputs, so they continue working while Wi-Fi is active.

## Configure and upload

1. Install [Visual Studio Code](https://code.visualstudio.com/) and the PlatformIO extension.
2. Copy `include/config.example.h` to `include/adxl_dashboard_config.h`.
3. Enter the SSID and password of a **2.4 GHz** Wi-Fi network in `adxl_dashboard_config.h`.
4. Connect the ESP32 by USB, open this folder in PlatformIO, and choose **Upload**.
5. Open the serial monitor at 115200 baud. It prints the dashboard address.

Command-line equivalents:

```powershell
Copy-Item include/config.example.h include/adxl_dashboard_config.h
pio run -t upload
pio device monitor -b 115200
```

If Wi-Fi is not configured or cannot connect within 15 seconds, join the fallback network:

- Network: `ADXL335-Dashboard`
- Password: `adxl335esp32`
- Address: `http://192.168.4.1`

## Calibration

For a quick start, place the board flat and still with Z pointing upward, then click **Quick zero X/Y**. This assumes nominal sensor sensitivity.

For accurate results, use the six capture buttons. For each capture, point the named axis straight upward (`+1g`) or downward (`-1g`) and hold the sensor still. After both directions of an axis are captured, its zero offset and sensitivity are calculated and saved in ESP32 non-volatile storage. Use **Reset calibration** to erase saved values.

The filter slider controls an exponential moving average. Lower values are smoother but respond more slowly. CSV capture occurs in the browser and downloads without needing flash or an SD card.

## Notes

- Roll and pitch are gravity-based estimates and are most reliable while the sensor is stationary or moving slowly.
- The ADXL335 cannot measure yaw.
- ESP32 ADCs are not precision converters. Six-position calibration substantially improves results.
- The dashboard has no authentication; use it only on a trusted local network.
