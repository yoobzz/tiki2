// Copy to sekrety.h (ignored by git) and fill in. Optional: without it the screen
// opens its own Wi-Fi "Tiki" with a setup page at 192.168.4.1.
#pragma once
namespace sekrety {
constexpr const char* WIFI_SSID = "your-wifi";
constexpr const char* WIFI_HASLO = "your-wifi-password";
constexpr const char* OTA_HASLO = "choose-an-ota-password";  // Wi-Fi upload (ArduinoOTA)
}
