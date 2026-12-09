# Smart Campus IoT — Paper Towel Monitoring

ESP32-based local HMI/SCADA-style monitoring station for campus restrooms. A VL53L0X time-of-flight sensor measures the distance to the paper supply; a responsive, self-hosted dashboard displays its estimated fill level, alarms, trend and communication state. Telegram notifications are optional and run in a separate FreeRTOS task.

![Desktop dashboard](docs/dashboard-desktop.png)

## Features

- 1-second sensor sampling with a five-reading median; invalid readings are not presented as valid levels.
- Existing `node-towel.local` and `/api/reading` contract preserved, with additional percentage and diagnostics fields.
- Responsive Turkish UI; no CDN, cloud frontend, or external JavaScript dependencies.
- Local access over the campus LAN, or a password-protected ESP32 access point when configured.
- Telegram empty/recovery alerts with duplicate suppression and a 32-event RAM queue; retry after 15 seconds on failure.
- Python desktop demo without external dependencies or real Telegram calls.

## Architecture

```mermaid
flowchart LR
  S[VL53L0X] -->|I2C| E[ESP32]
  E --> W[HTTP server /api/reading]
  W --> P[Staff PC or phone on LAN]
  E --> Q[RAM event queue]
  Q -->|HTTPS / TLS| T[Telegram Bot API]
  T --> F[Staff phone notification]
```

## Firmware setup

1. Install Arduino IDE and **esp32 by Espressif Systems** board package; select the actual ESP32 board used by the team.
2. Install **Adafruit VL53L0X**, **UniversalTelegramBot**, and **ArduinoJson** from Library Manager (include library dependencies when prompted).
3. In `SmartCampusLocal/`, copy `config.example.h` to `config.h`. Set Wi-Fi SSID/password, a unique fallback AP password (at least 8 characters), location, and optionally Telegram token and chat ID. Do not commit this file. The example settings allow compilation with Telegram and the fallback AP disabled; the Wi-Fi placeholders must be replaced for LAN access.
4. Open `SmartCampusLocal/SmartCampusLocal.ino`, select the board and port, upload, and open Serial Monitor at 115200 baud.
5. On a computer or phone on the same LAN, open `http://node-towel.local` or the IP printed on Serial Monitor. If the LAN is unavailable, join the configured ESP32 access point and use its printed AP IP (normally `http://192.168.4.1`). A phone may say the AP has no internet; stay connected for local monitoring.

**Hardware:** The supplied team code uses GPIO 8 (SDA) and GPIO 9 (SCL). These are retained in the configuration. Verify these pins against the exact board before uploading: classic ESP32-WROOM modules commonly reserve GPIO 6–11 for flash, while ESP32-C3 GPIO 8/9 are strapping pins. Change the configuration to the verified I²C pins if required. Wire according to the sensor breakout's voltage and pin specifications. The supplied firmware is for one paper sensor; no soap measurement is fabricated.

## Calibration

| Distance | Firmware state | Estimated level |
|---|---|---:|
| ≤70 mm | FULL | 100% |
| 85 mm | MEDIUM | 75% |
| 100 mm | MEDIUM | 50% |
| 115 mm | MEDIUM | 25% |
| ≥130 mm | EMPTY | 0% |

`level = clamp(round(100 * (empty_mm - distance_mm) / (empty_mm - full_mm)), 0, 100)`.

The estimate is linear in distance, not necessarily in paper mass or sheet count. Measure actual full and empty positions and update both thresholds in `config.h`. The UI derives its percentage from the distance and those calibration thresholds. Its visual low/critical alerts use ≤20% and ≤5%, respectively; Telegram alerts use the firmware EMPTY state, confirmed over two consecutive valid sampling cycles. Recovery means no longer EMPTY, not necessarily 100% full. An initial empty measurement also triggers an alert after confirmation.

## Local API

`GET /` returns the embedded dashboard. `GET /api/reading` returns JSON, including the original `device`, `distance_mm`, `status`, `is_empty`, and `rssi` fields. Example (illustrative):

```json
{"device":"node-towel","distance_mm":100,"status":"MEDIUM","is_empty":false,"rssi":-57,"level_percent":50,"sensor_valid":true,"full_mm":70,"empty_mm":130,"wifi_connected":true,"ap_active":true,"telegram_state":"NOT_CHECKED","pending":0,"dropped":0,"sample_age_ms":45,"sequence":12}
```

`distance_mm=-1`, `status=MEASURING`, `level_percent=null` indicate no valid measurement. `rssi=null` means STA disconnected. Wi-Fi association is not proof of internet access; the Telegram field reports the last send state, not a live internet probe. The dashboard polls every 2 seconds and hides readings on communication failure. Older firmware without new diagnostic fields remains compatible: absent fields are shown as unavailable. The read-only API retains wildcard CORS for compatibility with local integrations; do not expose it to the public internet. The HTTP dashboard is intended for a trusted network, not a public or authenticated industrial deployment.

## Run without ESP32

From the repository root, run:

```sh
python local_demo.py
```

Open `http://127.0.0.1:8080`. Commands: `d 100` (distance), `p 25` (approximate percent), `error`, `offline`, `online`, `5` (JSON), `0` (exit). The demo is explicitly marked and sends no real Telegram messages. Its connectivity and queue are simulated.

Phone demo on the same trusted LAN: `python local_demo.py --host 0.0.0.0`, then open `http://<PC-LAN-IP>:8080` on the phone. On Windows, use `ipconfig` to identify the PC IPv4 address; allow the port only on a trusted/private network if prompted. Do not forward the port to the internet.

## Update the UI

Edit root `dashboard.html`, then run `python tools/embed_dashboard.py` to regenerate `SmartCampusLocal/dashboard.h` before uploading firmware. All styles and scripts are embedded; copying the HTML alone to an ESP32 does not change its firmware.

## Tests and limitations

```sh
python -m unittest discover -s tests -p 'test_*.py'
g++ -std=c++11 tests/test_level.cpp -o /tmp/campus-test && /tmp/campus-test
```

See `docs/TEST-CHECKLIST.md` for hardware acceptance tests. The dashboard trend and event history are browser-session only, not persistent logs. The firmware Telegram queue is RAM only; reboot loses unsent events. A full queue drops new events and counts them in the UI. Retries can produce duplicate messages if Telegram accepted a message but the acknowledgement was lost. TLS verification requires valid NTP time and a current Telegram root certificate from the library. The firmware is not claimed hardware-tested; confirm board, compilation, sensor accuracy and live Telegram delivery before deployment. This project provides a local monitoring HMI, not a complete industrial SCADA platform.

## Security

Never publish real Wi-Fi credentials, Telegram tokens, chat IDs or `config.h`. If a token or Wi-Fi password was shared previously, rotate it before real deployment. Keep the LAN/AP access restricted to authorized staff. This repository does not require a public GitHub Pages site for device monitoring.

## References

- [Arduino ESP32 Wi-Fi API](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html)
- [Adafruit VL53L0X](https://github.com/adafruit/Adafruit_VL53L0X)
- [Universal Arduino Telegram Bot](https://github.com/witnessmenow/Universal-Arduino-Telegram-Bot)
- [Telegram Bot API](https://core.telegram.org/bots/api)
