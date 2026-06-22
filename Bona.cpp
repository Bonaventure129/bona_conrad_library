#include "Bona.h"

Bona* Bona::instance = nullptr;

Bona::Bona(const char* wifi_ssid, const char* wifi_pass) {
    ssid = wifi_ssid; password = wifi_pass; mqtt_server = "broker.hivemq.com"; 
    topicList = "["; sdEnabled = false; terminalCallback = nullptr;
    client.setClient(espClient); instance = this;
}

void Bona::setDevice(const char* companyName, const char* devId) {
    tenantUser = String(companyName); deviceId = String(devId);
}

void Bona::addVariable(const char* sensorName) {
    if (topicList.length() > 2) topicList += ",";
    topicList += "\"" + String(sensorName) + "\"";
}

void Bona::onCommand(const char* switchName, CommandCallback callback) {
    if (commandCount < 15) {
        commands[commandCount].subTopic = String(switchName);
        commands[commandCount].callback = callback;
        commandCount++; addVariable(switchName);
    }
}

void Bona::onTerminalInput(CommandCallback callback) {
    terminalCallback = callback;
}

void Bona::consoleLog(String text) {
    if (client.connected()) {
        String txTopic = tenantUser + "/" + deviceId + "/terminal/console_tx";
        client.publish(txTopic.c_str(), text.c_str());
    }
}

void Bona::begin(bool enableSD, int sd_cs_pin) {
    Serial.begin(115200);
    topicList += ",\"terminal\"]"; // Auto-expose terminal to fleet manager

    sdEnabled = enableSD;
    if (sdEnabled) SD.begin(sd_cs_pin);

    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) delay(500);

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
            
            for (int i = 0; i < commandCount; i++) {
                String fullSub = tenantUser + "/" + deviceId + "/" + commands[i].subTopic;
                client.subscribe(fullSub.c_str());
            }
            
            // Subscribe to SD History and Terminal RX
            if (sdEnabled) client.subscribe((tenantUser + "/" + deviceId + "/history_req").c_str());
            if (terminalCallback) client.subscribe((tenantUser + "/" + deviceId + "/terminal/console_rx").c_str());
            
        } else { delay(5000); }
    }
}

void Bona::update() {
    if (!client.connected()) reconnect();
    client.loop();
}

void Bona::publish(const char* var, float val) {
    if (client.connected()) {
        char payload[10]; dtostrf(val, 4, 2, payload);
        client.publish((tenantUser + "/" + deviceId + "/" + String(var)).c_str(), payload);
    }
}

void Bona::publish(const char* var, const char* text) {
    if (client.connected()) client.publish((tenantUser + "/" + deviceId + "/" + String(var)).c_str(), text);
}

void Bona::internalCallback(char* topic, byte* payload, unsigned int length) {
    String t = String(topic);
    String message = "";
    for (unsigned int i = 0; i < length; i++) message += (char)payload[i];
    
    // 1. Intercept SD Request
    if (t.endsWith("/history_req") && instance->sdEnabled) {
        int dateIdx = message.indexOf("\"date\":\"");
        if (dateIdx != -1) instance->handleHistoryRequest(message.substring(dateIdx + 8, dateIdx + 18));
        return;
    }

    // 2. Intercept Terminal Input
    if (t.endsWith("/console_rx") && instance->terminalCallback) {
        instance->terminalCallback(message);
        return;
    }

    // 3. Normal Relays
    for (int i = 0; i < instance->commandCount; i++) {
        if (t.endsWith("/" + instance->commands[i].subTopic)) instance->commands[i].callback(message);
    }
}

void Bona::handleHistoryRequest(String dateParam) {
    if (!sdEnabled) return;
    String resTopic = tenantUser + "/" + deviceId + "/history_res";

    // Format YYYYMMDD.csv
    String fileName = "/" + dateParam.substring(0, 4) + dateParam.substring(5, 7) + dateParam.substring(8, 10) + ".csv";

    File logFile = SD.open(fileName);
    if (!logFile) {
        client.publish(resTopic.c_str(), "ERR_NOT_FOUND");
        return;
    }

    const int chunkSize = 512;
    char buffer[chunkSize + 1];

    while (logFile.available()) {
        int bytesRead = logFile.readBytes(buffer, chunkSize);
        buffer[bytesRead] = '\0';
        client.publish(resTopic.c_str(), buffer);
        delay(50);
    }

    client.publish(resTopic.c_str(), "EOF");
    logFile.close();
}