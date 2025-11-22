#include "OTAManager.h"

const char *OTAManager::OTA_NAMESPACE = "ota";
const char *OTAManager::VERSION_KEY = "version";
const char *OTAManager::BOOT_STATE_KEY = "boot_state";
const char *OTAManager::BOOT_COUNT_KEY = "boot_count";
const char *OTAManager::LAST_CHECK_KEY = "last_check";

OTAManager::OTAManager(const String &versionURL, const String &currentVer)
{
  remoteVersionURL = versionURL;
  currentVersion = currentVer;
  bootState = BOOT_NORMAL;
}

OTAManager::~OTAManager()
{
  preferences.end();
}

void OTAManager::begin()
{
  preferences.begin(OTA_NAMESPACE, false);

  String storedVersion = preferences.getString(VERSION_KEY, "");
  if (storedVersion.length() > 0)
  {
    currentVersion = storedVersion;
  }

  bootState = (BootState)preferences.getInt(BOOT_STATE_KEY, BOOT_NORMAL);

  Serial.println("\n========================================");
  Serial.println("🔄 OTA Manager Initialized");
  Serial.println("========================================");
  Serial.printf("Current Version: %s\n", currentVersion.c_str());
  Serial.printf("Boot State: %d\n", bootState);
  Serial.printf("Boot Count: %d\n", getBootCount());
  Serial.println("========================================\n");

  preferences.end();
}

bool OTAManager::checkFirstBoot()
{
  preferences.begin(OTA_NAMESPACE, false);
  BootState state = (BootState)preferences.getInt(BOOT_STATE_KEY, BOOT_NORMAL);
  preferences.end();

  if (state == BOOT_TESTING)
  {
    incrementBootCount();
    int bootCount = getBootCount();

    Serial.printf("⚠️  Boot state: TESTING (attempt %d/3)\n", bootCount);

    if (bootCount > 3)
    {
      Serial.println("❌ Boot count exceeded, triggering rollback!");
      triggerRollback();
      return false;
    }

    return true;
  }

  return false;
}

bool OTAManager::validateCurrentBoot()
{
  if (bootState != BOOT_TESTING)
  {
    return true;
  }

  unsigned long uptime = millis();
  bool wifiConnected = WiFi.status() == WL_CONNECTED;

  Serial.println("\n🔍 Validating boot...");
  Serial.printf("   Uptime: %lu ms\n", uptime);
  Serial.printf("   WiFi: %s\n", wifiConnected ? "Connected" : "Disconnected");

  if (uptime > 30000 && wifiConnected)
  {
    Serial.println("✅ Boot validation passed!");
    markBootSuccessful();
    return true;
  }

  return false;
}

void OTAManager::markBootSuccessful()
{
  preferences.begin(OTA_NAMESPACE, false);
  preferences.putInt(BOOT_STATE_KEY, BOOT_NORMAL);
  preferences.putInt(BOOT_COUNT_KEY, 0);
  preferences.end();

  const esp_partition_t *running = esp_ota_get_running_partition();
  esp_ota_img_states_t ota_state;

  if (esp_ota_get_state_partition(running, &ota_state) == ESP_OK)
  {
    if (ota_state == ESP_OTA_IMG_PENDING_VERIFY)
    {
      esp_ota_mark_app_valid_cancel_rollback();
      Serial.println("✅ OTA partition marked as valid");
    }
  }

  bootState = BOOT_NORMAL;
  Serial.println("✅ Boot marked successful, system stable");
}

void OTAManager::triggerRollback()
{
  Serial.println("\n🔄 Triggering OTA rollback...");

  const esp_partition_t *running = esp_ota_get_running_partition();
  const esp_partition_t *last_valid = esp_ota_get_last_invalid_partition();

  if (last_valid != NULL)
  {
    Serial.printf("   Rolling back to partition: %s\n", last_valid->label);
    esp_ota_set_boot_partition(last_valid);

    preferences.begin(OTA_NAMESPACE, false);
    preferences.putInt(BOOT_STATE_KEY, BOOT_NORMAL);
    preferences.putInt(BOOT_COUNT_KEY, 0);
    preferences.end();

    delay(1000);
    ESP.restart();
  }
  else
  {
    Serial.println("❌ No valid partition found for rollback!");
  }
}

