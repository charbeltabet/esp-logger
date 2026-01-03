#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <DHT.h>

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
    return preferences.getString("ap_password", "wsetup1234*");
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
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\nWiFi connected");
    Serial.print("WiFi IP: ");
    Serial.println(WiFi.localIP());
}

// Logging data

void log_data(const char* topic, const char* payload) {
    Serial.print("logging: ");
    Serial.print(topic);
    Serial.print(" | payload: ");
    Serial.println(payload);
}

// Web server instance

WebServer server(80);

void handle_root() {
    char html[2048];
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

                    <h3>AP Settings</h3>

                    <label for="ap_ssid">AP SSID:</label><br>
                    <input type="text" id="ap_ssid" name="ap_ssid" value="%s"><br>

                    <label for="ap_password">AP Password:</label><br>
                    <input type="password" id="ap_password" name="ap_password" value="%s"><br><br>

                    <input type="submit" value="Save">
                </form>

                <h2>Actions</h2>

                <form action="/factory_reset" method="POST">
                    <label for="factory_reset">Reset</label><br>
                    <input type="submit" value="Factory Reset">
                </form>

                <h2>Current Sensor Data</h2>

                <div>
                    <p>Temperature: %.1f &deg;C</p>
                    <p>Humidity: %.1f %%</p>
                </div>
                <button onclick="location.reload();">Refresh</button>
            </body>
            </html>
        )",
        get_ssid().c_str(),
        get_password().c_str(),
        get_ap_ssid().c_str(),
        get_ap_password().c_str(),
        get_temperature(),
        get_humidity()
    );
    server.send(200, "text/html", html);
}

void handle_setup() {
    preferences.putString("ssid", server.arg("ssid"));
    preferences.putString("password", server.arg("password"));
    preferences.putString("ap_ssid", server.arg("ap_ssid"));
    preferences.putString("ap_password", server.arg("ap_password"));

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

// Program

void setup() {
    Serial.begin(115200);
    delay(1000);
    // preferences.clear();

    preferences.begin("wifi", false);  // false for read-write access

    start_setup_ap();
    if (!(get_ssid() == "")) {
        start_wifi_connection();
    }
    start_server();
}

void loop() {
    server.handleClient();
}
