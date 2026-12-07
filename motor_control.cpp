/**
 * @file motor_control.cpp
 * @brief Implements track direction and speed using the L298N motor driver.
 */

#include "motor_control.h"
#include "config.h"

void initMotors()
{
  pinMode(MOTOR_L_IN1, OUTPUT);
  pinMode(MOTOR_L_IN2, OUTPUT);
  pinMode(MOTOR_R_IN3, OUTPUT);
  pinMode(MOTOR_R_IN4, OUTPUT);

  // ESP32 Arduino Core 3.x LEDC PWM setup
  ledcAttach(MOTOR_L_EN, PWM_FREQ, PWM_RES);
  ledcAttach(MOTOR_R_EN, PWM_FREQ, PWM_RES);

  stopMotors();
}

void moveForward(uint8_t speed)
{
  digitalWrite(MOTOR_L_IN1, HIGH);
  digitalWrite(MOTOR_L_IN2, LOW);
  digitalWrite(MOTOR_R_IN3, HIGH);
  digitalWrite(MOTOR_R_IN4, LOW);
  ledcWrite(MOTOR_L_EN, speed);
  ledcWrite(MOTOR_R_EN, speed);
}

void moveBackward(uint8_t speed)
{
  digitalWrite(MOTOR_L_IN1, LOW);
  digitalWrite(MOTOR_L_IN2, HIGH);
  digitalWrite(MOTOR_R_IN3, LOW);
  digitalWrite(MOTOR_R_IN4, HIGH);
  ledcWrite(MOTOR_L_EN, speed);
  ledcWrite(MOTOR_R_EN, speed);
}

void turnLeft(uint8_t speed)
{
  digitalWrite(MOTOR_L_IN1, LOW);
  digitalWrite(MOTOR_L_IN2, HIGH);
  digitalWrite(MOTOR_R_IN3, HIGH);
  digitalWrite(MOTOR_R_IN4, LOW);
  ledcWrite(MOTOR_L_EN, speed);
  ledcWrite(MOTOR_R_EN, speed);
}

void turnRight(uint8_t speed)
{
  digitalWrite(MOTOR_L_IN1, HIGH);
  digitalWrite(MOTOR_L_IN2, LOW);
  digitalWrite(MOTOR_R_IN3, LOW);
  digitalWrite(MOTOR_R_IN4, HIGH);
  ledcWrite(MOTOR_L_EN, speed);
  ledcWrite(MOTOR_R_EN, speed);
}

void stopMotors()
{
  digitalWrite(MOTOR_L_IN1, LOW);
  digitalWrite(MOTOR_L_IN2, LOW);
  digitalWrite(MOTOR_R_IN3, LOW);
  digitalWrite(MOTOR_R_IN4, LOW);
  ledcWrite(MOTOR_L_EN, 0);
  ledcWrite(MOTOR_R_EN, 0);
}