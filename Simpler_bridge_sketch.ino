#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ESP32Servo.h>

Servo boom1;

const int boom1pin = 27;
const int A1A = 2; 
const int A1B = 4;

const int indicatorLedRed = 17;
const int indicatorLedYellow = 5;
const int indicatorLedGreen = 16;

const int TrafficLedRed = 14;
const int TrafficLedYellow = 12;
const int TrafficLedGreen = 13;

const int trig1Pin = 26;
const int echo1Pin = 25;
const int trig2Pin = 33;
const int echo2Pin = 32;

float sensor1Distance;
float sensor2Distance;

// WiFi credentials
const char* ssid     = "KyansPhone";
const char* password = "12345678";

// Async web server on port 80
AsyncWebServer server(80);

// Demo output
const int output26 = 26;

// States
String boomGateState     = "Closed";
String bridgeState       = "Closed";
String trafficLightState = "Off";
String sensorState       = "Off";
String emergencyState    = "Off";

// Manual overrides
String boomManualState     = "Off";
String bridgeManualState   = "Off";
String bridgeProtocalManualState   = "Off";
String trafficManualState  = "Off";
String sensorManualState   = "Off";
String emergencyManualState= "Off";

// ---------- Non-blocking timing ----------
enum ActionState {IDLE, RUNNING};

struct TimedAction {
  ActionState state = IDLE;
  unsigned long startTime = 0;
  int step = 0;
};

TimedAction bridgeAction;
TimedAction AutoAction;
TimedAction fullProtocolOpenAction;
TimedAction fullProtocolCloseAction;

// ---------- Generic Handlers ----------
void handleOn(String &state) {
  state = "on";
  digitalWrite(output26, HIGH);
}

void handleOff(String &state) {
  state = "off";
  digitalWrite(output26, LOW);
}

void handleToggle(String &state) {
  state = (state == "off") ? "on" : "off";
  digitalWrite(output26, state == "on" ? HIGH : LOW);
}

void handleBoomOpen() {
  boomGateState = "Open";
  boom1.write(90);
}

void handleBoomClose() {
  boomGateState = "Closed";
  boom1.write(0);
}

void handleBridgeOpen() {
  bridgeAction.state = RUNNING;
  bridgeAction.startTime = millis();
  bridgeAction.step = 0;
}

void handleBridgeClose() {
  bridgeAction.state = RUNNING;
  bridgeAction.startTime = millis();
  bridgeAction.step = 10; // closing steps
}

void handleBridgeProtocalOpen() {
  fullProtocolOpenAction.state = RUNNING;
  fullProtocolOpenAction.startTime = millis();
  fullProtocolOpenAction.step = 0;
}

void handleBridgeProtocalClose() {
  fullProtocolCloseAction.state = RUNNING;
  fullProtocolCloseAction.startTime = millis();
  fullProtocolCloseAction.step = 0;
}
void HandleAutoModeOn() {
  sensorState = "On";
  AutoAction.state = RUNNING;
  AutoAction.startTime = millis();
  AutoAction.step = 0;
}
void HandleAutoModeOff() {
  sensorState = "Off";
  AutoAction.state = RUNNING;
  AutoAction.startTime = millis();
  AutoAction.step = 10;
}

// ---------- Web page helpers ----------
void addONOFF(String &html, const String &label, String &manualState,
                const String &state, const String &route) {
  html += "<p>" + label + " State: " + state + "</p>";
  html += "<p>";
  html += "<a href='/" + route + "/manual'><button class='button manual'>" + manualState + "</button></a> ";
  html += "<a href='/" + route + "/on'><button class='button on'>ON</button></a> ";
  html += "<a href='/" + route + "/off'><button class='button off'>OFF</button></a>";
  html += "</p>";
}

