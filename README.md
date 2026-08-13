# ESP32 DevKit V1 + MPU9150 3D orientation dashboard

A self-contained ESP32 web dashboard for the MPU9150 nine-axis motion sensor. It reads the accelerometer, gyroscope, and internal AK8975 magnetometer, performs quaternion sensor fusion, and displays live roll, pitch, yaw, raw measurements, and a rotating 3D model.

## Wiring

| MPU9150 | ESP32 DevKit V1 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| AD0 | GND (`0x68`) |
| INT | Optional / disconnected |
| EDA | Disconnected |
| ECL | Disconnected |

Use 3.3 V unless your exact breakout explicitly documents an onboard regulator and level shifting.

## Build and upload

1. Install PlatformIO.
2. Copy `include/mpu9150_config.example.h` to `include/mpu9150_config.h`.
3. Enter the credentials for a 2.4 GHz Wi-Fi network.
4. Connect the ESP32 and upload:

```powershell
python -m platformio run -e esp32dev -t upload --upload-port COM5
```

The private `include/mpu9150_config.h` file is ignored by Git. If Wi-Fi connection fails, the ESP32 starts the configured fallback access point. With the example values its address is `http://192.168.4.1`.

## Calibration

1. Keep the module completely still and click **Calibrate gyro**.
2. Click **Calibrate magnetometer (30 s)**.
3. Slowly rotate the module through every orientation until 30 seconds has elapsed.
4. Keep the sensor away from magnets, speakers, steel, and high-current wiring during calibration and normal heading measurements.

Calibration is stored in ESP32 non-volatile storage. The **Zero displayed yaw** button changes only the browser display zero and does not overwrite magnetometer calibration.

## I2C scanner

A separate diagnostic build target is included:

```powershell
python -m platformio run -e i2c_scanner -t upload --upload-port COM5
```

A correctly connected MPU9150 appears at `0x68`. After the MPU enables I2C bypass, its AK8975 magnetometer is available at `0x0C`.

## Notes

- Yaw depends on the magnetometer and therefore requires good calibration.
- Nearby ferrous material can deflect the reported heading.
- The dashboard and sensor driver are embedded in the firmware; no external web service or sensor library is required.