bool OTAManager::checkForUpdate(OTAMetadata &metadata)
{
  Serial.println("\n🔍 Checking for OTA updates...");
  Serial.printf("   Remote URL: %s\n", remoteVersionURL.c_str());

  if (!fetchVersionJSON(metadata))
  {
    Serial.println("❌ Failed to fetch version info");
    return false;
  }

  Serial.printf("   Remote Version: %s\n", metadata.version.c_str());
  Serial.printf("   Current Version: %s\n", currentVersion.c_str());

  if (isNewerVersion(metadata.version, currentVersion))
  {
    Serial.println("✅ New version available!");
    return true;
  }

  Serial.println("ℹ️  Already up to date");
  return false;
}

bool OTAManager::fetchVersionJSON(OTAMetadata &metadata)
{
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.begin(remoteVersionURL);
  http.setTimeout(10000);

  int httpCode = http.GET();

  if (httpCode != HTTP_CODE_OK)
  {
    Serial.printf("❌ HTTP GET failed: %d\n", httpCode);
    http.end();
    return false;
  }

  String payload = http.getString();
  http.end();

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, payload);

  if (error)
  {
    Serial.printf("❌ JSON parse failed: %s\n", error.c_str());
    return false;
  }

  metadata.version = doc["version"].as<String>();
  metadata.firmwareURL = doc["firmware_url"].as<String>();
  metadata.checksum = doc["checksum"].as<String>();
  metadata.signature = doc["signature"].as<String>();
  metadata.isValid = true;

  return true;
}

bool OTAManager::performUpdate()
{
  OTAProgress progress;
  return performUpdate(progress);
}

bool OTAManager::performUpdate(OTAProgress &progress)
{
  progress.state = OTA_CHECKING;
  progress.percentage = 0;
  progress.message = "Checking for updates...";

  OTAMetadata metadata;
  if (!checkForUpdate(metadata))
  {
    progress.state = OTA_FAILED;
    progress.error = "No update available or fetch failed";
    return false;
  }

  saveOTAMetadata(metadata);

  progress.state = OTA_DOWNLOADING;
  progress.percentage = 10;
  progress.message = "Downloading and installing firmware...";

  if (!downloadAndInstallFirmware(metadata.firmwareURL, metadata))
  {
    progress.state = OTA_FAILED;
    progress.error = "Firmware download or installation failed";
    return false;
  }

  progress.percentage = 100;
  progress.state = OTA_SUCCESS;
  progress.message = "Update complete! Rebooting...";

  setBootState(BOOT_TESTING);
  resetBootCount();

  preferences.begin(OTA_NAMESPACE, false);
  preferences.putString(VERSION_KEY, metadata.version);
  preferences.end();

  Serial.println("✅ OTA update successful! Rebooting in 3 seconds...");
  delay(3000);
  ESP.restart();

  return true;
}

bool OTAManager::downloadAndInstallFirmware(const String &url, OTAMetadata &metadata)
{
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.useHTTP10(true);
  http.setTimeout(60000);
  http.begin(url);

  int httpCode = http.GET();
  if (httpCode != HTTP_CODE_OK)
  {
    Serial.printf("❌ Firmware download failed: %d\n", httpCode);
    http.end();
    return false;
  }

  int contentLength = http.getSize();
  if (contentLength <= 0)
  {
    Serial.println("❌ Content-Length not available");
    http.end();
    return false;
  }

  Serial.printf("📦 Firmware size: %d bytes\n", contentLength);

  if (!Update.begin(contentLength))
  {
    Serial.printf("❌ Update.begin failed: %s\n", Update.errorString());
    http.end();
    return false;
  }

  const size_t BUFFER_SIZE = 8192;
  uint8_t *buffer = (uint8_t *)malloc(BUFFER_SIZE);
  if (!buffer)
  {
    Serial.println("❌ Memory allocation failed");
    http.end();
    return false;
  }

  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts(&ctx, 0);

  WiFiClient *stream = http.getStreamPtr();
  size_t totalWritten = 0;
  int lastProgress = 0;

  Serial.println("📥 Downloading and installing firmware...");

  while (http.connected())
  {
    size_t available = stream->available();
    if (available)
    {
      size_t toRead = min(available, BUFFER_SIZE);
      int bytesRead = stream->readBytes(buffer, toRead);

      mbedtls_sha256_update(&ctx, buffer, bytesRead);

      size_t written = Update.write(buffer, bytesRead);
      if (written != bytesRead)
      {
        Serial.printf("❌ Write failed: %d/%d bytes\n", written, bytesRead);
        free(buffer);
        http.end();
        Update.abort();
        return false;
      }

      totalWritten += bytesRead;

      if (totalWritten / 10240 != lastProgress)
      {
        lastProgress = totalWritten / 10240;
        Serial.printf("   Progress: %d KB\n", totalWritten / 1024);
      }

      delay(1);
    }
  }

  uint8_t hash[32];
  mbedtls_sha256_finish(&ctx, hash);
  mbedtls_sha256_free(&ctx);

  String computedChecksum = sha256ToString(hash);
  Serial.printf("✅ Download complete: %d bytes\n", totalWritten);
  Serial.printf("   Expected: %s\n", metadata.checksum.c_str());
  Serial.printf("   Computed: %s\n", computedChecksum.c_str());

  if (!computedChecksum.equalsIgnoreCase(metadata.checksum))
  {
    Serial.println("❌ Checksum verification failed");
    free(buffer);
    http.end();
    Update.abort();
    return false;
  }

  if (!Update.end(true))
  {
    Serial.printf("❌ Update.end failed: %s\n", Update.errorString());
    free(buffer);
    http.end();
    return false;
  }

  free(buffer);
  http.end();
  Serial.println("✅ Firmware flashed successfully");

  return true;
}

