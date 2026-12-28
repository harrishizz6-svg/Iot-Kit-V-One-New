/*
  ESP32 Pet Feeder - VOne Cloud
  Servo works in 2 phases:
    CLOSE        : 0 degrees
    COMPARTMENT 1: 180 degrees

  Every time the infrared sensor detects movement,
  the servo goes to the next phase:  CLOSE -> COMP 1 -> CLOSE ...
  VOne cloud commands still work:  {"servo":180}
*/

#include "VOneMqttClient.h"
#include <ESP32Servo.h>

//define device id
const char* ServoMotor = "975a1ba7-76dd-41c4-9248-67b9e5992bc3";      //Replace with YOUR deviceID for the servo
const char* InfraredSensor = "39bb64d2-610f-4ba1-90e1-3e711d1ac588";  //Replace with YOUR deviceID for the infrared sensor

//Used Pins
const int servoPin = 18;
const int InfraredPin = 34;

//Servo phases (degrees)
const int ANGLE_CLOSE_A = 0;     // closed
const int ANGLE_COMP1   = 180;   // first compartment

const int STEP_DELAY_MS = 15;    // smaller = faster movement

// Order the servo follows each time the IR sensor is triggered
const int phaseSequence[2] = {ANGLE_CLOSE_A, ANGLE_COMP1};
int phaseIndex = 0;

// IR trigger handling
const unsigned long IR_COOLDOWN_MS = 2000;   // ignore new triggers for 2 s after one
bool lastObstacle = false;
unsigned long lastTriggerTime = 0;

Servo Myservo;
int currentAngle = ANGLE_CLOSE_A;
int targetAngle  = ANGLE_CLOSE_A;
unsigned long lastStepTime = 0;

//Create an instance of VOneMqttClient
VOneMqttClient voneClient;

//last message time
unsigned long lastMsgTime = 0;

bool isValidPhase(int angle) {
  return angle == ANGLE_CLOSE_A || angle == ANGLE_COMP1;
}

// Moves the servo 1 degree at a time without blocking the MQTT loop
void updateServo() {
  if (currentAngle == targetAngle) return;
  if (millis() - lastStepTime < STEP_DELAY_MS) return;
  lastStepTime = millis();

  currentAngle += (targetAngle > currentAngle) ? 1 : -1;
  Myservo.write(currentAngle);
}

// Checks the IR sensor and advances the servo to the next phase on a new detection
void checkInfraredTrigger() {
  bool obstacle = !digitalRead(InfraredPin);   // same logic as before: detected = true

  // act only on the moment it changes from "nothing" to "detected"
  if (obstacle && !lastObstacle && (millis() - lastTriggerTime > IR_COOLDOWN_MS)) {
    lastTriggerTime = millis();

    phaseIndex = (phaseIndex + 1) % 2;
    targetAngle = phaseSequence[phaseIndex];

    Serial.print("IR triggered -> phase ");
    Serial.print(phaseIndex);
    Serial.print(" -> ");
    Serial.print(targetAngle);
    Serial.println(" deg");
  }
  lastObstacle = obstacle;
}

void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi connected");
  Serial.println("IP address: ");
  Serial.println(WiFi.localIP());
}

void triggerActuator_callback(const char* actuatorDeviceId, const char* actuatorCommand)
{
  //actuatorCommand format {"servo":180}
  Serial.print("Main received callback : ");
  Serial.print(actuatorDeviceId);
  Serial.print(" : ");
  Serial.println(actuatorCommand);

  String errorMsg = "";
  bool ok = true;

  JSONVar commandObjct = JSON.parse(actuatorCommand);
  JSONVar keys = commandObjct.keys();

  if (String(actuatorDeviceId) == ServoMotor)
  {
    JSONVar commandValue = "";
    for (int i = 0; i < keys.length(); i++) {
      commandValue = commandObjct[keys[i]];
    }

    if (String(JSON.typeof(commandValue)) != "number") {
      errorMsg = "Servo value must be a number";
      ok = false;
    } else {
      int angle = (int)commandValue;
      if (isValidPhase(angle)) {
        targetAngle = angle;   // updateServo() moves there smoothly

        // keep the IR sequence in sync with what the cloud just set
        if (angle == ANGLE_COMP1) phaseIndex = 1;
        else phaseIndex = 0;

        Serial.print("Servo target : ");
        Serial.println(targetAngle);
      } else {
        errorMsg = "Invalid phase. Use 0 (close) or 180 (comp 1)";
        ok = false;
      }
    }
    voneClient.publishActuatorStatusEvent(actuatorDeviceId, actuatorCommand, errorMsg.c_str(), ok);
  }
  else
  {
    Serial.print(" No actuator found : ");
    Serial.println(actuatorDeviceId);
    errorMsg = "No actuator found";
    voneClient.publishActuatorStatusEvent(actuatorDeviceId, actuatorCommand, errorMsg.c_str(), false);
  }
}

void setup() {
  Serial.begin(115200);

  setup_wifi();
  voneClient.setup();
  voneClient.registerActuatorCallback(triggerActuator_callback);

  //sensor
  pinMode(InfraredPin, INPUT);

  //actuator
  Myservo.setPeriodHertz(50);
  Myservo.attach(servoPin, 500, 2400);
  Myservo.write(currentAngle);   // start in CLOSE position
}

void loop() {

  if (!voneClient.connected()) {
    voneClient.reconnect();
    voneClient.publishDeviceStatusEvent(InfraredSensor, true);
    voneClient.publishDeviceStatusEvent(ServoMotor, true);
  }
  voneClient.loop();

  checkInfraredTrigger();   // IR detects movement -> next servo phase
  updateServo();            // smooth movement toward targetAngle

  unsigned long cur = millis();
  if (cur - lastMsgTime > INTERVAL) {
    lastMsgTime = cur;

    //Publish telemetry data
    int InfraredVal = !digitalRead(InfraredPin);
    voneClient.publishTelemetryData(InfraredSensor, "Obstacle", InfraredVal);
  }
}