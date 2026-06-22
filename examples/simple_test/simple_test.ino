#include "Bona.h"

Bona bona("WiFi_Name", "WiFi_Pass");

// 1. Hardware Pins
const int relayPin = 2;
const int pwmPin = 4;

// 2. Hardware Command Handlers (Receive data from Platform)
void handleRelay(String msg) {
    // Works with Toggle Widget
    digitalWrite(relayPin, (msg == "1" || msg == "ON") ? HIGH : LOW);
    bona.consoleLog("Relay toggled: " + msg);
}

void handleSlider(String msg) {
    // Works with Slider Widget (PWM 0-255)
    int speed = msg.toInt();
    analogWrite(pwmPin, speed);
    bona.consoleLog("Motor speed set to: " + String(speed));
}

void handleConsoleInput(String cmd) {
    // Works with Terminal Widget
    Serial.println("Terminal Input: " + cmd);
    if(cmd == "reboot") ESP.restart();
}

void setup() {
    Serial.begin(115200);
    pinMode(relayPin, OUTPUT);
    
    // Set your Enterprise ID and Device ID
    bona.setDevice("conrad_industries", "edge_node_1");
    
    // Register Output Variables (Send data to Platform)
    bona.addVariable("temperature"); // Use for Readout, Gauge, Chart
    bona.addVariable("system_led");  // Use for Status LED
    bona.addVariable("gps_coords");  // Use for Live Map
    
    // Register Input Commands (Receive data from Platform)
    bona.onCommand("pump_relay", handleRelay);
    bona.onCommand("motor_speed", handleSlider);
    bona.onTerminalInput(handleConsoleInput);
    
    // Start Engine: Enable SD Databasing on CS Pin 5 for Data Miner Widget
    bona.begin(true, 5); 
}

void loop() {
    bona.update();
    
    // Publish telemetry every 5 seconds
    static unsigned long lastUpdate = 0;
    if(millis() - lastUpdate > 5000) {
        lastUpdate = millis();
        
        bona.publish("temperature", 25.5);
        Serial.println("Published Temperature: 25.5");
        bona.publish("system_led", "1"); // Turns LED Widget ON
        Serial.println("Published System LED: ON");
        bona.publish("gps_coords", "6.5244,3.3792"); // Updates Live Map (Lat,Lng)
        Serial.println("Published GPS Coordinates: 6.5244,3.3792");
    }
}