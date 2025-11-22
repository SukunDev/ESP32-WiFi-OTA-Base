#include "ConfigManager.h"

const char *ConfigManager::WIFI_NAMESPACE = "wifi";

ConfigManager::ConfigManager() {}

ConfigManager::~ConfigManager()
{
  preferences.end();
}

void ConfigManager::saveWiFiConfig(const String &ssid, const String &password)
{
  preferences.begin(WIFI_NAMESPACE, false);
  preferences.putString("ssid", ssid);
  preferences.putString("password", password);
  preferences.putBool("configured", true);
  preferences.end();

  Serial.println("✅ WiFi config saved");
  Serial.printf("   SSID: %s\n", ssid.c_str());
}

WiFiConfig ConfigManager::loadWiFiConfig()
{
  WiFiConfig config;

  preferences.begin(WIFI_NAMESPACE, true);
  config.isValid = preferences.getBool("configured", false);

  if (config.isValid)
  {
    config.ssid = preferences.getString("ssid", "");
    config.password = preferences.getString("password", "");
  }

  preferences.end();
  return config;
}

void ConfigManager::clearWiFiConfig()
{
  preferences.begin(WIFI_NAMESPACE, false);
  preferences.clear();
  preferences.end();
  Serial.println("🗑️ WiFi config cleared");
}

String ConfigManager::getDeviceID()
{
  uint64_t chipid = ESP.getEfuseMac();
  char chipID[17];
  sprintf(chipID, "%04X%08X", (uint16_t)(chipid >> 32), (uint32_t)chipid);
  return String(chipID);
}

void ConfigManager::printConfig()
{
  WiFiConfig wifiConf = loadWiFiConfig();

  Serial.println("\n========================================");
  Serial.println("📋 Device Configuration");
  Serial.println("========================================");
  Serial.printf("Device ID: %s\n", getDeviceID().c_str());
  Serial.printf("WiFi Valid: %s\n", wifiConf.isValid ? "Yes" : "No");
  if (wifiConf.isValid)
  {
    Serial.printf("  SSID: %s\n", wifiConf.ssid.c_str());
  }
  Serial.println("========================================\n");
}