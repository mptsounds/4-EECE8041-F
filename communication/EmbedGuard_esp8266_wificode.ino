/**
 ******************************************************************************
* @file		: EmbedGuard_esp8266_wificode.c
* @name	  : [EECE8041] - WiFi & WebUI hosting code for ESP8266
* @author	: Rojan Joy & Monica (Thi Kim Thu) Tong
* @date 	: 2026-02-18 [yyyy-mm-dd] (first version)
* @brief	:
*    Demonstrate the features below :
* Demonstrate the features below :
* 1. Wi-Fi Access Point & WebUI Hosting
* - Creates a Wi-Fi Access Point (EmbedGuard_AP_M) for the Raspberry Pi and user devices to connect to.
* - Uses LittleFS and ESPAsyncWebServer to asynchronously serve a web interface (HTML/CSS/JS) from flash memory.
* - Uses a DNS server to prevent PCs & mobile devices from quickly disconnecting from the ESP.
* - Handles incoming web requests (like /record) to trigger actions and serves the results back to the browser.
* 
* * 2. UART to HTTP Communication Bridge
* - Listens for serial/UART commands (PING, SNAP, REC) from the connected STM32 microcontroller.
* - Translates UART commands (or WebUI triggers) into HTTP GET requests sent to the Raspberry Pi.
* - Reads the HTTP response codes and messages from the Raspberry Pi and relays them back to the STM32 via UART.
*
*    Citations:
*    - Various examples from https://controllerstech.com/
*    - Some code was troubleshot and partially written with assistance from Copilot AI. 
*       I've reviewed and tested them to understand what they do.
 ******************************************************************************
 **/


/* LIBRARIES */
/* ======================== */
// Wi-Fi AP:
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include "config.h"

// Web UI:
#include <ESPAsyncTCP.h>       // Required for AsyncWebServer lib
#include <ESPAsyncWebServer.h> // Utilizes the ESP's low-level capacity of handling the Wi-Fi in the background -> no WebUI code needed in main while(1) loop!
                                /* NOTE: When a web request comes in, ESPAsyncWebServer triggers an interrupt that temporarily pauses the main loop, 
                                runs the server.on() code, and then goes right back to the loop. */
#include <LittleFS.h>           // Required to read the WebUI files loaded to ESP8266's flash
#include <DNSServer.h>          // Run a DNS Server to create a Captive Portal that redirects all traffic to the WebUI's IP address -> make connected devices stay connected


/* VARIABLES & STRUCTURES */
/* ======================== */
// Access Point (AP) setup:
const char* ap_ssid = SSID; // Users will see this Wi-Fi name.
const char* ap_pass = PW;      // 8+ chars. Credentials hidden in this file.
const char* PI_IP   = IP;   // Pi's static IP address.

AsyncWebServer server(80); // create an instance of an asynchronous web server & listen on TCP Port 80

DNSServer dnsServer; // create a DNS server object

// UART-related:
#define MAX_BUFFER_SIZE 100
String rxLine; // for listening to commands on Terminal/Serial Monitor (UART)
String sysHealth = "Awaiting Sync..."; // to listen to system states
String rpiResult = "No recent events."; // result of recording command

// Recording-related:
volatile bool triggerRecord = false; // has recording request been triggered from WebUI?
unsigned long pendingRecTime = 0; // non-blocking timers
int8_t isRecPending = 0;
uint8_t pendingRecSec = 10; // by default, record for 10 secs 
uint8_t targetRecDuration = 10; // sec
#define ACK_DELAY_MS 10
#define HTTP_GET_TIMEOUT 2000 // how long to wait for the RPi (in ms) before throwing HTTP Code: -1


/* FUNCTIONS */
/* ======================== */
void sendHttpGet(const String& url) {
  WiFiClient client;
  HTTPClient http;

  Serial.print("HTTP GET -> ");
  Serial.println(url);

  if (!http.begin(client, url)) {
    Serial.println(F("ERROR: http.begin failed"));
    return;
  }

  http.setTimeout(HTTP_GET_TIMEOUT); // if the RPi is offline, force the ESP to give up after this time instead of blocking for ~5 seconds (default time in this library)
  int16_t code = http.GET();
  Serial.print("HTTP code: ");
  Serial.println(code); // HTTP code. 200 means ok, 404 means forbidden, -1 means the device is disconnected, etc.

  if (code > 0) { // not -1
    rpiResult = http.getString(); // saves RPi's HTTP code response here
    Serial.println(rpiResult);
  } else {
    rpiResult = "HTTP Error: " + String(code); 
  }

  http.end();
}

/*
 * FUNCTION : handleCommand
 * DESCRIPTION : Processes an incoming string from UART
 * PARAMETERS : String cmd
 * RETURNS : void
 */
