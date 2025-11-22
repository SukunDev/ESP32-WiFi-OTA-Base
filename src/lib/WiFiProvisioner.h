#ifndef WIFI_PROVISIONER_H
#define WIFI_PROVISIONER_H

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include "ConfigManager.h"

class WiFiProvisioner
{
private:
  WebServer *server;
  ConfigManager *configManager;
  bool isAPMode;

  static const char *AP_SSID;
  static const char *AP_PASSWORD;
  static const int AP_CHANNEL = 1;

  String htmlPage;
  String successPage;

  void setupWebServer();
  void handleRoot();
  void handleScan();
  void handleSave();
  void handleNotFound();
  void buildHTMLPages();

  static WiFiProvisioner *instance;
  static void staticHandleRoot();
  static void staticHandleScan();
  static void staticHandleSave();
  static void staticHandleNotFound();

public:
  WiFiProvisioner(ConfigManager *config);
  ~WiFiProvisioner();

  void startAPMode();
  void stopAPMode();
  bool connectToWiFi(const String &ssid, const String &password, int timeout = 30000);
  bool isInAPMode() { return isAPMode; }
  void update();
};

#endif