void addOPENCLOSE(String &html, const String &label, String &manualState,
                const String &state, const String &route) {
  html += "<p>" + label + " State: " + state + "</p>";
  html += "<p>";
  html += "<a href='/" + route + "/manual'><button class='button manual'>" + manualState + "</button></a> ";
  html += "<a href='/" + route + "/on'><button class='button on'>OPEN</button></a> ";
  html += "<a href='/" + route + "/off'><button class='button off'>CLOSE</button></a>";
  html += "</p>";
}

String buildRootPage() {
  String html = "<!DOCTYPE html><html><head>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<meta http-equiv='refresh' content='1'>";
  html += "<style>";
  html += "body { background: #2e2b64; font-family: Arial; color: white; text-align: center; }";
  html += ".button { padding: 16px; font-size: 20px; margin: 6px; border: none; border-radius: 10px; cursor: pointer; }";
  html += ".on { background: green; color: white; }";
  html += ".off { background: red; color: white; }";
  html += ".manual { background: orange; color: white; }";
  html += "</style></head><body>";
  html += "<h1>Bridge Controls</h1>";

  addOPENCLOSE(html, "Boom Gate", boomManualState, boomGateState, "boom");
  addOPENCLOSE(html, "Bridge", bridgeManualState, bridgeState, "bridge");
  addOPENCLOSE(html, "Bridge Full Protocal", bridgeProtocalManualState, bridgeState, "bridgeprotocal");
  addONOFF(html, "Traffic Light", trafficManualState, trafficLightState, "traffic");
  addONOFF(html, "Sensor", sensorManualState, sensorState, "sensor");
  addONOFF(html, "Emergency", emergencyManualState, emergencyState, "emergency");

  html += "</body></html>";
  return html;
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);
  pinMode(output26, OUTPUT);
  digitalWrite(output26, LOW);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");
  Serial.print("IP: "); Serial.println(WiFi.localIP());

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(200, "text/html", buildRootPage());
  });

  // Boom routes
  server.on("/boom/manual", HTTP_GET, [](AsyncWebServerRequest *request){ handleToggle(boomManualState); request->redirect("/"); });
  server.on("/boom/on", HTTP_GET, [](AsyncWebServerRequest *request){ handleBoomOpen(); request->redirect("/"); });
  server.on("/boom/off", HTTP_GET, [](AsyncWebServerRequest *request){ handleBoomClose(); request->redirect("/"); });

  // Bridge routes
  server.on("/bridge/manual", HTTP_GET, [](AsyncWebServerRequest *request){ handleToggle(bridgeManualState); request->redirect("/"); });
  server.on("/bridge/on", HTTP_GET, [](AsyncWebServerRequest *request){ handleBridgeOpen(); request->redirect("/"); });
  server.on("/bridge/off", HTTP_GET, [](AsyncWebServerRequest *request){ handleBridgeClose(); request->redirect("/"); });
  server.on("/bridgeprotocal/on", HTTP_GET, [](AsyncWebServerRequest *request){ handleBridgeProtocalOpen(); request->redirect("/"); });
  server.on("/bridgeprotocal/off", HTTP_GET, [](AsyncWebServerRequest *request){ handleBridgeProtocalClose(); request->redirect("/"); });

  // Traffic, Sensor, Emergency routes
  server.on("/traffic/manual", HTTP_GET, [](AsyncWebServerRequest *request){ handleToggle(trafficManualState); request->redirect("/"); });
  server.on("/traffic/on", HTTP_GET, [](AsyncWebServerRequest *request){ handleOn(trafficLightState); request->redirect("/"); });
  server.on("/traffic/off", HTTP_GET, [](AsyncWebServerRequest *request){ handleOff(trafficLightState); request->redirect("/"); });

  server.on("/sensor/manual", HTTP_GET, [](AsyncWebServerRequest *request){ handleToggle(sensorManualState); request->redirect("/"); });
  server.on("/sensor/on", HTTP_GET, [](AsyncWebServerRequest *request){ HandleAutoModeOn(); request->redirect("/"); });
  server.on("/sensor/off", HTTP_GET, [](AsyncWebServerRequest *request){ HandleAutoModeOff(); request->redirect("/"); });

  server.on("/emergency/manual", HTTP_GET, [](AsyncWebServerRequest *request){ handleToggle(emergencyManualState); request->redirect("/"); });
  server.on("/emergency/on", HTTP_GET, [](AsyncWebServerRequest *request){ handleOn(emergencyState); request->redirect("/"); });
  server.on("/emergency/off", HTTP_GET, [](AsyncWebServerRequest *request){ handleOff(emergencyState); request->redirect("/"); });

  server.begin();
  Serial.println("Async HTTP server started");

  // Pins setup
  boom1.attach(boom1pin);
  pinMode(A1A, OUTPUT);
  pinMode(A1B, OUTPUT);
  pinMode(trig1Pin, OUTPUT);
  pinMode(echo1Pin, INPUT);
  pinMode(indicatorLedGreen, OUTPUT);
  pinMode(indicatorLedYellow, OUTPUT);
  pinMode(indicatorLedRed, OUTPUT);
  pinMode(TrafficLedGreen, OUTPUT);
  pinMode(TrafficLedYellow, OUTPUT);
  pinMode(TrafficLedRed, OUTPUT);
  digitalWrite(TrafficLedGreen, HIGH);
}

