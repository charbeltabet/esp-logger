#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <DHT.h>
#include <PubSubClient.h>
#include <map>

// Preferences for storing WiFi and mode settings

Preferences preferences;

String get_ssid() {
    return preferences.getString("ssid", "");
}

String get_password() {
    return preferences.getString("password", "");
}

String get_ap_ssid() {
    return preferences.getString("ap_ssid", "Weather-Station-Setup");
}

String get_ap_password() {
    return preferences.getString("ap_password", "12345678");
}

String get_mqtt_host() {
    return preferences.getString("mqtt_host", "");
}

String get_mqtt_username() {
    return preferences.getString("mqtt_username", "");
}

String get_mqtt_password() {
    return preferences.getString("mqtt_password", "");
}

// Sensor data

#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

float get_temperature() {
    return dht.readTemperature();
}

float get_humidity() {
    return dht.readHumidity();
}

// Networking setup functions

void start_setup_ap() {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(get_ap_ssid().c_str(), get_ap_password().c_str());
    Serial.print("Setup AP started: ");
    Serial.println(get_ap_ssid());
    Serial.print("AP IP: ");
    Serial.println(WiFi.softAPIP());
}

void start_wifi_connection() {
    WiFi.mode(WIFI_AP_STA);
    WiFi.begin(get_ssid().c_str(), get_password().c_str());
    
    Serial.print("Connecting to WiFi");
    unsigned long startAttemptTime = millis();
    // Try to connect for 15 seconds
    while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 15000) {
        delay(500);
        Serial.print(".");
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\nWiFi connected");
        Serial.print("WiFi IP: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("\nWiFi failed to connect. Standing by in AP mode.");
    }
}

const char* get_wifi_status_string() {
    switch (WiFi.status()) {
        case WL_CONNECTED:       return "Connected";
        case WL_NO_SHIELD:       return "No WiFi shield";
        case WL_IDLE_STATUS:     return "Idle";
        case WL_NO_SSID_AVAIL:   return "No SSID available";
        case WL_SCAN_COMPLETED:  return "Scan completed";
        case WL_CONNECT_FAILED:  return "Connection failed";
        case WL_CONNECTION_LOST: return "Connection lost";
        case WL_DISCONNECTED:    return "Disconnected";
        default:                 return "Unknown";
    }
}

// Web server instance

WebServer server(80);

WiFiClient wifiClient;
PubSubClient mqttClient;


const char* get_ap_status_string() {
    if (WiFi.getMode() == WIFI_AP || WiFi.getMode() == WIFI_AP_STA) {
        return "Active";
    }
    return "Inactive";
}

const char* get_mqtt_status_string() {
    if (get_mqtt_host() == "") {
        return "Not Configured";
    }
    if (WiFi.status() != WL_CONNECTED) {
        return "WiFi Disconnected";
    }
    if (mqttClient.connected()) {
        return "Connected";
    }
    return "Disconnected";
}

// Logging data
std::map<String, unsigned long> lastLogTimes;

// MQTT connection failure tracking
int mqttFailureCount = 0;
const int MAX_MQTT_FAILURES = 5;

void handle_root() {
    char html[3072];
    snprintf(
        html,
        sizeof(html),
        R"(
            <!DOCTYPE html>
            <html>
            <head></head>
            <body>
                <h1>Logger Setup</h1>

                <form action="/setup" method="POST">

                    <h3>WiFi Setup</h3>

                    <label for="ssid">WiFi SSID:</label><br>
                    <input type="text" id="ssid" name="ssid" value="%s"><br>

                    <label for="password">WiFi Password:</label><br>
                    <input type="password" id="password" name="password" value="%s"><br><br>

                    <div>
                        Wifi Status: %s<br>
                        Wifi IP Address: %s<br>
                    </div>

                    <h3>Hotspot Settings</h3>

                    <label for="ap_ssid">Hotspot SSID:</label><br>
                    <input type="text" id="ap_ssid" name="ap_ssid" value="%s"><br>

                    <label for="ap_password">Hotspot Password:</label><br>
                    <input type="password" id="ap_password" name="ap_password" value="%s"><br><br>

                    <div>
                        Hotspot Status: %s<br>
                        Hotspot IP Address: %s<br>
                    </div>

                    <h3>MQTT Settings</h3>

                    <label for="mqtt_host">MQTT Host:</label><br>
                    <input type="text" id="mqtt_host" name="mqtt_host" value="%s"><br>

                    <label for="mqtt_username">MQTT Username:</label><br>
                    <input type="text" id="mqtt_username" name="mqtt_username" value="%s"><br>

                    <label for="mqtt_password">MQTT Password:</label><br>
                    <input type="password" id="mqtt_password" name="mqtt_password" value="%s"><br><br>

                    <div>
                        MQTT Status: %s<br>
                    </div>

                    <hr />
                    <input type="submit" value="Save">
                </form>

                <h2>Actions</h2>

                <form action="/factory_reset" method="POST">
                    <label for="factory_reset">Reset</label><br>
                    <input type="submit" value="Factory Reset">
                </form>

            </body>
            </html>
        )",
        get_ssid().c_str(),
        get_password().c_str(),
        get_wifi_status_string(),
        WiFi.localIP().toString().c_str(),
        get_ap_ssid().c_str(),
        get_ap_password().c_str(),
        get_ap_status_string(),
        WiFi.softAPIP().toString().c_str(),
        get_mqtt_host().c_str(),
        get_mqtt_username().c_str(),
        get_mqtt_password().c_str(),
        get_mqtt_status_string()
    );
    server.send(200, "text/html", html);
}

