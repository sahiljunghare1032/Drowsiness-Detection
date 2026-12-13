// DriveGuard peripheral bench test. Serial Monitor: 115200 baud, send t.
#include <Arduino.h>

constexpr uint8_t YELLOW = 15, GREEN = 5, RED = 22, BUZZER = 23;
constexpr uint8_t ALERT_IN1 = 33, ALERT_IN2 = 32;
constexpr uint8_t MOTOR_IN1 = 26, MOTOR_IN2 = 25;

void initOutput(uint8_t pin, uint8_t offLevel) {
  digitalWrite(pin, offLevel);
  pinMode(pin, OUTPUT);
  digitalWrite(pin, offLevel);
}

void pulse(uint8_t pin, uint8_t onLevel, unsigned long duration,
           const char* label) {
  Serial.println(label);
  digitalWrite(pin, onLevel);
  delay(duration);
  digitalWrite(pin, onLevel == HIGH ? LOW : HIGH);
  delay(500);
}

void setup() {
  for (uint8_t pin : {YELLOW, GREEN, RED, BUZZER}) {
    initOutput(pin, HIGH);
  }
  // Second input stays LOW. Pulse the first input to turn on the load.
  for (uint8_t pin : {ALERT_IN2, MOTOR_IN2, ALERT_IN1, MOTOR_IN1}) {
    initOutput(pin, LOW);
  }
  Serial.begin(115200);
  Serial.println("Send t to test the six outputs one at a time.");
}

void loop() {
  if (!Serial.available()) return;
  const int command = Serial.read();
  if (command != 't' && command != 'T') return;

  pulse(YELLOW, LOW, 1000, "1/6 Yellow LED: GPIO15");
  pulse(GREEN, LOW, 1000, "2/6 Green LED: GPIO5");
  pulse(RED, LOW, 1000, "3/6 Red LED: GPIO22");
  pulse(ALERT_IN1, HIGH, 1000, "4/6 L293D alert LED: GPIO33 HIGH, GPIO32 LOW");
  pulse(BUZZER, LOW, 300, "5/6 Buzzer: GPIO23");
  pulse(MOTOR_IN1, HIGH, 600, "6/6 L293D motor: GPIO26 HIGH, GPIO25 LOW");

  while (Serial.available()) Serial.read();
  Serial.println("Test finished. All outputs off. Send t to repeat.");
}

