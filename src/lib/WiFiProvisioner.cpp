#include "WiFiProvisioner.h"

const char *WiFiProvisioner::AP_SSID = "ESP32-Setup";
const char *WiFiProvisioner::AP_PASSWORD = "setup123";
WiFiProvisioner *WiFiProvisioner::instance = nullptr;

WiFiProvisioner::WiFiProvisioner(ConfigManager *config)
{
  configManager = config;
  server = new WebServer(80);
  isAPMode = false;
  instance = this;
  buildHTMLPages();
}

WiFiProvisioner::~WiFiProvisioner()
{
  if (server)
  {
    server->stop();
    delete server;
  }
}

void WiFiProvisioner::buildHTMLPages()
{
  htmlPage = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>ESP32 WiFi Setup</title>
    <style>
        * { margin: 0; padding: 0; box-sizing: border-box; }
        body {
            font-family: 'Segoe UI', system-ui, -apple-system, sans-serif;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            min-height: 100vh;
            display: flex;
            align-items: center;
            justify-content: center;
            padding: 20px;
        }
        .container {
            background: white;
            border-radius: 20px;
            box-shadow: 0 20px 60px rgba(0,0,0,0.3);
            padding: 40px;
            max-width: 450px;
            width: 100%;
            max-height: 90vh;
            overflow-y: auto;
        }
        h1 {
            color: #667eea;
            margin-bottom: 10px;
            font-size: 28px;
            text-align: center;
        }
        .subtitle {
            color: #888;
            text-align: center;
            margin-bottom: 30px;
            font-size: 14px;
        }
        .device-id {
            background: #f5f5f5;
            padding: 15px;
            border-radius: 10px;
            margin-bottom: 25px;
            text-align: center;
        }
        .device-id strong {
            color: #667eea;
            font-size: 12px;
        }
        .device-id code {
            display: block;
            margin-top: 5px;
            font-size: 14px;
            color: #333;
            letter-spacing: 1px;
        }
        .scan-button {
            width: 100%;
            padding: 12px;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            color: white;
            border: none;
            border-radius: 10px;
            font-size: 15px;
            font-weight: 600;
            cursor: pointer;
            margin-bottom: 20px;
        }
        .scan-button:hover {
            opacity: 0.9;
        }
        .scan-button:disabled {
            background: #ccc;
            cursor: not-allowed;
        }
        .wifi-list {
            max-height: 300px;
            overflow-y: auto;
            margin-bottom: 20px;
            border: 2px solid #e0e0e0;
            border-radius: 10px;
        }
        .wifi-item {
            padding: 15px;
            border-bottom: 1px solid #f0f0f0;
            cursor: pointer;
            transition: background 0.2s;
            display: flex;
            justify-content: space-between;
            align-items: center;
        }
        .wifi-item:hover {
            background: #f5f7ff;
        }
        .wifi-item.selected {
            background: #e8eeff;
            border-left: 4px solid #667eea;
        }
        .wifi-item:last-child {
            border-bottom: none;
        }
        .wifi-info {
            flex: 1;
        }
        .wifi-ssid {
            font-weight: 600;
            color: #333;
            font-size: 15px;
        }
        .wifi-details {
            font-size: 12px;
            color: #888;
            margin-top: 3px;
        }
        .wifi-lock {
            color: #999;
            font-size: 18px;
        }
        .signal-strength {
            display: inline-block;
            width: 60px;
            text-align: right;
            font-size: 12px;
            color: #666;
        }
        .form-group {
            margin-bottom: 20px;
            display: none;
        }
        .form-group.show {
            display: block;
        }
        label {
            display: block;
            color: #333;
            font-weight: 600;
            margin-bottom: 8px;
            font-size: 14px;
        }
        input {
            width: 100%;
            padding: 12px 15px;
            border: 2px solid #e0e0e0;
            border-radius: 10px;
            font-size: 15px;
        }
        input:focus {
            outline: none;
            border-color: #667eea;
            box-shadow: 0 0 0 3px rgba(102, 126, 234, 0.1);
        }
        .connect-button {
            width: 100%;
            padding: 14px;
            background: linear-gradient(135deg, #11998e 0%, #38ef7d 100%);
            color: white;
            border: none;
            border-radius: 10px;
            font-size: 16px;
            font-weight: 600;
            cursor: pointer;
            display: none;
        }
        .connect-button.show {
            display: block;
        }
        .connect-button:hover {
            opacity: 0.9;
        }
        .loading {
            text-align: center;
            padding: 20px;
            color: #666;
        }
        .spinner {
            border: 3px solid #f3f3f3;
            border-top: 3px solid #667eea;
            border-radius: 50%;
            width: 40px;
            height: 40px;
            animation: spin 1s linear infinite;
            margin: 0 auto 10px;
        }
        @keyframes spin {
            0% { transform: rotate(0deg); }
            100% { transform: rotate(360deg); }
        }
        .error {
            background: #fee;
            color: #c00;
            padding: 10px;
            border-radius: 8px;
            margin-top: 15px;
            font-size: 14px;
            display: none;
        }
    </style>
</head>
<body>
    <div class="container">
        <h1>🛜 WiFi Setup</h1>
        <p class="subtitle">Scan and connect to WiFi</p>
        
        <div class="device-id">
            <strong>DEVICE ID</strong>
            <code>)rawliteral" +
             configManager->getDeviceID() + R"rawliteral(</code>
        </div>
        
        <button class="scan-button" id="scanBtn" onclick="scanNetworks()">
            📡 Scan WiFi Networks
        </button>
        
        <div class="wifi-list" id="wifiList" style="display:none;"></div>
        
        <form id="connectForm" action="/save" method="POST">
            <input type="hidden" name="ssid" id="selectedSsid">
            
            <div class="form-group" id="passwordGroup">
                <label>WiFi Password</label>
                <input type="password" name="password" id="passwordInput" placeholder="Enter password">
            </div>
            
            <button type="submit" class="connect-button" id="connectBtn">
                🔌 Connect to WiFi
            </button>
        </form>
        
        <div class="error" id="errorMsg"></div>
    </div>
    
    <script>
        let selectedSSID = '';
        let requiresPassword = false;
        
        async function scanNetworks() {
            const scanBtn = document.getElementById('scanBtn');
            const wifiList = document.getElementById('wifiList');
            const errorMsg = document.getElementById('errorMsg');
            
            scanBtn.disabled = true;
            scanBtn.textContent = '🔄 Scanning...';
            wifiList.style.display = 'none';
            errorMsg.style.display = 'none';
            
            try {
                const response = await fetch('/scan');
                const data = await response.json();
                
                if (data.networks && data.networks.length > 0) {
                    displayNetworks(data.networks);
                    wifiList.style.display = 'block';
                } else {
                    showError('No networks found. Try again.');
                }
            } catch (error) {
                showError('Scan failed. Please try again.');
            }
            
            scanBtn.disabled = false;
            scanBtn.textContent = '📡 Scan WiFi Networks';
        }
        
        function displayNetworks(networks) {
            const wifiList = document.getElementById('wifiList');
            wifiList.innerHTML = '';
            
            networks.forEach(network => {
                const item = document.createElement('div');
                item.className = 'wifi-item';
                item.onclick = () => selectNetwork(network.ssid, network.encryption !== 'Open');
                
                const strength = getSignalStrength(network.rssi);
                const lockIcon = network.encryption !== 'Open' ? '🔒' : '';
                
                item.innerHTML = `
                    <div class="wifi-info">
                        <div class="wifi-ssid">${network.ssid}</div>
                        <div class="wifi-details">${network.encryption}</div>
                    </div>
                    <span class="signal-strength">${strength}</span>
                    <span class="wifi-lock">${lockIcon}</span>
                `;
                
                wifiList.appendChild(item);
            });
        }
        
        function selectNetwork(ssid, needsPassword) {
            selectedSSID = ssid;
            requiresPassword = needsPassword;
            
            document.getElementById('selectedSsid').value = ssid;
            
            // Highlight selected
            document.querySelectorAll('.wifi-item').forEach(item => {
                item.classList.remove('selected');
            });
            event.currentTarget.classList.add('selected');
            
            // Show/hide password field
            const passwordGroup = document.getElementById('passwordGroup');
            const connectBtn = document.getElementById('connectBtn');
            
            if (needsPassword) {
                passwordGroup.classList.add('show');
                document.getElementById('passwordInput').required = true;
            } else {
                passwordGroup.classList.remove('show');
                document.getElementById('passwordInput').required = false;
                document.getElementById('passwordInput').value = '';
            }
            
            connectBtn.classList.add('show');
        }
        
        function getSignalStrength(rssi) {
            if (rssi >= -50) return '💪 Excellent';
            if (rssi >= -60) return '👍 Good';
            if (rssi >= -70) return '👌 Fair';
            return '📶 Weak';
        }
        
        function showError(message) {
            const errorMsg = document.getElementById('errorMsg');
            errorMsg.textContent = message;
            errorMsg.style.display = 'block';
        }
        
        document.getElementById('connectForm').addEventListener('submit', function(e) {
            const connectBtn = document.getElementById('connectBtn');
            connectBtn.disabled = true;
            connectBtn.textContent = '⏳ Connecting...';
        });
    </script>
</body>
</html>
)rawliteral";

  successPage = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Success!</title>
    <style>
        * { margin: 0; padding: 0; box-sizing: border-box; }
        body {
            font-family: 'Segoe UI', system-ui, -apple-system, sans-serif;
            background: linear-gradient(135deg, #11998e 0%, #38ef7d 100%);
            min-height: 100vh;
            display: flex;
            align-items: center;
            justify-content: center;
            padding: 20px;
        }
        .container {
            background: white;
            border-radius: 20px;
            box-shadow: 0 20px 60px rgba(0,0,0,0.3);
            padding: 50px 40px;
            max-width: 400px;
            width: 100%;
            text-align: center;
        }
        .success-icon {
            font-size: 80px;
            margin-bottom: 20px;
            animation: bounce 0.5s;
        }
        @keyframes bounce {
            0%, 100% { transform: translateY(0); }
            50% { transform: translateY(-20px); }
        }
        h1 {
            color: #11998e;
            margin-bottom: 15px;
            font-size: 28px;
        }
        p {
            color: #666;
            line-height: 1.6;
            margin-bottom: 10px;
        }
        .countdown {
            font-size: 48px;
            color: #11998e;
            font-weight: bold;
            margin: 20px 0;
        }
    </style>
    <script>
        let countdown = 5;
        setInterval(() => {
            countdown--;
            document.getElementById('countdown').innerText = countdown;
            if (countdown === 0) {
                document.body.innerHTML = '<div class="container"><h1>🔄 Restarting...</h1></div>';
            }
        }, 1000);
    </script>
</head>
<body>
    <div class="container">
        <div class="success-icon">✅</div>
        <h1>Configuration Saved!</h1>
        <p>Your WiFi credentials have been saved.</p>
        <p>ESP32 will restart in</p>
        <div class="countdown" id="countdown">5</div>
        <p style="font-size: 12px; color: #999; margin-top: 20px;">
            Device will connect to WiFi automatically
        </p>
    </div>
</body>
</html>
)rawliteral";
}

