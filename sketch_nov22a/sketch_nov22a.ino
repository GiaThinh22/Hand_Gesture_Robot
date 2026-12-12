#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>

// WIFI SETTINGS
const char* ssid = "Flathead";
const char* password = "10000eddies";

WebServer server(80);
WebSocketsServer webSocket(81);

// Front-left
#define FL_PWM 4
#define FL_IN1 5
#define FL_IN2 6

// Front-right
#define FR_PWM 7
#define FR_IN1 15
#define FR_IN2 16

// Rear-left
#define RL_PWM 17
#define RL_IN1 18
#define RL_IN2 8

// Rear-right
#define RR_PWM 9
#define RR_IN1 10
#define RR_IN2 11

#define STBY 12

// MOTOR SPEEDS
#define FRONT_SPEED 32
#define REAR_SPEED 38

const bool FL_REVERSE = false;
const bool FR_REVERSE = false;
const bool RL_REVERSE = false;
const bool RR_REVERSE = false;

// SAFETY SETTINGS
unsigned long lastCommandAt = 0;
const unsigned long SAFETY_TIMEOUT = 350;

bool safetyStopped = true;
char activeCommand = 'F';

// MOTOR CONTROL FUNCTIONS
void setMotor(int in1, int in2, int pwmPin,
              int speed, bool forward, bool reverseMotor) {

  if (reverseMotor) {
    forward = !forward;
  }

  digitalWrite(in1, forward ? HIGH : LOW);
  digitalWrite(in2, forward ? LOW : HIGH);

  ledcWrite(pwmPin, speed);
}

void drive(bool leftForward, bool rightForward) {

  digitalWrite(STBY, HIGH);

  setMotor(FL_IN1, FL_IN2, FL_PWM,
           FRONT_SPEED, leftForward, FL_REVERSE);

  setMotor(RL_IN1, RL_IN2, RL_PWM,
           REAR_SPEED, leftForward, RL_REVERSE);

  setMotor(FR_IN1, FR_IN2, FR_PWM,
           FRONT_SPEED, rightForward, FR_REVERSE);

  setMotor(RR_IN1, RR_IN2, RR_PWM,
           REAR_SPEED, rightForward, RR_REVERSE);
}

void driveFour(bool fl, bool fr, bool rl, bool rr) {

  digitalWrite(STBY, HIGH);

  setMotor(FL_IN1, FL_IN2, FL_PWM,
           FRONT_SPEED, fl, FL_REVERSE);

  setMotor(FR_IN1, FR_IN2, FR_PWM,
           FRONT_SPEED, fr, FR_REVERSE);

  setMotor(RL_IN1, RL_IN2, RL_PWM,
           REAR_SPEED, rl, RL_REVERSE);

  setMotor(RR_IN1, RR_IN2, RR_PWM,
           REAR_SPEED, rr, RR_REVERSE);
}

// MOVEMENT FUNCTIONS
void spinL() {
  drive(true, true);
  Serial.println("Forward");
}

void spinR() {
  drive(false, false);
  Serial.println("Backward");
}

void forward() {
  drive(false, true);
  Serial.println("Spinning anticlockwise");
}

void backward() {
  drive(true, false);
  Serial.println("Spinning clockwise");
}

void strafeLeft() {
  driveFour(false, false, true, true);
  Serial.println("Strafing left");
}

void strafeRight() {
  driveFour(true, true, false, false);
  Serial.println("Strafing right");
}

// STOP ROBOT
void stopRobot() {

  ledcWrite(FL_PWM, 0);
  ledcWrite(FR_PWM, 0);
  ledcWrite(RL_PWM, 0);
  ledcWrite(RR_PWM, 0);

  digitalWrite(FL_IN1, LOW);
  digitalWrite(FL_IN2, LOW);

  digitalWrite(FR_IN1, LOW);
  digitalWrite(FR_IN2, LOW);

  digitalWrite(RL_IN1, LOW);
  digitalWrite(RL_IN2, LOW);

  digitalWrite(RR_IN1, LOW);
  digitalWrite(RR_IN2, LOW);

  digitalWrite(STBY, LOW);

  Serial.println("Stopped");
}

