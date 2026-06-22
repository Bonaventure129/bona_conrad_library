#ifndef BONA_H
#define BONA_H

#include <WiFi.h>
#include <PubSubClient.h>
#include <SD.h>
#include <WebServer.h>
#include <ESPmDNS.h>

typedef void (*CommandCallback)(String message);

class Bona {
private:
    const char* ssid;
    const char* password;
    const char* mqtt_server;
    
    String tenantUser;
    String deviceId;
    String topicList; 
    
    WiFiClient espClient;
    PubSubClient client;
    WebServer server;
    bool sdEnabled;
    bool serverStarted;
    
    struct CommandHandler { String subTopic; CommandCallback callback; };
    CommandHandler commands[15]; 
    int commandCount = 0;
    
    CommandCallback terminalCallback;

    static void internalCallback(char* topic, byte* payload, unsigned int length);
    void handleHistoryRequest(String actionType, String dateParam, String resTopic);
    void handleLocalDownload();
    void reconnect();
    static Bona* instance;

public:
    Bona(const char* wifi_ssid, const char* wifi_pass);
    
    void setDevice(const char* companyName, const char* devId);
    void addVariable(const char* sensorName);
    void onCommand(const char* switchName, CommandCallback callback);
    void onTerminalInput(CommandCallback callback);
    void consoleLog(String text);

    // V8: Pass mDNS hostname here
    void begin(bool enableSD = false, int sd_cs_pin = 5, const char* localHostname = "");
    void update();
    void publish(const char* variableName, float value);
    void publish(const char* variableName, const char* textValue);
};
#endif