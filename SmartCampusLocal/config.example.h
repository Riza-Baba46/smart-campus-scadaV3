#pragma once
// Copy to config.h. Never commit config.h.
constexpr char WIFI_SSID[] = "YOUR_WIFI_SSID";
constexpr char WIFI_PASS[] = "YOUR_WIFI_PASSWORD";
constexpr char AP_SSID[] = "SmartCampus-Towel";
constexpr char AP_PASS[] = "CHANGE_ME"; // replace with a unique password (8+ characters)
constexpr char MDNS_HOST[] = "node-towel";
constexpr char BOT_TOKEN[] = ""; // empty = Telegram disabled
constexpr char CHAT_ID[] = "";
constexpr char LOCATION[] = "Mühendislik Fakültesi / Peçetelik istasyonu"; // edit for actual installation
constexpr int I2C_SDA_PIN = 8;
constexpr int I2C_SCL_PIN = 9;
constexpr int THRESHOLD_FULL_MM = 70;
constexpr int THRESHOLD_EMPTY_MM = 130;