void handle_setup() {
    preferences.putString("ssid", server.arg("ssid"));
    preferences.putString("password", server.arg("password"));
    preferences.putString("ap_ssid", server.arg("ap_ssid"));
    preferences.putString("ap_password", server.arg("ap_password"));
    preferences.putString("mqtt_host", server.arg("mqtt_host"));
    preferences.putString("mqtt_username", server.arg("mqtt_username"));
    preferences.putString("mqtt_password", server.arg("mqtt_password"));

    String response = "Settings saved. Restarting...";
    server.send(200, "text/html", response);

    delay(1000);
    ESP.restart();
}

void handle_factory_reset() {
    preferences.clear();
    String response = "Factory reset done. Restarting...";
    server.send(200, "text/html", response);

    delay(1000);
    ESP.restart();
}

void redirect_to_root() {
    server.sendHeader("Location", "/", true);
    server.send(302, "text/plain", "");
}

void start_server() {
    server.on("/", HTTP_GET, handle_root);
    server.on("/setup", HTTP_POST, handle_setup);
    server.on("/setup", HTTP_GET, redirect_to_root);
    server.on("/factory_reset", HTTP_POST, handle_factory_reset);
    server.begin();
    Serial.println("HTTP server started");
}

void reconnect_mqtt() {
    if (mqttClient.connected()) {
        mqttFailureCount = 0;  // Reset counter on successful connection
        return;
    }

    Serial.print("Connecting to MQTT...");

    if (mqttClient.connect(WiFi.macAddress().c_str(), get_mqtt_username().c_str(), get_mqtt_password().c_str())) {
        Serial.println("connected");
        mqttFailureCount = 0;  // Reset counter on successful connection
    } else {
        int state = mqttClient.state();
        Serial.printf("failed, rc=%d ", state);

        switch (state) {
            case -4: Serial.println("(MQTT_CONNECTION_TIMEOUT)"); break;
            case -3: Serial.println("(MQTT_CONNECTION_LOST)"); break;
            case -2: Serial.println("(MQTT_CONNECT_FAILED)"); break;
            case -1: Serial.println("(MQTT_DISCONNECTED)"); break;
            case  1: Serial.println("(MQTT_CONNECT_BAD_PROTOCOL)"); break;
            case  2: Serial.println("(MQTT_CONNECT_BAD_CLIENT_ID)"); break;
            case  3: Serial.println("(MQTT_CONNECT_UNAVAILABLE)"); break;
            case  4: Serial.println("(MQTT_CONNECT_BAD_CREDENTIALS)"); break;
            case  5: Serial.println("(MQTT_CONNECT_UNAUTHORIZED)"); break;
            default: Serial.println("(UNKNOWN)"); break;
        }

        mqttFailureCount++;
        Serial.printf("MQTT failure count: %d/%d\n", mqttFailureCount, MAX_MQTT_FAILURES);

        if (mqttFailureCount >= MAX_MQTT_FAILURES) {
            Serial.println("Max MQTT failures reached. Restarting ESP32...");
            delay(1000);
            ESP.restart();
        }
    }
}

void log_data(const char* topic, float (*getValue)(), int frequency) {
    unsigned long now = millis();
    
    if (lastLogTimes.count(topic) && (now - lastLogTimes[topic] < (frequency * 1000))) {
        return;
    }
    
    float value = getValue();
    if (isnan(value)) {
        Serial.printf("Skipping %s: sensor read failed\n", topic);
        return;
    }
    
    if (!mqttClient.connected()) {
        reconnect_mqtt();
        if (!mqttClient.connected()) return;
    }
    
    char payload[10];
    snprintf(payload, sizeof(payload), "%.2f", value);
    
    Serial.printf("Publishing to topic: %s | Payload: %s\n", topic, payload);

    mqttClient.publish(topic, payload);
    lastLogTimes[topic] = now;
}

// Program

void setup() {
    Serial.begin(115200);
    delay(1000);

    preferences.begin("wifi", false);

    dht.begin();

    // Setup MQTT client only if host is configured
    String mqttHost = get_mqtt_host();
    if (mqttHost != "") {
        mqttClient.setClient(wifiClient);
        mqttClient.setServer(mqttHost.c_str(), 1883);
    }

    start_setup_ap();
    if (!(get_ssid() == "")) {
        start_wifi_connection();
        if (mqttHost != "") {
            reconnect_mqtt();
        }
    }
    start_server();
}

void loop() {
    server.handleClient();

    // Only do MQTT stuff if WiFi is connected and MQTT host is configured
    if (WiFi.status() == WL_CONNECTED && get_mqtt_host() != "") {
        mqttClient.loop();
        log_data("weather/temperature", get_temperature, 5);
        log_data("weather/humidity", get_humidity, 5);
    }
}
