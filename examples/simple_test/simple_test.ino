/*
 * CONRAD IoT Edge Platform - Master API Example
 * Library: Bona (https://github.com/Bonaventure129/bona_conrad_library)
 * * This example demonstrates ALL features of the Bona library:
 * 1. Publishing telemetry (Floats and Strings)
 * 2. Subscribing to Dashboard Commands (Toggle switches, sliders)
 * 3. Two-way Interactive Serial Terminal
 * 4. Dual-Mode SD Card Databasing (MQTT Cloud & mDNS Local LAN)
 */

#include <Arduino.h>
#include "Bona.h"

// ---------------------------------------------------------
// 1. NETWORK CONFIGURATION
// ---------------------------------------------------------
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";

Bona bona(WIFI_SSID, WIFI_PASS);

// ---------------------------------------------------------
// 2. HARDWARE PINS
// ---------------------------------------------------------
const int RELAY_PIN = 2;   // Example: A pump or light
const int PWM_PIN = 4;     // Example: A variable speed motor
const int SD_CS_PIN = 5;   // Chip Select pin for the SD Card module

// ---------------------------------------------------------
// 3. SUBSCRIPTION CALLBACKS (Receiving Data from Dashboard)
// ---------------------------------------------------------

// Triggered when the user clicks a "Toggle" or "LED" widget
void handleRelayCommand(String message) {
    if (message == "1" || message == "ON") {
        digitalWrite(RELAY_PIN, HIGH);
        bona.consoleLog("Relay turned ON by remote operator.");
    } else {
        digitalWrite(RELAY_PIN, LOW);
        bona.consoleLog("Relay turned OFF by remote operator.");
    }
}

// Triggered when the user moves a "Slider" widget (e.g., 0-255)
void handleSliderCommand(String message) {
    int speedValue = message.toInt(); // Convert incoming string to integer
    analogWrite(PWM_PIN, speedValue);
    
    // Log the action to the dashboard's terminal widget
    bona.consoleLog("Motor speed adjusted to: " + String(speedValue));
}

// Triggered when the user types a command into the "Terminal" widget
void handleTerminalCommand(String command) {
    Serial.println("Received Terminal Command: " + command);
    
    // You can build custom CLI logic here
    if (command == "reboot") {
        bona.consoleLog("Reboot command received. Restarting ESP32...");
        delay(1000);
        ESP.restart();
    } else if (command == "ping") {
        bona.consoleLog("pong! System is healthy.");
    } else {
        bona.consoleLog("Unknown command: " + command);
    }
}

// ---------------------------------------------------------
// 4. SETUP ROUTINE
// ---------------------------------------------------------
void setup() {
    Serial.begin(115200);
    
    // Initialize Hardware Pins
    pinMode(RELAY_PIN, OUTPUT);
    pinMode(PWM_PIN, OUTPUT);

    // --- STEP A: IDENTIFY THE DEVICE ---
    // setDevice(Tenant_Namespace, Device_ID)
    bona.setDevice("conrad_industries", "master_station_1");

    // --- STEP B: REGISTER OUTPUTS (Publishing) ---
    // Tell the platform what data this device will send.
    bona.addVariable("temperature"); // Will send floats
    bona.addVariable("humidity");    // Will send floats
    bona.addVariable("status_msg");  // Will send text strings
    
    // --- STEP C: REGISTER INPUTS (Subscribing) ---
    // Link a dashboard widget topic to your C++ functions above.
    bona.onCommand("main_pump", handleRelayCommand);
    bona.onCommand("fan_speed", handleSliderCommand);
    
    // --- STEP D: REGISTER TERMINAL ---
    // Link the global/individual terminal input to your function
    bona.onTerminalInput(handleTerminalCommand);

    // --- STEP E: START THE ENGINE ---
    // begin(Enable_SD_Card, SD_CS_Pin, mDNS_Local_Hostname)
    // By providing "station1", you can download SD data instantly on the same WiFi
    // by visiting http://station1.local/ in your browser.
    bool enableSD = true; 
    bona.begin(enableSD, SD_CS_PIN, "station1"); 
    
    Serial.println("System Initialized and Connected to CONRAD IoT.");
}

// ---------------------------------------------------------
// 5. MAIN LOOP (Publishing Data)
// ---------------------------------------------------------
void loop() {
    // CRITICAL: Must be called every loop to maintain MQTT/mDNS connection
    // and automatically handle SD Card download requests.
    bona.update();

    // Use a non-blocking timer to publish data every 5 seconds
    static unsigned long lastPublishTime = 0;
    if (millis() - lastPublishTime > 5000) {
        lastPublishTime = millis();
        
        // Read your physical sensors (using random numbers for example)
        float currentTemp = 25.0 + (random(-20, 20) / 10.0);
        float currentHum = 60.0 + (random(-50, 50) / 10.0);
        
        // PUBLISH: Send Float Values (Great for Charts, Gauges, Numerics)
        bona.publish("temperature", currentTemp);
        bona.publish("humidity", currentHum);
        
        // PUBLISH: Send String Values (Great for Status indicators)
        if (currentTemp > 26.5) {
            bona.publish("status_msg", "WARNING: High Temperature");
        } else {
            bona.publish("status_msg", "System Optimal");
        }
        
        // Note: To log this data to the SD Card, you would append 
        // to a file named /YYYYMMDD.csv here as shown in the datalogger examples.
    }
}