void WiFiProvisioner::startAPMode()
{
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD, AP_CHANNEL);

  IPAddress IP = WiFi.softAPIP();
  isAPMode = true;

  Serial.println("\n🔧 PROVISIONING MODE");
  Serial.printf("   AP SSID: %s\n", AP_SSID);
  Serial.printf("   AP Password: %s\n", AP_PASSWORD);
  Serial.printf("   AP IP: %s\n", IP.toString().c_str());
  Serial.println("   Open browser: http://192.168.4.1\n");

  setupWebServer();
}

void WiFiProvisioner::stopAPMode()
{
  if (server)
  {
    server->stop();
  }
  WiFi.softAPdisconnect(true);
  isAPMode = false;
  Serial.println("🛑 AP Mode stopped");
}

void WiFiProvisioner::setupWebServer()
{
  server->on("/", HTTP_GET, staticHandleRoot);
  server->on("/scan", HTTP_GET, staticHandleScan);
  server->on("/save", HTTP_POST, staticHandleSave);
  server->onNotFound(staticHandleNotFound);
  server->begin();
  Serial.println("✅ Web server started");
}

void WiFiProvisioner::staticHandleRoot()
{
  if (instance)
    instance->handleRoot();
}

void WiFiProvisioner::staticHandleScan()
{
  if (instance)
    instance->handleScan();
}