// ---------- Loop ----------
void loop() {
  unsigned long now = millis();
  unsigned long nowMic = micros();
  // ---------------- Auto sequence ----------------
  if (AutoAction.state == RUNNING) {
    // sense sequence
    if (AutoAction.step == 0) {
      digitalWrite(trig1Pin, LOW);
      AutoAction.startTime = nowMic;
      AutoAction.step = 1;
    } 
    else if (AutoAction.step == 1 && nowMic - AutoAction.startTime >= 2) {
      digitalWrite(trig1Pin, HIGH);
      AutoAction.startTime = nowMic;
      AutoAction.step = 2;
    }
    else if (AutoAction.step == 2 && nowMic - AutoAction.startTime >= 10) {
      digitalWrite(trig1Pin, LOW);
      float duration1 = pulseIn(echo1Pin, HIGH);
      sensor1Distance = (duration1*.0343)/2;
      Serial.print("Distance1: ");
      Serial.println(sensor1Distance);
      AutoAction.startTime = now;
      AutoAction.step = 3;
    }
    else if (AutoAction.step == 3 && now - AutoAction.startTime >= 100) {
      digitalWrite(trig2Pin, LOW);
      AutoAction.startTime = nowMic;
      AutoAction.step = 4;
    } 
    else if (AutoAction.step == 4 && nowMic - AutoAction.startTime >= 2) {
      digitalWrite(trig2Pin, HIGH);
      AutoAction.startTime = nowMic;
      AutoAction.step = 5;
    }
    else if (AutoAction.step == 5 && nowMic - AutoAction.startTime >= 10) {
      digitalWrite(trig2Pin, LOW);
      float duration2 = pulseIn(echo2Pin, HIGH);
      sensor2Distance = (duration2*.0343)/2;
      Serial.print("Distance2: ");
      Serial.println(sensor2Distance);
      AutoAction.startTime = now;
      AutoAction.step = 6;
    }
    else if (AutoAction.step == 6 && now - AutoAction.startTime >= 100) {
      if (sensor1Distance <= 10 || sensor2Distance <= 10){
        if (bridgeState == "Closed"){
          handleBridgeProtocalOpen();
        }else if (bridgeState == "Open"){
          handleBridgeProtocalClose();
        }
      }
      AutoAction.step = 0;
    }

    if (AutoAction.step == 10) {
      AutoAction.state = IDLE;
    } 
  }

  // ---------------- Bridge sequence ----------------
  if (bridgeAction.state == RUNNING) {
    // Open sequence
    if (bridgeAction.step == 0 && bridgeState == "Closed") {
      digitalWrite(indicatorLedRed, LOW);
      digitalWrite(indicatorLedYellow, HIGH);
      digitalWrite(A1A, HIGH);
      digitalWrite(A1B, LOW);
      bridgeAction.startTime = now;
      bridgeAction.step = 1;
    } 
    else if (bridgeAction.step == 1 && now - bridgeAction.startTime >= 2000) {
      digitalWrite(A1A, LOW);
      digitalWrite(A1B, LOW);
      digitalWrite(indicatorLedYellow, LOW);
      bridgeState = "Open";
      digitalWrite(indicatorLedGreen, HIGH);
      bridgeAction.startTime = now;
      bridgeAction.step = 2;
    }
    else if (bridgeAction.step == 2 && now - bridgeAction.startTime >= 1000) {
      bridgeAction.state = IDLE;
    }

    // Close sequence
    if (bridgeAction.step == 10 && bridgeState == "Open") {
      digitalWrite(indicatorLedGreen, LOW);
      digitalWrite(indicatorLedYellow, HIGH);
      digitalWrite(A1A, LOW);
      digitalWrite(A1B, HIGH);
      bridgeAction.startTime = now;
      bridgeAction.step = 11;
    }
    else if (bridgeAction.step == 11 && now - bridgeAction.startTime >= 2000) {
      digitalWrite(A1A, LOW);
      digitalWrite(A1B, LOW);
      digitalWrite(indicatorLedYellow, LOW);
      bridgeState = "Closed";
      digitalWrite(indicatorLedRed, HIGH);
      bridgeAction.startTime = now;
      bridgeAction.step = 12;
    }
    else if (bridgeAction.step == 12 && now - bridgeAction.startTime >= 1000) {
      bridgeAction.state = IDLE;
    }
  }

  // ---------------- Full Protocol Open ----------------
  if (fullProtocolOpenAction.state == RUNNING) {
    switch(fullProtocolOpenAction.step) {
      case 0:
        digitalWrite(TrafficLedRed, LOW);
        digitalWrite(TrafficLedGreen, LOW);
        digitalWrite(TrafficLedYellow, HIGH);
        fullProtocolOpenAction.startTime = now;
        fullProtocolOpenAction.step = 1;
        break;
      case 1:
        if (now - fullProtocolOpenAction.startTime >= 5000) {
          digitalWrite(TrafficLedYellow, LOW);
          digitalWrite(TrafficLedRed, HIGH);
          fullProtocolOpenAction.startTime = now;
          fullProtocolOpenAction.step = 2;
        }
        break;
      case 2:
        if (now - fullProtocolOpenAction.startTime >= 1000) {
          boom1.write(0);
          fullProtocolOpenAction.startTime = now;
          fullProtocolOpenAction.step = 3;
        }
        break;
      case 3:
        if (now - fullProtocolOpenAction.startTime >= 1000) {
          handleBridgeOpen();
          fullProtocolOpenAction.state = IDLE;
        }
        break;
    }
  }

 // ---------------- Full Protocol Close ----------------
if (fullProtocolCloseAction.state == RUNNING) {
    switch(fullProtocolCloseAction.step) {
      case 0: // Start bridge closing
        handleBridgeClose();  // triggers non-blocking bridge close
        fullProtocolCloseAction.step = 1; // move to next step
        break;

      case 1: // Wait for bridge to finish closing
        if (bridgeAction.state == IDLE) { // only continue when bridge is fully closed
          boom1.write(90); // raise boom
          fullProtocolCloseAction.startTime = now;
          fullProtocolCloseAction.step = 2;
        }
        break;

      case 2: // wait 1 second after raising boom
        if (now - fullProtocolCloseAction.startTime >= 1000) {
          digitalWrite(TrafficLedRed, LOW);
          digitalWrite(TrafficLedYellow, LOW);
          digitalWrite(TrafficLedGreen, HIGH);
          fullProtocolCloseAction.state = IDLE; // sequence finished
        }
        break;
    }
  }
}