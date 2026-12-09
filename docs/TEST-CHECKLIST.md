# Hardware acceptance checklist / Donanım test listesi

- [ ] Confirm exact ESP32 model and safe I²C pins. Compile with the selected board.
- [ ] Confirm sensor detection at startup, correct distance and calibration at actual full/empty positions.
- [ ] Disconnect sensor / block measurement: panel reports invalid, never a fake empty/normal reading.
- [ ] Open dashboard on PC and phone over the same Wi-Fi; compare values to Serial Monitor.
- [ ] Internet outage, LAN still up: dashboard continues updating; trigger empty and verify event queues.
- [ ] Restore internet and NTP access; verify queued Telegram events arrive in order, with occurrence uptime.
- [ ] Keep sensor EMPTY: no repeated notifications. Refill above EMPTY and confirm one recovery notice.
- [ ] Restart device with paper already empty: verify one initial empty notification.
- [ ] Disable router and join the configured ESP32 AP; open its printed IP from a phone.
- [ ] Disconnect/reconnect Wi-Fi; confirm mDNS or printed IP works again.
- [ ] Verify credentials are excluded from Git and access is restricted to trusted users.

Host-side tests validate level calculations and the alarm gate, not physical sensor readings, Wi-Fi radio or Telegram delivery. Browser histories reset when reloaded; queue does not survive power loss.

## Package verification

- Host C++ unit test: passed (distance boundaries, rounding, initial empty, duplicate suppression, recovery and invalid readings).
- Python unit tests: 3 passed (calibration, simulated queue, actual local HTTP response).
- Chromium UI tests: passed at 1440, 320, 390 and 768 px; tested low/critical/empty states, invalid readings, original five-field API and communication failure. Direct browser navigation to localhost was blocked by the test environment, so the UI was loaded in-memory and the JSON requests bridged to the actual Python HTTP server. Real phone/LAN tests remain pending.
- Arduino toolchain and physical board were unavailable; firmware compilation, electrical validation and live Telegram tests remain pending.
