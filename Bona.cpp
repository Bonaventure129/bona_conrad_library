#include "Bona.h"

Bona* Bona::instance = nullptr;

Bona::Bona(const char* wifi_ssid, const char* wifi_pass) : server(80) {
    ssid = wifi_ssid; password = wifi_pass; mqtt_server = "broker.hivemq.com"; 
    topicList = "["; sdEnabled = false; serverStarted = false; terminalCallback = nullptr;
    client.setClient(espClient); client.setBufferSize(1024);
    instance = this;
}

void Bona::setDevice(const char* companyName, const char* devId) {
    tenantUser = String(companyName); deviceId = String(devId);
}
void Bona::addVariable(const char* sensorName) {
    if (topicList.length() > 2) topicList += ","; topicList += "\"" + String(sensorName) + "\"";
}
void Bona::onCommand(const char* switchName, CommandCallback callback) {
    if (commandCount < 15) { commands[commandCount].subTopic = String(switchName); commands[commandCount].callback = callback; commandCount++; addVariable(switchName); }
}
void Bona::onTerminalInput(CommandCallback callback) { terminalCallback = callback; }
void Bona::consoleLog(String text) {
    if (client.connected()) client.publish((tenantUser + "/" + deviceId + "/terminal/console_tx").c_str(), text.c_str());
}

void Bona::begin(bool enableSD, int sd_cs_pin, const char* localHostname) {
    Serial.begin(115200);
    topicList += ",\"terminal\"]"; 

    sdEnabled = enableSD;
    if (sdEnabled) {
        if(!SD.begin(sd_cs_pin)) { Serial.println("[Bona] SD Mount Failed."); sdEnabled = false; } 
        else Serial.println("[Bona] SD Mounted.");
    }

    WiFi.begin(ssid, password);
    Serial.print("Connecting WiFi.");
    while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
    Serial.println("\nWiFi Connected.");

    // --- mDNS & Web Server for Fast LAN Downloading ---
    if (localHostname && strlen(localHostname) > 0) {
        if (!MDNS.begin(localHostname)) {
            Serial.println("[Bona] Error setting up MDNS responder!");
        } else {
            Serial.printf("[Bona] mDNS responder started at: http://%s.local\n", localHostname);
            
            // HTTP API Endpoints
            server.on("/ping", HTTP_GET, []() {
                instance->server.sendHeader("Access-Control-Allow-Origin", "*");
                instance->server.send(200, "text/plain", "pong");
            });
            
            server.on("/download", HTTP_GET, [this]() {
                this->handleLocalDownload();
            });

            server.begin();
            serverStarted = true;
        }
    }

    client.setServer(mqtt_server, 1883);
    client.setCallback(Bona::internalCallback);
}

void Bona::reconnect() {
    while (!client.connected()) {
        String clientId = "Bona-" + String(random(0xffff), HEX);
        String discoveryTopic = "conrad/" + tenantUser + "/discovery/" + deviceId;
        
        if (client.connect(clientId.c_str(), discoveryTopic.c_str(), 0, true, "{\"status\":\"offline\"}")) {
            String birth = "{\"status\":\"online\",\"topics\":" + topicList + "}";
            client.publish(discoveryTopic.c_str(), birth.c_str(), true);
            
            for (int i = 0; i < commandCount; i++) client.subscribe((tenantUser + "/" + deviceId + "/" + commands[i].subTopic).c_str());
            
            client.subscribe((tenantUser + "/" + deviceId + "/+/history_req").c_str());
            client.subscribe((tenantUser + "/" + deviceId + "/terminal/console_rx").c_str());
        } else { delay(5000); }
    }
}

void Bona::update() {
    if (!client.connected()) reconnect();
    client.loop();
    if (serverStarted) server.handleClient();
}

void Bona::publish(const char* var, float val) {
    if (client.connected()) { char payload[10]; dtostrf(val, 4, 2, payload); client.publish((tenantUser + "/" + deviceId + "/" + String(var)).c_str(), payload); }
}
void Bona::publish(const char* var, const char* text) {
    if (client.connected()) client.publish((tenantUser + "/" + deviceId + "/" + String(var)).c_str(), text);
}