// WEBSOCKET COMMAND HANDLER
void handleWebSocketEvent(uint8_t client,
                          WStype_t type,
                          uint8_t * payload,
                          size_t length) {

  if (type == WStype_CONNECTED) {

    stopRobot();

    activeCommand = 'F';
    lastCommandAt = 0;
    safetyStopped = true;

    Serial.println("Remote connected");
    return;
  }

  if (type == WStype_DISCONNECTED) {

    stopRobot();

    activeCommand = 'F';
    lastCommandAt = 0;
    safetyStopped = true;

    Serial.println("Remote disconnected");
    return;
  }

  if (type != WStype_TEXT || length != 1) {
    return;
  }

  char c = (char)payload[0];

  // Stop command
  if (c == 'F') {

    lastCommandAt = millis();

    if (activeCommand != 'F' || !safetyStopped) {
      stopRobot();
    }

    activeCommand = 'F';
    safetyStopped = true;

    return;
  }

  // Reject unknown commands
  if (c != 'W' && c != 'S' && c != 'Q' &&
      c != 'E' && c != 'A' && c != 'D') {

    stopRobot();

    activeCommand = 'F';
    safetyStopped = true;

    return;
  }

  // Update heartbeat time
  lastCommandAt = millis();

  // Ignore repeated heartbeat movement commands
  if (c == activeCommand && !safetyStopped) {
    return;
  }

  activeCommand = c;
  safetyStopped = false;

  // Execute movement
  switch (c) {

    case 'W':
      forward();
      break;

    case 'S':
      backward();
      break;

    case 'Q':
      spinL();
      break;

    case 'E':
      spinR();
      break;

    case 'A':
      strafeLeft();
      break;

    case 'D':
      strafeRight();
      break;
  }
}

// AUTOMATIC SAFETY STOP
void checkSafetyStop() {

  if (!safetyStopped &&
      lastCommandAt != 0 &&
      millis() - lastCommandAt > SAFETY_TIMEOUT) {

    stopRobot();

    activeCommand = 'F';
    safetyStopped = true;
    lastCommandAt = 0;

    Serial.println("SAFETY STOP: Connection lost");
  }
}

// SETUP
void setup() {

  Serial.begin(115200);

  // Motor output pins
  pinMode(FL_IN1, OUTPUT);
  pinMode(FL_IN2, OUTPUT);

  pinMode(FR_IN1, OUTPUT);
  pinMode(FR_IN2, OUTPUT);

  pinMode(RL_IN1, OUTPUT);
  pinMode(RL_IN2, OUTPUT);

  pinMode(RR_IN1, OUTPUT);
  pinMode(RR_IN2, OUTPUT);

  pinMode(STBY, OUTPUT);

  // PWM setup
  ledcAttach(FL_PWM, 1000, 8);
  ledcAttach(FR_PWM, 1000, 8);
  ledcAttach(RL_PWM, 1000, 8);
  ledcAttach(RR_PWM, 1000, 8);

  stopRobot();

  // Connect to laptop hotspot
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  Serial.println();
  Serial.println("Connecting to laptop hotspot...");

  unsigned long startTime = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - startTime < 20000) {

    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println();
    Serial.println("WiFi connected!");

    Serial.print("Robot IP address: ");
    Serial.println(WiFi.localIP());

    server.begin();

    // Start WebSocket server
    webSocket.begin();
    webSocket.onEvent(handleWebSocketEvent);

    Serial.println("Ready!");
  }

  else {

    Serial.println();
    Serial.println("WiFi connection failed!");
    Serial.println("Check hotspot and password.");
  }
}

// MAIN LOOP
void loop() {

  server.handleClient();

  webSocket.loop();

  checkSafetyStop();
}