bool OTAManager::downloadFirmware(const String &url, uint8_t **buffer, size_t &downloadedSize)
{
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.useHTTP10(true);
  http.setTimeout(60000);
  http.begin(url);

  int httpCode = http.GET();
  if (httpCode != HTTP_CODE_OK)
  {
    Serial.printf("❌ Firmware download failed: %d\n", httpCode);
    http.end();
    return false;
  }

  int contentLength = http.getSize();
  if (contentLength <= 0)
  {
    Serial.println("❌ Content-Length not available");
    http.end();
    return false;
  }

  Serial.printf("📦 Firmware size: %d bytes\n", contentLength);

  *buffer = (uint8_t *)malloc(contentLength);
  if (!*buffer)
  {
    Serial.println("❌ Memory allocation failed");
    http.end();
    return false;
  }

  WiFiClient *stream = http.getStreamPtr();
  downloadedSize = 0;
  int lastProgress = 0;

  Serial.println("📥 Downloading firmware...");

  while (http.connected() && (downloadedSize < contentLength))
  {
    size_t available = stream->available();
    if (available)
    {
      size_t toRead = min(available, (size_t)(contentLength - downloadedSize));
      int bytesRead = stream->readBytes(*buffer + downloadedSize, toRead);
      downloadedSize += bytesRead;

      if (downloadedSize / 10240 != lastProgress)
      {
        lastProgress = downloadedSize / 10240;
        Serial.printf("   Progress: %d KB\n", downloadedSize / 1024);
      }
    }
    delay(1);
  }

  http.end();
  Serial.printf("✅ Download complete: %d bytes\n", downloadedSize);

  if (downloadedSize != contentLength)
  {
    Serial.printf("❌ Incomplete download: %d/%d bytes\n", downloadedSize, contentLength);
    free(*buffer);
    *buffer = NULL;
    return false;
  }

  return true;
}

bool OTAManager::verifyChecksum(const uint8_t *data, size_t length, const String &expectedChecksum)
{
  uint8_t hash[32];
  mbedtls_sha256_context ctx;

  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts(&ctx, 0);
  mbedtls_sha256_update(&ctx, data, length);
  mbedtls_sha256_finish(&ctx, hash);
  mbedtls_sha256_free(&ctx);

  String computedChecksum = sha256ToString(hash);

  Serial.printf("   Expected: %s\n", expectedChecksum.c_str());
  Serial.printf("   Computed: %s\n", computedChecksum.c_str());

  return computedChecksum.equalsIgnoreCase(expectedChecksum);
}

bool OTAManager::verifySignature(const uint8_t *data, size_t length, const String &signature)
{

  uint8_t decodedSig[512];
  size_t sigLength = 0;

  if (!base64Decode(signature, decodedSig, sigLength))
  {
    Serial.println("❌ Signature decode failed");
    return false;
  }

  uint8_t hash[32];
  mbedtls_sha256_context sha_ctx;
  mbedtls_sha256_init(&sha_ctx);
  mbedtls_sha256_starts(&sha_ctx, 0);
  mbedtls_sha256_update(&sha_ctx, data, length);
  mbedtls_sha256_finish(&sha_ctx, hash);
  mbedtls_sha256_free(&sha_ctx);

  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);

  int ret = mbedtls_pk_parse_public_key(&pk, (const unsigned char *)publicKeyPEM, strlen(publicKeyPEM) + 1);
  if (ret != 0)
  {
    Serial.printf("❌ Public key parse failed: -0x%04x\n", -ret);
    mbedtls_pk_free(&pk);
    return false;
  }

  ret = mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, 32, decodedSig, sigLength);
  mbedtls_pk_free(&pk);

  if (ret != 0)
  {
    Serial.printf("❌ Signature verification failed: -0x%04x\n", -ret);
    return false;
  }

  return true;
}

