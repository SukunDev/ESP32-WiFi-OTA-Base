#include <Arduino.h>
#include <WiFi.h>

#include "lib/SoundPlayer.h"
#include "lib/ConfigManager.h"
#include "lib/WiFiProvisioner.h"
#include "lib/OTAManager.h"

#define BUZZER_PIN 17
#define RESET_BUTTON_PIN 0
#define FIRMWARE_VERSION "1.0.0"
#define VERSION_JSON_URL "https://raw.githubusercontent.com/SukunDev/ESP32-WiFi-OTA-Base/refs/heads/main/version.json"

SoundPlayer melody(BUZZER_PIN);
ConfigManager configManager;
WiFiProvisioner *provisioner;
OTAManager *otaManager;

enum SystemState
{
  STATE_INIT,
  STATE_PROVISIONING,
  STATE_CONNECTED,
  STATE_OTA_UPDATE,
  STATE_ERROR
};

SystemState currentState = STATE_INIT;
unsigned long lastWiFiCheck = 0;
unsigned long lastOTACheck = 0;
bool wasWiFiConnected = false;

void enterProvisioningMode();
void checkWiFiStatus();
void checkResetButton();
void onWiFiConnected();
void onWiFiDisconnected();
void checkAndPerformOTA();

void setup()
{
  Serial.begin(115200);
  delay(500);

  Serial.println("\n\n");
  Serial.println("╔═══════════════════════════════════════╗");
  Serial.println("║   ESP32 WiFi Provisioner v1.0         ║");
  Serial.println("║   with Secure OTA Updates             ║");
  Serial.println("╚═══════════════════════════════════════╝");

  pinMode(RESET_BUTTON_PIN, INPUT_PULLUP);

  // Initialize OTA Manager
  otaManager = new OTAManager(VERSION_JSON_URL, FIRMWARE_VERSION);
  otaManager->begin();

  // Check if this is first boot after OTA update
  if (otaManager->checkFirstBoot())
  {
    Serial.println("⚠️  First boot after OTA update - testing mode");

    // Give device 30 seconds to stabilize before validation
    Serial.println("⏳ Waiting 30 seconds for system stabilization...");
    unsigned long startTime = millis();
    while (millis() - startTime < 30000)
    {
      delay(100);
    }
  }

  configManager.printConfig();
  WiFiConfig wifiConfig = configManager.loadWiFiConfig();

  provisioner = new WiFiProvisioner(&configManager);

  if (wifiConfig.isValid)
  {
    Serial.println("📡 WiFi config found, attempting connection...");

    bool connected = provisioner->connectToWiFi(
        wifiConfig.ssid,
        wifiConfig.password,
        20000);

    if (connected)
    {
      melody.play("G5 100 20 E5 100 20 C5 200 200");
      currentState = STATE_CONNECTED;
      wasWiFiConnected = true;
      onWiFiConnected();

      // Validate boot after OTA if in testing mode
      if (otaManager->getCurrentBootState() == BOOT_TESTING)
      {
        if (otaManager->validateCurrentBoot())
        {
          melody.play("C5 100 20 E5 100 20 G5 100 20 C6 200 200");
          Serial.println("🎉 New firmware validated successfully!");
        }
      }
    }
    else
    {
      Serial.println("❌ WiFi connection failed, entering provisioning mode");
      enterProvisioningMode();
    }
  }
  else
  {
    Serial.println("⚠️  No WiFi config found");
    enterProvisioningMode();
  }
}

void loop()
{
  checkResetButton();

  switch (currentState)
  {
  case STATE_PROVISIONING:
    provisioner->update();
    break;

  case STATE_CONNECTED:
    // Check WiFi status periodically
    if (millis() - lastWiFiCheck > 3000)
    {
      checkWiFiStatus();
      lastWiFiCheck = millis();
    }

    // Check for OTA updates periodically (every hour)
    if (millis() - lastOTACheck > 3600000) // 1 hour
    {
      checkAndPerformOTA();
      lastOTACheck = millis();
    }
    break;

  case STATE_OTA_UPDATE:
    // OTA update in progress, do nothing
    break;

  case STATE_ERROR:
    delay(1000);
    break;

  default:
    break;
  }

  delay(10);
}