void WiFiProvisioner::staticHandleSave()
{
  if (instance)
    instance->handleSave();
}

void WiFiProvisioner::staticHandleNotFound()
{
  if (instance)
    instance->handleNotFound();
}

void WiFiProvisioner::handleRoot()
{
  server->send(200, "text/html", htmlPage);
}

void WiFiProvisioner::handleScan()
{
  Serial.println("📡 Scanning WiFi networks...");

  int n = WiFi.scanNetworks();

  JsonDocument doc;
  JsonArray networks = doc["networks"].to<JsonArray>();

  if (n > 0)
  {
    for (int i = 0; i < n; i++)
    {
      JsonObject network = networks.add<JsonObject>();
      network["ssid"] = WiFi.SSID(i);
      network["rssi"] = WiFi.RSSI(i);
      network["encryption"] = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? "Open" : "Secured";

      Serial.printf("  %d: %s (%d dBm) %s\n",
                    i + 1,
                    WiFi.SSID(i).c_str(),
                    WiFi.RSSI(i),
                    (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? "[Open]" : "[Secured]");
    }
  }

  WiFi.scanDelete();

  String response;
  serializeJson(doc, response);
  server->send(200, "application/json", response);
}

void WiFiProvisioner::handleSave()
{
  if (server->hasArg("ssid"))
  {
    String ssid = server->arg("ssid");
    String password = server->hasArg("password") ? server->arg("password") : "";

    Serial.printf("\n💾 Saving WiFi config:\n");
    Serial.printf("   SSID: %s\n", ssid.c_str());
    Serial.printf("   Password: %s\n", password.length() > 0 ? "***" : "[None]");

    configManager->saveWiFiConfig(ssid, password);

    server->send(200, "text/html", successPage);

    delay(1000);
    Serial.println("🔄 Restarting in 5 seconds...");
    delay(5000);
    ESP.restart();
  }
  else
  {
    server->send(400, "text/html", "<h1>Bad Request</h1><p>Missing SSID</p>");
  }
}

void WiFiProvisioner::handleNotFound()
{
  server->send(404, "text/html", "<h1>404 Not Found</h1>");
}

bool WiFiProvisioner::connectToWiFi(const String &ssid, const String &password, int timeout)
{
  Serial.printf("\n🔌 Connecting to WiFi: %s\n", ssid.c_str());

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid.c_str(), password.c_str());

  unsigned long startAttempt = millis();

  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < timeout)
  {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED)
  {
    Serial.println("\n✅ WiFi connected!");
    Serial.printf("   IP: %s\n", WiFi.localIP().toString().c_str());
    Serial.printf("   RSSI: %d dBm\n", WiFi.RSSI());
    return true;
  }
  else
  {
    Serial.println("\n❌ WiFi connection failed!");
    return false;
  }
}

void WiFiProvisioner::update()
{
  if (isAPMode && server)
  {
    server->handleClient();
  }
}