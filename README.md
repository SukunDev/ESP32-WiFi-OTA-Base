# 🚀 ESP32 WiFi OTA Base

[![PlatformIO](https://img.shields.io/badge/PlatformIO-Compatible-orange.svg)](https://platformio.org/)
[![ESP32](https://img.shields.io/badge/ESP32-S3-blue.svg)](https://www.espressif.com/en/products/socs/esp32-s3)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)
[![Author](https://img.shields.io/badge/Author-SukunDev-red.svg)](https://github.com/SukunDev)

> **Production-ready ESP32 base project with WiFi provisioning, secure OTA updates, and automatic rollback.**

A robust foundation for ESP32 IoT projects featuring a beautiful web-based WiFi configuration portal and enterprise-grade Over-The-Air (OTA) firmware updates with cryptographic verification.

---

## ✨ Features

### 🔐 **Secure OTA Updates**
- **Cryptographic Verification**: RSA-2048 signature validation
- **Integrity Protection**: SHA256 checksum verification
- **Automatic Rollback**: Safe recovery from failed updates
- **Dual Partition System**: Zero-downtime updates
- **GitHub Integration**: Automated build, sign, and release pipeline

### 📡 **WiFi Provisioning**
- **Captive Portal**: Automatic AP mode on first boot
- **Network Scanner**: Visual WiFi network selection
- **Signal Strength Indicator**: Real-time RSSI display
- **Web Interface**: Modern, responsive configuration UI
- **Factory Reset**: 5-second button press to reset

### 🎵 **Audio Feedback**
- Connection success melody
- Update notifications
- Error alerts
- Configurable buzzer patterns

### 💾 **Persistent Configuration**
- NVS storage for WiFi credentials
- OTA state management
- Boot count tracking
- Device unique ID generation

---

## 🎯 Quick Start

### Prerequisites

- **Hardware**: ESP32-S3 DevKit (or compatible ESP32 board)
- **Software**: 
  - [PlatformIO](https://platformio.org/) (VS Code extension or CLI)
  - [OpenSSL](https://www.openssl.org/) (for key generation)
  - Git

### Installation

```bash
# Clone the repository
git clone https://github.com/SukunDev/ESP32-WiFi-OTA-Base.git
cd ESP32-WiFi-OTA-Base

# Install dependencies (PlatformIO will handle this)
pio lib install

# Build and upload
pio run --target upload

# Monitor serial output
pio device monitor
```

---

## 🔧 Configuration

### 1. First Boot Setup

1. **Power on** your ESP32
2. Look for WiFi network: `ESP32-Setup` (password: `setup123`)
3. Connect to the AP
4. Open browser to: `http://192.168.4.1`
5. **Scan** and select your WiFi network
6. **Enter password** and connect
7. Device will restart and connect automatically

### 2. Configure OTA Updates

#### Generate RSA Keys

```bash
# Generate private key (keep this SECRET!)
openssl genrsa -out private_key.pem 2048

# Generate public key
openssl rsa -in private_key.pem -pubout -out public_key.pem

# Display public key
cat public_key.pem
```

#### Update Firmware

1. Open `src/lib/OTAManager.h`
2. Replace the placeholder public key:
   ```cpp
   const char* publicKeyPEM = 
     "-----BEGIN PUBLIC KEY-----\n"
     "YOUR_ACTUAL_PUBLIC_KEY_HERE\n"
     "-----END PUBLIC KEY-----\n";
   ```

3. Update configuration in `src/main.cpp`:
   ```cpp
   #define FIRMWARE_VERSION "1.0.0"
   #define VERSION_JSON_URL "https://raw.githubusercontent.com/SukunDev/ESP32-WiFi-OTA-Base/main/version.json"
   ```

#### Setup GitHub Actions

1. Go to **Settings → Secrets and variables → Actions**
2. Add secret: `OTA_PRIVATE_KEY`
3. Paste contents of `private_key.pem`

**⚠️ NEVER commit `private_key.pem` to your repository!**

---

## 📦 Project Structure

```
ESP32-WiFi-OTA-Base/
├── src/
│   ├── main.cpp                 # Main application
│   └── lib/
│       ├── OTAManager.h         # OTA update manager
│       ├── OTAManager.cpp
│       ├── ConfigManager.h      # NVS configuration
│       ├── ConfigManager.cpp
│       ├── WiFiProvisioner.h    # WiFi setup portal
│       ├── WiFiProvisioner.cpp
│       └── SoundPlayer.h        # Audio feedback
├── partitions.csv               # Flash partition table
├── platformio.ini               # PlatformIO configuration
├── version.json                 # OTA version metadata
├── .github/
│   └── workflows/
│       └── release.yml          # Automated CI/CD
└── README.md
```

---

## 🚀 Releasing Firmware Updates

### Automated Release (Recommended)

```bash
# Update version in src/main.cpp
#define FIRMWARE_VERSION "1.0.4"

# Commit changes
git add .
git commit -m "Release v1.0.4: Bug fixes"

# Create and push tag
git tag v1.0.4
git push origin v1.0.4
```

GitHub Actions will automatically:
- ✅ Build firmware
- ✅ Calculate SHA256 checksum
- ✅ Sign with RSA private key
- ✅ Create release with `firmware.bin` and `version.json`

### Manual Update Check

**Short press** reset button (1-3 seconds) to trigger immediate OTA check.

---

## 🎮 Hardware Configuration

### Pin Mapping

| Component | Pin | Description |
|-----------|-----|-------------|
| Buzzer | GPIO 17 | Audio feedback output |
| Reset Button | GPIO 0 | Multi-function button |

### Button Functions

| Action | Function |
|--------|----------|
| Short press (1-3s) | Manual OTA check |
| Long press (>5s) | Factory reset |

---

## 📊 Partition Layout

**For ESP32-S3 (8MB Flash)**

```
┌─────────────────────────────┐ 0x0
│  Bootloader (auto)          │
├─────────────────────────────┤ 0x9000
│  NVS (20KB)                 │ ← WiFi config, OTA state
├─────────────────────────────┤ 0xE000
│  OTA Data (8KB)             │ ← Boot partition selector
├─────────────────────────────┤ 0x10000
│  APP0 (3MB)                 │ ← Current firmware
├─────────────────────────────┤ 0x310000
│  APP1 (3MB)                 │ ← Incoming OTA firmware
├─────────────────────────────┤ 0x610000
│  SPIFFS (1.9MB)             │ ← Optional file storage
└─────────────────────────────┘ 0x800000 (8MB)
```

---

## 🔒 Security Features

### OTA Security Layers

1. **Authentication**: RSA-2048 signature verification
2. **Integrity**: SHA256 checksum validation
3. **Trust Anchor**: Public key embedded in firmware
4. **Anti-Tamper**: Rejects unsigned/modified firmware
5. **Safe Updates**: Automatic rollback on boot failure

### Boot Safety

```
┌─────────────────────────────────┐
│  1. Download new firmware       │
│  2. Verify checksum             │
│  3. Verify signature            │
│  4. Flash to alt partition      │
│  5. Set state: TESTING          │
│  6. Reboot                      │
│  7. Run validation (30s)        │
│  8. Check WiFi + uptime         │
│  9a. Success → Mark permanent   │
│  9b. Failure → Rollback         │
└─────────────────────────────────┘
```

---

## 🎵 Audio Feedback Patterns

| Pattern | Sound | Meaning |
|---------|-------|---------|
| 🔊 3 short beeps | `beep-beep-beep` | Provisioning mode |
| 🎶 Ascending melody | `C-E-G-C` | WiFi connected |
| 🔔 2 medium beeps | `beep..beep` | WiFi disconnected |
| 📢 2 short beeps | `beep-beep` | OTA available |
| 🎺 Success melody | `C-E-G-C (high)` | OTA successful |
| 🚨 5 rapid beeps | `beepbeepbeepbeepbeep` | Error/Reset |

---

## 🛠️ Development

### Building

```bash
# Build only
pio run

# Build and upload
pio run --target upload

# Clean build
pio run --target clean

# Monitor serial
pio device monitor

# Build with verbose output
pio run -v
```

### Testing OTA Updates

```bash
# Create test release
git tag v1.0.1-test
git push origin v1.0.1-test

# Trigger manual update on device
# Press reset button for 1-3 seconds

# Monitor serial for OTA process
pio device monitor
```

### Debugging

```bash
# Enable verbose logging
# In platformio.ini, set:
build_flags = 
    -DCORE_DEBUG_LEVEL=5  # VERBOSE
```

---

## 🐛 Troubleshooting

### WiFi Connection Issues

**Problem**: Device can't connect to WiFi

**Solutions**:
- Verify SSID and password are correct
- Check WiFi signal strength (RSSI)
- Ensure router supports 2.4GHz
- Try factory reset (5-second button press)

### OTA Update Fails

**Problem**: Update download or verification fails

**Solutions**:
```bash
# Check version.json is accessible
curl https://raw.githubusercontent.com/SukunDev/ESP32-WiFi-OTA-Base/main/version.json

# Verify checksum matches
sha256sum firmware.bin

# Check signature verification
openssl dgst -sha256 -verify public_key.pem -signature signature.bin firmware.bin
```

### Boot Loop After OTA

**Problem**: Device reboots repeatedly

**Solution**: 
- Device will **automatically rollback** after 3 failed boots
- Check serial output for error messages
- Verify new firmware doesn't have critical bugs

### Compilation Errors

**Problem**: Build fails with partition errors

**Solutions**:
```bash
# Ensure partitions.csv exists in project root
ls partitions.csv

# Clean and rebuild
pio run --target clean
pio run
```

---

## 📚 API Reference

### ConfigManager

```cpp
// Save WiFi credentials
configManager.saveWiFiConfig("MyWiFi", "password123");

// Load WiFi credentials
WiFiConfig config = configManager.loadWiFiConfig();

// Clear WiFi credentials
configManager.clearWiFiConfig();

// Get unique device ID
String deviceID = configManager.getDeviceID();
```

### OTAManager

```cpp
// Initialize OTA manager
OTAManager otaManager(VERSION_JSON_URL, FIRMWARE_VERSION);
otaManager.begin();

// Check for updates
OTAMetadata metadata;
if (otaManager.checkForUpdate(metadata)) {
    // Update available
}

// Perform update
if (otaManager.performUpdate()) {
    // Success - device will reboot
}

// Validate boot after OTA
if (otaManager.validateCurrentBoot()) {
    otaManager.markBootSuccessful();
}
```

### SoundPlayer

```cpp
// Play melody
melody.play("G5 100 20 E5 100 20 C5 200 200");

// Simple beep
melody.beep(3, 100, 100);  // count, duration, pause

// Manual control
melody.on();   // Buzzer on
melody.off();  // Buzzer off
```

---

## 🤝 Contributing

Contributions are welcome! Please feel free to submit a Pull Request.

### Guidelines

1. Fork the repository
2. Create a feature branch (`git checkout -b feature/AmazingFeature`)
3. Commit your changes (`git commit -m 'Add AmazingFeature'`)
4. Push to the branch (`git push origin feature/AmazingFeature`)
5. Open a Pull Request

---

## 📄 License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

---

## 🙏 Acknowledgments

- **ESP32 Community** for extensive documentation
- **PlatformIO** for excellent build system
- **Espressif** for the amazing ESP32 platform
- **mbedTLS** for cryptographic functions

---

## 📞 Support

- **Issues**: [GitHub Issues](https://github.com/SukunDev/ESP32-WiFi-OTA-Base/issues)
- **Author**: [SukunDev](https://github.com/SukunDev)

---

## 🗺️ Roadmap

- [ ] MQTT integration
- [ ] Web dashboard for device monitoring
- [ ] Multi-language support for provisioning portal
- [ ] Bluetooth provisioning option
- [ ] Cloud storage for firmware hosting
- [ ] Encrypted firmware support (AES-256)
- [ ] OTA progress callback API
- [ ] Custom certificate pinning

---

## 📈 Version History

### v1.0.0 (Initial Release)
- ✨ WiFi provisioning with web portal
- 🔐 Secure OTA updates with RSA verification
- 🔄 Automatic rollback system
- 🎵 Audio feedback system
- 📱 Responsive configuration UI
- 🤖 GitHub Actions CI/CD

---

<div align="center">

**Made with ❤️ by [SukunDev](https://github.com/SukunDev)**

⭐ Star this repo if you find it helpful!

[Report Bug](https://github.com/SukunDev/ESP32-WiFi-OTA-Base/issues) · [Request Feature](https://github.com/SukunDev/ESP32-WiFi-OTA-Base/issues) · [Documentation](https://github.com/SukunDev/ESP32-WiFi-OTA-Base/wiki)

</div>