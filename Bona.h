#ifndef BONA_H
#define BONA_H

#include <WiFi.h>
#include <PubSubClient.h>
#include <SD.h>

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
    bool sdEnabled;
    
    struct CommandHandler { String subTopic; CommandCallback callback; };
    CommandHandler commands[15]; 
    int commandCount = 0;
    
    CommandCallback terminalCallback;

    static void internalCallback(char* topic, byte* payload, unsigned int length);
    void handleHistoryRequest(String dateParam);
    void reconnect();
    static Bona* instance;

public:
    Bona(const char* wifi_ssid, const char* wifi_pass);
    
    void setDevice(const char* companyName, const char* devId);
    void addVariable(const char* sensorName);
    void onCommand(const char* switchName, CommandCallback callback);
    
    // NEW: Attach a function to intercept terminal input from the web
    void onTerminalInput(CommandCallback callback);
    // NEW: Print directly to the web dashboard terminal
    void consoleLog(String text);

    void begin(bool enableSD = false, int sd_cs_pin = 5);
    void update();
    void publish(const char* variableName, float value);
    void publish(const char* variableName, const char* textValue);
};
#endif