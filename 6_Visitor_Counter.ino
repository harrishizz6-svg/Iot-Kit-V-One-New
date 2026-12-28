/*
  ESP32 publish telemetry data to VOne Cloud (Visitor Counter) - revised

  Board: Cytron Maker ESP32 (classic ESP32-WROOM-32E)
  IMPORTANT: never use GPIO 6-11 on this chip. They are wired to the flash memory.

  How it is organised:
    ioTask()  - sensors, buzzer, LEDs. Keeps running even when the network is stuck.
    loop()    - WiFi, V-One Cloud, telemetry.
*/

#include "VOneMqttClient.h"
#include <ESP32Servo.h>
#include <esp_system.h>

//define device id
const char* InfraredSensor = "39bb64d2-610f-4ba1-90e1-3e711d1ac588";  //Replace with the deviceID of YOUR infrared sensor
const char* ServoMotor = "975a1ba7-76dd-41c4-9248-67b9e5992bc3";      //Replace with the deviceID of YOUR servo motor

//Used Pins
const int InfraredPin1 = 17;   //Left side Maker Port  -> EXIT  (count - 1)
const int InfraredPin2 = 14;   //Right side Maker Port -> ENTRY (count + 1)
const int ledPin = 2;          //Onboard LED
const int buzzer = 26;         //Onboard buzzer (mute switch must be unmuted)
const int servoPin = 21;       //Servo signal

//Settings
const int IR_DETECTED = LOW;   //Most IR obstacle sensors give LOW when blocked. Change to HIGH if yours is opposite.
const int LIMIT = 10;
const int SERVO_CLOSED = 0;              //Servo angle at rest
const int SERVO_OPEN = 90;               //Servo angle after the entry or exit sensor is triggered
const unsigned long SERVO_OPEN_MS = 3000;   //How long it stays open
const unsigned long DEBOUNCE_MS = 50;
const unsigned long BEEP_MS = 150;
const unsigned long WIFI_RETRY_MS = 15000;
const unsigned long MQTT_RETRY_MS = 5000;
const unsigned long STATUS_PRINT_MS = 10000;

Servo Myservo;
VOneMqttClient voneClient;

volatile int visitorCount = 0;

//Debounced IR sensor: reports each new detection only once
struct IrSensor {
  int pin;
  int lastReading;
  int stableState;
  unsigned long changedAt;

  void begin(int p) {
    pin = p;
    pinMode(pin, INPUT_PULLUP);
    lastReading = stableState = digitalRead(pin);
    changedAt = millis();
  }

  bool newDetection() {
    int reading = digitalRead(pin);
    if (reading != lastReading) {
      lastReading = reading;
      changedAt = millis();
    }
    if (reading != stableState && (millis() - changedAt) >= DEBOUNCE_MS) {
      stableState = reading;
      Serial.printf("Pin %d: %s\n", pin, stableState == IR_DETECTED ? "BLOCKED" : "clear");
      return stableState == IR_DETECTED;
    }
    return false;
  }
};

IrSensor exitSensor;
IrSensor entrySensor;

bool beeping = false;
unsigned long beepStart = 0;
unsigned long lastStatusPrint = 0;
volatile bool gateOpen = false;
unsigned long gateOpenedAt = 0;

unsigned long lastMsgTime = 0;
unsigned long lastWifiAttempt = 0;
unsigned long lastMqttAttempt = 0;

// ---------------- Sensors and outputs ----------------

void startBeep() {
  tone(buzzer, 500);
  beeping = true;
  beepStart = millis();
}

void updateBeep() {
  if (beeping && (millis() - beepStart) >= BEEP_MS) {
    noTone(buzzer);
    beeping = false;
  }
}

void openGate() {
  Myservo.write(SERVO_OPEN);
  gateOpen = true;
  gateOpenedAt = millis();
  Serial.println("Servo: open");
}

void updateGate() {
  if (gateOpen && (millis() - gateOpenedAt) >= SERVO_OPEN_MS) {
    Myservo.write(SERVO_CLOSED);
    gateOpen = false;
    Serial.println("Servo: closed");
  }
}

void updateLights() {
  digitalWrite(ledPin, visitorCount >= LIMIT ? HIGH : LOW);   //LED on when full
}

void ioStep() {
  if (entrySensor.newDetection()) {
    visitorCount = visitorCount + 1;
    Serial.printf("Entry -> count = %d\n", visitorCount);
    startBeep();
    openGate();   //Open the gate for the person coming in
  }

  if (exitSensor.newDetection()) {
    openGate();   //Servo moves on every exit detection, even when count is 0
    if (visitorCount > 0) {
      visitorCount = visitorCount - 1;
      Serial.printf("Exit  -> count = %d\n", visitorCount);
      startBeep();
    }
  }

  updateBeep();
  updateGate();
  updateLights();

  if ((millis() - lastStatusPrint) >= STATUS_PRINT_MS) {
    lastStatusPrint = millis();
    bool wifiUp = WiFi.status() == WL_CONNECTED;
    Serial.printf("[status] uptime %lus | WiFi %s | RSSI %d | free heap %u | count %d\n",
                  millis() / 1000, wifiUp ? "OK" : "DOWN",
                  wifiUp ? (int)WiFi.RSSI() : 0, (unsigned)ESP.getFreeHeap(), visitorCount);
  }
}

