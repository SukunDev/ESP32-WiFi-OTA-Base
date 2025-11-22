#ifndef OTA_MANAGER_H
#define OTA_MANAGER_H

#include <Arduino.h>
#include <HTTPClient.h>
#include <Update.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <mbedtls/sha256.h>
#include <mbedtls/pk.h>
#include <mbedtls/md.h>
#include <esp_ota_ops.h>

// OTA States
enum OTAState
{
  OTA_IDLE,
  OTA_CHECKING,
  OTA_DOWNLOADING,
  OTA_VERIFYING,
  OTA_INSTALLING,
  OTA_SUCCESS,
  OTA_FAILED
};

// Boot States
enum BootState
{
  BOOT_NORMAL,
  BOOT_TESTING,
  BOOT_ROLLBACK_PENDING
};

struct OTAMetadata
{
  String version;
  String firmwareURL;
  String checksum;
  String signature;
  bool isValid;
};

struct OTAProgress
{
  OTAState state;
  int percentage;
  String message;
  String error;
};

class OTAManager
{
private:
  Preferences preferences;
  static const char *OTA_NAMESPACE;
  static const char *VERSION_KEY;
  static const char *BOOT_STATE_KEY;
  static const char *BOOT_COUNT_KEY;
  static const char *LAST_CHECK_KEY;

  String currentVersion;
  String remoteVersionURL;
  BootState bootState;

  // RSA Public Key (PEM format) - REPLACE WITH YOUR PUBLIC KEY
  const char *publicKeyPEM =
      "-----BEGIN PUBLIC KEY-----\n"
      "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAxg6pwwrW97EWN174zS6j\n"
      "ILlzalNa7AoEvprcZEXgI5tVRjTkLFRG8srfXA/hK4dnuHR7CMdRXhPw7q1QHzYk\n"
      "PBA+PoxMYhga0cnyO0WAIwHz6Vd/rSMl3C0nU1hdEy9IYHbAbnIGpuUfPQdz984W\n"
      "2Nymcl/kNj+Wz1Sa44AxhtOTykkGGaBf+ZWH5M6on3gR76gz1CzLrVhzl45Z3ZHw\n"
      "D4nROUkfjz2DP3OpFzCsNRPpiK5jRdu81zaCol2m0IZScXqmI5V8XGLeBUQMcvrM\n"
      "NB6kx5TSZdBGk0hUCrsuJo13Txk7yvzp39f5OM+gGPSduV7sb49rzTleo5JZ2V5n\n"
      "RQIDAQAB\n"
      "-----END PUBLIC KEY-----\n";

  // Private methods
  bool fetchVersionJSON(OTAMetadata &metadata);
  bool downloadFirmware(const String &url, uint8_t *buffer, size_t bufferSize, size_t &downloadedSize);
  bool verifyChecksum(const uint8_t *data, size_t length, const String &expectedChecksum);
  bool verifySignature(const uint8_t *data, size_t length, const String &signature);
  bool performOTAUpdate(const uint8_t *firmwareData, size_t firmwareSize);

  void saveOTAMetadata(const OTAMetadata &metadata);
  OTAMetadata loadOTAMetadata();
  void clearOTAMetadata();

  void setBootState(BootState state);
  BootState getBootState();
  void incrementBootCount();
  int getBootCount();
  void resetBootCount();

  bool isNewerVersion(const String &remoteVersion, const String &currentVersion);
  String sha256ToString(const uint8_t *hash);
  bool base64Decode(const String &input, uint8_t *output, size_t &outputLength);

public:
  OTAManager(const String &versionURL, const String &currentVer = "1.0.0");
  ~OTAManager();

  // Initialization
  void begin();
  bool checkFirstBoot();
  bool validateCurrentBoot();
  void markBootSuccessful();
  void triggerRollback();

  // OTA Update
  bool checkForUpdate(OTAMetadata &metadata);
  bool performUpdate(OTAProgress &progress);
  bool performUpdate(); // Simplified version

  // Getters
  String getCurrentVersion() { return currentVersion; }
  BootState getCurrentBootState() { return bootState; }
  unsigned long getLastCheckTime();

  // Settings
  void setAutoCheckInterval(unsigned long intervalMs);
  bool shouldCheckForUpdate();
};

#endif