void Bona::internalCallback(char* topic, byte* payload, unsigned int length) {
    String t = String(topic); String message = "";
    for (unsigned int i = 0; i < length; i++) message += (char)payload[i];
    
    // MQTT SD Card Request
    if (t.endsWith("/history_req")) {
        String resTopic = t.substring(0, t.lastIndexOf("/history_req")) + "/history_res";
        if (!instance->sdEnabled) { instance->client.publish(resTopic.c_str(), "ERR_NO_SD"); return; }

        String action = ""; String targetDate = "";
        int actIdx = message.indexOf("\"action\":\"");
        if (actIdx != -1) action = message.substring(actIdx + 10, message.indexOf("\"", actIdx + 10));
        
        int dateIdx = message.indexOf("\"date\":\"");
        if (dateIdx != -1) targetDate = message.substring(dateIdx + 8, dateIdx + 18);
        
        instance->handleHistoryRequest(action, targetDate, resTopic);
        return;
    }

    if (t.endsWith("/console_rx") && instance->terminalCallback) { instance->terminalCallback(message); return; }
    for (int i = 0; i < instance->commandCount; i++) { if (t.endsWith("/" + instance->commands[i].subTopic)) instance->commands[i].callback(message); }
}

void Bona::handleHistoryRequest(String actionType, String dateParam, String resTopic) {
    if (actionType == "DATE") {
        String fileName = "/" + dateParam.substring(0, 4) + dateParam.substring(5, 7) + dateParam.substring(8, 10) + ".csv";
        File logFile = SD.open(fileName);
        if (!logFile) { client.publish(resTopic.c_str(), "ERR_NOT_FOUND"); return; }

        char buffer[513];
        while (logFile.available()) {
            int bytesRead = logFile.readBytes(buffer, 512);
            buffer[bytesRead] = '\0';
            client.publish(resTopic.c_str(), buffer);
            client.loop(); delay(50); // Keep MQTT alive
        }
        logFile.close();
        client.publish(resTopic.c_str(), "EOF");
    } 
    else if (actionType == "ALL") {
        // Warning: Can be massive over MQTT
        File root = SD.open("/");
        File file = root.openNextFile();
        bool foundAny = false;
        
        while (file) {
            String fName = String(file.name());
            if (fName.endsWith(".csv")) {
                foundAny = true;
                client.publish(resTopic.c_str(), ("\n--- FILE: " + fName + " ---\n").c_str());
                
                char buffer[513];
                while (file.available()) {
                    int bytesRead = file.readBytes(buffer, 512);
                    buffer[bytesRead] = '\0';
                    client.publish(resTopic.c_str(), buffer);
                    client.loop(); delay(50); 
                }
            }
            file = root.openNextFile();
        }
        if (!foundAny) client.publish(resTopic.c_str(), "ERR_NOT_FOUND");
        else client.publish(resTopic.c_str(), "EOF");
    }
}

// HTTP Handler for Direct LAN Access
void Bona::handleLocalDownload() {
    server.sendHeader("Access-Control-Allow-Origin", "*");
    
    if (!sdEnabled) {
        server.send(500, "text/plain", "SD Card Hardware Error");
        return;
    }

    String type = server.arg("type");
    
    if (type == "DATE") {
        String dateParam = server.arg("date");
        String fileName = "/" + dateParam.substring(0, 4) + dateParam.substring(5, 7) + dateParam.substring(8, 10) + ".csv";
        
        File f = SD.open(fileName);
        if (f) {
            // Tells the browser to trigger a download
            server.sendHeader("Content-Disposition", "attachment; filename=" + fileName.substring(1));
            server.streamFile(f, "text/csv");
            f.close();
        } else {
            server.send(404, "text/plain", "File not found for that date");
        }
    } 
    else if (type == "ALL") {
        // Send a plain text manifest of all files concatenated
        server.setContentLength(CONTENT_LENGTH_UNKNOWN);
        server.sendHeader("Content-Disposition", "attachment; filename=All_Data.csv");
        server.send(200, "text/csv", "");
        
        File root = SD.open("/");
        File file = root.openNextFile();
        while (file) {
            String fName = String(file.name());
            if (fName.endsWith(".csv")) {
                server.sendContent("\n--- " + fName + " ---\n");
                server.streamFile(file, "text/csv");
            }
            file = root.openNextFile();
        }
        server.sendContent(""); // Finish connection
    }
}