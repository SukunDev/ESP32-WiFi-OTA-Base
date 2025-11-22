#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include <Arduino.h>
#include <Preferences.h>

struct WiFiConfig
{
  String ssid;
  String password;
  bool isValid;
};

class ConfigManager
{
private:
  Preferences preferences;
  static const char *WIFI_NAMESPACE;
  static const char *MQTT_NAMESPACE;

public:
  ConfigManager();
  ~ConfigManager();

  void saveWiFiConfig(const String &ssid, const String &password);
  WiFiConfig loadWiFiConfig();
  void clearWiFiConfig();

  String getDeviceID();
  void printConfig();
};

#endif