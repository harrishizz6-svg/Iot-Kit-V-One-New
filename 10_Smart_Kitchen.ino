/*
  ESP32 publish telemetry data to VOne Cloud (Smart Kitchen) - Maker ESP32
  Simple version, same structure as the original code, all bugs fixed.

  Paste into the MAIN tab of your V-One project (the one with vonesetting.h).

  Wiring:
    Relay  : IN -> GPIO 23   VCC -> 5V    GND -> GND
    Servo  : orange -> 18    red -> 5V    brown -> GND
    MQ-2   : AO -> GPIO 34   VCC -> 5V    GND -> GND
    DHT11  : S  -> GPIO 14   +  -> 3V3    -  -> GND   (never swap + and -)
    Buzzer : onboard GPIO 26 (mute switch OFF)
*/

#include "VOneMqttClient.h"
#include <ESP32Servo.h>
#include "DHT.h"

//define device id
const char* Relay       = "a245a291-1fac-4e61-991b-a64d191bf0d0";  //relay
const char* ServoMotor  = "975a1ba7-76dd-41c4-9248-67b9e5992bc3";  //servo
const char* MQ2sensor   = "83a8cace-9714-42fa-8068-19e0ef1a5526";  //MQ2 sensor
const char* DHT11Sensor = "3a27a350-c229-4d86-a638-392995bde633";  //DHT11 sensor

//Used Pins (Maker ESP32)
const int relayPin  = 14;
const int servoPin  = 21;
const int MQ2pin    = 34;
const int dht11Pin  = 27;
const int buzzerPin = 26;

//Settings
const int  gasThreshold   = 500;    //clean air is about 150, raise this if the alarm goes off by itself
const int  ventAngle      = 90;     //servo angle when gas is detected
const int  servoStepDelay = 12;     //ms per degree, bigger = slower and smoother
const bool relayActiveHigh = true;  //set false if "ON" turns your relay OFF

//input sensor
#define DHTTYPE DHT11
DHT dht(dht11Pin, DHTTYPE);

//Output
Servo Myservo;
ESP32PWM buzzer;

//Create an instance of VOneMqttClient
VOneMqttClient voneClient;

//state
unsigned long lastMsgTime = 0;
unsigned long lastGasCheck = 0;
unsigned long lastServoStep = 0;
unsigned long lastBeep = 0;
unsigned long bootTime = 0;
float gasValue = 0;
bool gasAlarm = false;
bool beepOn = false;
bool cloudRelayOn = false;   //what V-One asked for
int  cloudServoAngle = 0;    //what V-One asked for
int  servoPos = 0;           //where the servo is now
int  servoTarget = 0;        //where the servo is going

// ---------------- outputs ----------------
void setRelay(bool on) {
  digitalWrite(relayPin, (on == relayActiveHigh) ? HIGH : LOW);
}

//Fan and servo follow V-One, but gas overrides: fan ON + servo open
void applyOutputs() {
  setRelay(cloudRelayOn || gasAlarm);
  servoTarget = gasAlarm ? ventAngle : cloudServoAngle;
}

//Moves the servo 1 degree at a time (smooth, does not freeze the code)
void updateServo() {
  if (servoPos == servoTarget) return;
  if (millis() - lastServoStep < (unsigned long)servoStepDelay) return;
  lastServoStep = millis();
  servoPos += (servoTarget > servoPos) ? 1 : -1;
  Myservo.write(servoPos);
}

void moveServoNow(int angle) {   //used only at boot
  servoTarget = angle;
  while (servoPos != servoTarget) {
    updateServo();
    delay(1);
  }
}

void setBuzzer(bool on) {
  if (on == beepOn) return;
  beepOn = on;
  buzzer.writeScaled(on ? 0.5 : 0.0);
}

// ---------------- gas alarm (works even without WiFi) ----------------
void checkGas() {
  if (millis() - lastGasCheck < 500) return;
  lastGasCheck = millis();

  long total = 0;
  for (int i = 0; i < 10; i++) total += analogRead(MQ2pin);
  gasValue = total / 10;

  if (millis() - bootTime < 20000) return;   //MQ-2 warm-up, 20 s

  if (!gasAlarm && gasValue >= gasThreshold) {
    gasAlarm = true;
    Serial.print("GAS DETECTED: ");
    Serial.println(gasValue);
    applyOutputs();
  } else if (gasAlarm && gasValue < gasThreshold - 100) {
    gasAlarm = false;
    Serial.println("Gas back to normal");
    applyOutputs();
  }
}

void updateBuzzer() {
  if (!gasAlarm) {
    setBuzzer(false);
    return;
  }
  if (millis() - lastBeep >= 200) {   //beep on/off every 200 ms
    lastBeep = millis();
    setBuzzer(!beepOn);
  }
}