void ioTask(void* parameter) {
  for (;;) {
    ioStep();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

// ---------------- Network ----------------

void setup_wifi() {
  Serial.print("Connecting to ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);   //Power saving off: steadier MQTT connection
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start) < 20000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi connected, IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi not ready yet. Counting continues; will keep retrying.");
  }
  lastWifiAttempt = millis();
}

void maintainConnection() {
  if (WiFi.status() != WL_CONNECTED) {
    if ((millis() - lastWifiAttempt) >= WIFI_RETRY_MS) {
      lastWifiAttempt = millis();
      Serial.println("WiFi lost, reconnecting...");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    return;   //Do not try MQTT without WiFi
  }
  lastWifiAttempt = millis();

  if (!voneClient.connected() && (millis() - lastMqttAttempt) >= MQTT_RETRY_MS) {
    Serial.println("Connecting to V-One...");
    voneClient.reconnect();
    lastMqttAttempt = millis();

    if (voneClient.connected()) {
      voneClient.publishDeviceStatusEvent(InfraredSensor, true);
      voneClient.publishDeviceStatusEvent(ServoMotor, true);
    }
  }
}

void triggerActuator_callback(const char* actuatorDeviceId, const char* actuatorCommand)
{
  //actuatorCommand format {"servo":90}
  Serial.printf("Command received: %s : %s\n", actuatorDeviceId, actuatorCommand);

  if (String(actuatorDeviceId) != ServoMotor) {
    voneClient.publishActuatorStatusEvent(actuatorDeviceId, actuatorCommand, "No actuator found", false);
    return;
  }

  JSONVar command = JSON.parse(actuatorCommand);
  if (JSON.typeof(command) == "object") {
    JSONVar keys = command.keys();
    if (keys.length() > 0) {
      JSONVar value = command[keys[0]];
      if (JSON.typeof(value) == "number") {
        int angle = constrain((int)value, 0, 180);
        gateOpen = false;   //A cloud command cancels the automatic close
        Myservo.write(angle);
        voneClient.publishActuatorStatusEvent(actuatorDeviceId, actuatorCommand, "", true);
        return;
      }
    }
  }
  voneClient.publishActuatorStatusEvent(actuatorDeviceId, actuatorCommand, "Invalid command", false);
}

// ---------------- Setup and loop ----------------

void printResetReason() {
  esp_reset_reason_t reason = esp_reset_reason();
  Serial.print("Last reset reason: ");
  switch (reason) {
    case ESP_RST_POWERON:  Serial.println("power on / reset button"); break;
    case ESP_RST_BROWNOUT: Serial.println("BROWNOUT - supply voltage dropped (check servo power)"); break;
    case ESP_RST_PANIC:    Serial.println("PANIC - software crash"); break;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      Serial.println("WATCHDOG - code was stuck"); break;
    case ESP_RST_SW:       Serial.println("software restart (ESP.restart)"); break;
    default:               Serial.printf("other (code %d)\n", (int)reason); break;
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  printResetReason();

  //Outputs first
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, LOW);
  pinMode(buzzer, OUTPUT);

  Serial.println("Servo test: it should move now...");
  //Servo moves to start position before WiFi starts, so their current peaks do not overlap
  ESP32PWM::allocateTimer(2);   //Give the servo its own timer, away from the buzzer
  Myservo.setPeriodHertz(50);
  Myservo.attach(servoPin, 500, 2400);
  Myservo.write(SERVO_CLOSED);
  delay(700);
  Myservo.write(SERVO_OPEN);
  delay(700);
  Myservo.write(SERVO_CLOSED);
  delay(700);

  entrySensor.begin(InfraredPin2);
  exitSensor.begin(InfraredPin1);

  setup_wifi();
  Serial.println("Setting up V-One...");
  voneClient.setup();
  voneClient.registerActuatorCallback(triggerActuator_callback);

  //Priority 2 (above loop) so counting continues while the network code is busy
  xTaskCreatePinnedToCore(ioTask, "io", 4096, NULL, 2, NULL, 1);

  lastMqttAttempt = millis() - MQTT_RETRY_MS;   //connect immediately
  Serial.println("Setup complete. Counting started.");
}

void loop() {
  maintainConnection();

  if (voneClient.connected()) {
    voneClient.loop();

    if ((millis() - lastMsgTime) >= INTERVAL) {
      lastMsgTime = millis();
      voneClient.publishTelemetryData(InfraredSensor, "Obstacle", visitorCount);
    }
  }

  delay(10);
}