void handleCommand(String cmd) {
  cmd.trim();
  cmd.toUpperCase();

  if (cmd == "PINGPI") { // this pings the RPi
    sendHttpGet(String("http://") + PI_IP + ":5000/ping");
  } else if (cmd == "PINGESP") { // this means the STM pinging the ESP (periodic health check)
    Serial.println(F("PONG")); // answer the STM
  } else if (cmd == "SNAP") {
    sendHttpGet(String("http://") + PI_IP + ":5000/snap");
  } else if (cmd.startsWith("REC")) {
    Serial.println("ACK"); // Immediately acknowledge cmd receipt

    // Calculate record seconds:
    uint8_t comma = cmd.indexOf(',');
    targetRecDuration = (comma > 0) ? cmd.substring(comma + 1).toInt() : 10;
    if (targetRecDuration < 1) targetRecDuration = 1;
    
    // Start the non-blocking stopwatch:
    isRecPending = 1;
    pendingRecTime = millis();

    // Record command is processed in void loop()

  } else if (cmd == "STATE: OK") { /* NOTE: we'll change sys state's plain text response from here while testing, 
                  because it's far easier to flash the ESP via the .ino file than the WebUI via LittleFS */
    sysHealth = "All subsystems online."; // the WebUI fetches this string, not the short cmd
    rpiResult = "No recent events."; // flush the old recording event
  } else if (cmd == "STATE: CAU") {
    sysHealth = "Warning - Repeated card taps. Check hallway camera.";
    rpiResult = "No recent events."; // flush the old recording event
  } else if (cmd == "STATE: ERR") {
    sysHealth = "CRITICAL FAULT: Motion Sensor or RFID reader Offline";
    rpiResult = "No recent events."; // flush the old recording event
  } else if (cmd == "STATE: ALR") {
    sysHealth ="!! INTRUDER DETECTED !!";
  }else {
    // do nothing for now.
  }
}


/* SETUP */
/* ======================== */
void setup() {
  Serial.begin(115200);
  delay(200);

  // Pre-allocate some bytes for received cmd so it won't fragment the heap later:
  rxLine.reserve(MAX_BUFFER_SIZE); 

  // Mount the File System (Where the WebUI is):
  if (!LittleFS.begin()) {
    Serial.println(F("ERROR: LittleFS Mount Failed! Flash website data again via Arduino IDE 1.8.19\n\r"));
  } else {
    Serial.println(F("LittleFS Mounted Successfully."));
  }

  // Start Access Point (Wifi):
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ap_ssid, ap_pass);
  Serial.print(F("AP started. ESP IP: "));
  Serial.println(WiFi.softAPIP());
  Serial.println(F("Connect Pi to WiFi."));

  dnsServer.start(53, "*", WiFi.softAPIP()); // start the DNS server on standard port 53, routing all domain requests ("*") to the ESP's IP

  // Print WebUI info:
  Serial.print(F("To access WebUI, go to http://"));
  Serial.println(WiFi.softAPIP()); // This should print the default 192.168.4.1

  // Define Web Routes for the UI:
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(LittleFS, "/index.html", "text/html");
  });
  server.on("/style.css", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(LittleFS, "/style.css", "text/css");
  });
  server.on("/script.js", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(LittleFS, "/script.js", "text/javascript");
  });

  // Listens for the fetch("/record") from script.js
  server.on("/record", HTTP_GET, [](AsyncWebServerRequest* request) {
    triggerRecord = true; // Trip the flag
    request->send(200, "text/plain", "Recording Button Clicked");
  });

  // The WebUI will call this after pressing Record button:
  server.on("/get_result", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(200, "text/plain", rpiResult);
  });

  // Listen for health check requests from WebUI:
  server.on("/health", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(200, "text/plain", sysHealth);
});

  // Start the web server:
  server.begin();


} // end of void setup()

void loop() {
  // If recording duration has passed since we received the command, fire the HTTP request:
  if (isRecPending && (millis() - pendingRecTime >= ACK_DELAY_MS)) {
    isRecPending = 0; // Reset the flag
    sendHttpGet(String("http://") + PI_IP + ":5000/record?sec=" + String(targetRecDuration));
  }

  // Check if the WebUI button was pressed (for recording):
  if (triggerRecord) {
    triggerRecord = false; // Reset flag immediately
    Serial.println(F("WebUI triggered recording!"));
    handleCommand("REC,10"); // tell the Pi to record
  }

  // Read incoming UART commands from STM32:
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (rxLine.length() == 0) {
        continue; // ignore empty commands via UART
      }      
      handleCommand(rxLine);
      rxLine = ""; // clear buffer
    } else {
      if (rxLine.length() < MAX_BUFFER_SIZE - 1) { // only inc until we hit the buffer cap
        rxLine += c;
      } else {
        // If buffer gets too full, wipe it to prevent heap crash:
        rxLine = "";
        Serial.println(F("ERROR: UART Buffer Overflow"));
      }
    }
  } // end of while() for UART cmd

  // process background routing to DNS server:
  dnsServer.processNextRequest();
} // end of void loop()