void enterProvisioningMode()
{
  currentState = STATE_PROVISIONING;
  melody.beep(3, 100, 100);
  provisioner->startAPMode();
}

void onWiFiConnected()
{
  Serial.println("\n✅ WiFi Connected!");
  Serial.printf("   IP Address: %s\n", WiFi.localIP().toString().c_str());
  Serial.printf("   RSSI: %d dBm\n", WiFi.RSSI());
  Serial.printf("   Device ID: %s\n", configManager.getDeviceID().c_str());
  Serial.printf("   Firmware Version: %s\n", FIRMWARE_VERSION);
}

void onWiFiDisconnected()
{
  Serial.println("\n⚠️  WiFi Disconnected!");
  melody.beep(2, 200, 200);
}

void checkWiFiStatus()
{
  bool nowConnected = (WiFi.status() == WL_CONNECTED);

  if (nowConnected && !wasWiFiConnected)
  {
    Serial.println("\n📶 WiFi reconnected!");
    Serial.printf("   IP: %s\n", WiFi.localIP().toString().c_str());
    melody.play("G5 100 20 E5 100 20 C5 200 200");
    onWiFiConnected();
  }
  else if (!nowConnected && wasWiFiConnected)
  {
    onWiFiDisconnected();
  }

  wasWiFiConnected = nowConnected;
}

void checkAndPerformOTA()
{
  if (WiFi.status() != WL_CONNECTED)
  {
    Serial.println("⚠️  Cannot check OTA: WiFi not connected");
    return;
  }

  Serial.println("\n🔄 Checking for OTA updates...");
  currentState = STATE_OTA_UPDATE;

  OTAMetadata metadata;
  if (otaManager->checkForUpdate(metadata))
  {
    Serial.println("📦 New firmware available!");
    Serial.printf("   Version: %s\n", metadata.version.c_str());

    // Play update notification sound
    melody.beep(2, 100, 100);
    delay(500);

    // Perform OTA update
    Serial.println("🚀 Starting OTA update...");

    OTAProgress progress;
    if (otaManager->performUpdate(progress))
    {
      Serial.println("✅ OTA update successful!");
      melody.play("C5 100 20 E5 100 20 G5 100 20 C6 200 200");
      // Device will restart automatically
    }
    else
    {
      Serial.printf("❌ OTA update failed: %s\n", progress.error.c_str());
      melody.beep(5, 100, 100);
      currentState = STATE_CONNECTED;
    }
  }
  else
  {
    Serial.println("ℹ️  No updates available");
    currentState = STATE_CONNECTED;
  }
}

void checkResetButton()
{
  static unsigned long buttonPressStart = 0;
  static bool buttonPressed = false;

  if (digitalRead(RESET_BUTTON_PIN) == LOW)
  {
    if (!buttonPressed)
    {
      buttonPressed = true;
      buttonPressStart = millis();
    }

    // Short press (< 3 seconds) - Check for OTA update
    if (millis() - buttonPressStart > 1000 && millis() - buttonPressStart < 3000)
    {
      if (!buttonPressed)
      {
        return;
      }
    }

    // Long press (> 5 seconds) - Factory reset
    if (millis() - buttonPressStart > 5000)
    {
      Serial.println("\n🔄 Factory reset triggered!");
      melody.beep(5, 100, 100);

      configManager.clearWiFiConfig();

      delay(1000);
      ESP.restart();
    }
  }
  else
  {
    // Button released
    if (buttonPressed)
    {
      unsigned long pressDuration = millis() - buttonPressStart;

      // Short press detected - trigger manual OTA check
      if (pressDuration >= 1000 && pressDuration < 3000)
      {
        Serial.println("\n🔍 Manual OTA check triggered!");
        melody.beep(1, 100, 100);
        checkAndPerformOTA();
      }
    }
    buttonPressed = false;
  }
}