bool OTAManager::performOTAUpdate(const uint8_t *firmwareData, size_t firmwareSize)
{
  if (!Update.begin(firmwareSize))
  {
    Serial.printf("❌ Update.begin failed: %s\n", Update.errorString());
    return false;
  }

  size_t written = Update.write(const_cast<uint8_t *>(firmwareData), firmwareSize);
  if (written != firmwareSize)
  {
    Serial.printf("❌ Write failed: %d/%d bytes\n", written, firmwareSize);
    Update.abort();
    return false;
  }

  if (!Update.end(true))
  {
    Serial.printf("❌ Update.end failed: %s\n", Update.errorString());
    return false;
  }

  Serial.println("✅ Firmware flashed successfully");
  return true;
}

void OTAManager::setBootState(BootState state)
{
  preferences.begin(OTA_NAMESPACE, false);
  preferences.putInt(BOOT_STATE_KEY, state);
  preferences.end();
  bootState = state;
}

BootState OTAManager::getBootState()
{
  preferences.begin(OTA_NAMESPACE, true);
  BootState state = (BootState)preferences.getInt(BOOT_STATE_KEY, BOOT_NORMAL);
  preferences.end();
  return state;
}

void OTAManager::incrementBootCount()
{
  preferences.begin(OTA_NAMESPACE, false);
  int count = preferences.getInt(BOOT_COUNT_KEY, 0);
  preferences.putInt(BOOT_COUNT_KEY, count + 1);
  preferences.end();
}

int OTAManager::getBootCount()
{
  preferences.begin(OTA_NAMESPACE, true);
  int count = preferences.getInt(BOOT_COUNT_KEY, 0);
  preferences.end();
  return count;
}

void OTAManager::resetBootCount()
{
  preferences.begin(OTA_NAMESPACE, false);
  preferences.putInt(BOOT_COUNT_KEY, 0);
  preferences.end();
}

bool OTAManager::isNewerVersion(const String &remoteVersion, const String &currentVersion)
{

  int remoteMajor = 0, remoteMinor = 0, remotePatch = 0;
  int currentMajor = 0, currentMinor = 0, currentPatch = 0;

  sscanf(remoteVersion.c_str(), "%d.%d.%d", &remoteMajor, &remoteMinor, &remotePatch);
  sscanf(currentVersion.c_str(), "%d.%d.%d", &currentMajor, &currentMinor, &currentPatch);

  if (remoteMajor > currentMajor)
    return true;
  if (remoteMajor == currentMajor && remoteMinor > currentMinor)
    return true;
  if (remoteMajor == currentMajor && remoteMinor == currentMinor && remotePatch > currentPatch)
    return true;

  return false;
}

String OTAManager::sha256ToString(const uint8_t *hash)
{
  String result = "";
  for (int i = 0; i < 32; i++)
  {
    char hex[3];
    sprintf(hex, "%02X", hash[i]);
    result += hex;
  }
  return result;
}

bool OTAManager::base64Decode(const String &input, uint8_t *output, size_t &outputLength)
{
  const char *b64chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  outputLength = 0;

  Serial.println("⚠️  Using placeholder base64 decoder");
  return true;
}

void OTAManager::saveOTAMetadata(const OTAMetadata &metadata)
{
  preferences.begin(OTA_NAMESPACE, false);
  preferences.putString("ota_version", metadata.version);
  preferences.putString("ota_checksum", metadata.checksum);
  preferences.end();
}

OTAMetadata OTAManager::loadOTAMetadata()
{
  OTAMetadata metadata;
  preferences.begin(OTA_NAMESPACE, true);
  metadata.version = preferences.getString("ota_version", "");
  metadata.checksum = preferences.getString("ota_checksum", "");
  metadata.isValid = metadata.version.length() > 0;
  preferences.end();
  return metadata;
}

unsigned long OTAManager::getLastCheckTime()
{
  preferences.begin(OTA_NAMESPACE, true);
  unsigned long lastCheck = preferences.getULong(LAST_CHECK_KEY, 0);
  preferences.end();
  return lastCheck;
}

bool OTAManager::shouldCheckForUpdate()
{
  unsigned long lastCheck = getLastCheckTime();
  unsigned long now = millis();
  unsigned long interval = 24 * 60 * 60 * 1000;

  return (now - lastCheck) > interval;
}