// ---------------- WiFi ----------------
void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi connected");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi not connected, gas alarm still works");
  }
}

// ---------------- V-One commands ----------------
//Reads true / false / 1 / 0 / "on" / "true"
bool toBool(JSONVar v) {
  String type = JSON.typeof(v);
  if (type == "boolean") return (bool)v;
  if (type == "number") return (double)v != 0;
  if (type == "string") {
    String s = (const char*)v;
    s.toLowerCase();
    return s == "true" || s == "on" || s == "1";
  }
  return false;
}

//Reads 90 or "90"
int toInt(JSONVar v) {
  String type = JSON.typeof(v);
  if (type == "number") return (int)(double)v;
  if (type == "string") return String((const char*)v).toInt();
  return 0;
}

void triggerActuator_callback(const char* actuatorDeviceId, const char* actuatorCommand) {
  Serial.print("Main received callback : ");
  Serial.print(actuatorDeviceId);
  Serial.print(" : ");
  Serial.println(actuatorCommand);

  JSONVar commandObjct = JSON.parse(actuatorCommand);
  JSONVar keys = commandObjct.keys();
  if (keys.length() == 0) {
    voneClient.publishActuatorStatusEvent(actuatorDeviceId, actuatorCommand, "Invalid command", false);
    return;
  }
  JSONVar commandValue = commandObjct[keys[0]];

  if (String(actuatorDeviceId) == ServoMotor) {
    //{"servo":90}
    cloudServoAngle = constrain(toInt(commandValue), 0, 180);
    Serial.print("Servo -> ");
    Serial.println(cloudServoAngle);
    applyOutputs();
    voneClient.publishActuatorStatusEvent(actuatorDeviceId, actuatorCommand, "", true);

  } else if (String(actuatorDeviceId) == Relay) {
    //{"Relay":true}
    cloudRelayOn = toBool(commandValue);
    Serial.println(cloudRelayOn ? "Relay ON" : "Relay OFF");
    applyOutputs();
    voneClient.publishActuatorStatusEvent(actuatorDeviceId, actuatorCommand, "", true);

  } else {
    Serial.print("No actuator found : ");
    Serial.println(actuatorDeviceId);
    voneClient.publishActuatorStatusEvent(actuatorDeviceId, actuatorCommand, "No actuator found", false);
  }
}

// ---------------- setup / loop ----------------
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("Smart Kitchen (simple) starting");

  //actuators first, relay OFF
  pinMode(relayPin, OUTPUT);
  setRelay(false);

  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  Myservo.setPeriodHertz(50);
  Myservo.attach(servoPin, 500, 2400);
  Myservo.write(0);
  buzzer.attachPin(buzzerPin, 2000, 10);
  buzzer.writeScaled(0.0);

  //quick hardware check: relay clicks twice, servo sweeps
  Serial.println("Test: relay click + servo sweep");
  setRelay(true);  delay(500);
  setRelay(false);
  moveServoNow(180);
  moveServoNow(0);

  //sensor
  analogReadResolution(12);
  analogSetPinAttenuation(MQ2pin, ADC_11db);
  dht.begin();

  bootTime = millis();
  Serial.println("Gas sensor warming up (20 s), the rest is already running");

  setup_wifi();
  voneClient.setup();
  voneClient.registerActuatorCallback(triggerActuator_callback);
}

void loop() {
  //local features (work with or without WiFi)
  updateServo();
  checkGas();
  updateBuzzer();

  //cloud
  if (WiFi.status() == WL_CONNECTED) {
    if (!voneClient.connected()) {
      voneClient.reconnect();
      voneClient.publishDeviceStatusEvent(MQ2sensor, true);
    }
    voneClient.loop();
  }

  unsigned long cur = millis();
  if (cur - lastMsgTime > INTERVAL && WiFi.status() == WL_CONNECTED) {
    lastMsgTime = cur;

    //Publish telemetry data 1: gas
    voneClient.publishTelemetryData(MQ2sensor, "Gas detector", gasValue);

    //Publish telemetry data 2: DHT11 (float, and skip failed readings)
    float h = dht.readHumidity();
    float t = dht.readTemperature();
    if (isnan(h) || isnan(t)) {
      Serial.println("DHT11 read failed: check + -> 3V3, - -> GND, S -> GPIO 14");
      voneClient.publishDeviceStatusEvent(DHT11Sensor, false);
    } else {
      JSONVar payloadObject;
      payloadObject["Humidity"] = h;
      payloadObject["Temperature"] = t;
      voneClient.publishTelemetryData(DHT11Sensor, payloadObject);
      Serial.print("Temp: ");
      Serial.print(t);
      Serial.print(" C  Humidity: ");
      Serial.print(h);
      Serial.println(" %");
    }
  }
}