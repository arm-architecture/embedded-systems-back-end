/**
 * @file motor_control.cpp
 * @brief Implements track direction and speed using the L298N motor driver.
 */

#include "motor_control.h"
#include "config.h"

static bool motorPwmReady = false;

bool initMotors()
{
  motorPwmReady = false;
  pinMode(MOTOR_A_IN1, OUTPUT);
  pinMode(MOTOR_A_IN2, OUTPUT);
  pinMode(MOTOR_B_IN3, OUTPUT);
  pinMode(MOTOR_B_IN4, OUTPUT);
  pinMode(MOTOR_EN_PWM, OUTPUT);
  digitalWrite(MOTOR_A_IN1, LOW);
  digitalWrite(MOTOR_A_IN2, LOW);
  digitalWrite(MOTOR_B_IN3, LOW);
  digitalWrite(MOTOR_B_IN4, LOW);
  digitalWrite(MOTOR_EN_PWM, LOW);

  if (!ledcAttachChannel(MOTOR_EN_PWM, MOTOR_PWM_FREQ, PWM_RES,
                         MOTOR_PWM_CHANNEL))
  {
    return false;
  }
  motorPwmReady = ledcWrite(MOTOR_EN_PWM, 0);
  return motorPwmReady;
}

bool motorsReady()
{
  return motorPwmReady;
}

void moveForward(uint8_t speed)
{
  if (!motorPwmReady)
    return;
  digitalWrite(MOTOR_A_IN1, HIGH);
  digitalWrite(MOTOR_A_IN2, LOW);
  digitalWrite(MOTOR_B_IN3, HIGH);
  digitalWrite(MOTOR_B_IN4, LOW);
  ledcWrite(MOTOR_EN_PWM, speed);
}

void moveBackward(uint8_t speed)
{
  if (!motorPwmReady)
    return;
  digitalWrite(MOTOR_A_IN1, LOW);
  digitalWrite(MOTOR_A_IN2, HIGH);
  digitalWrite(MOTOR_B_IN3, LOW);
  digitalWrite(MOTOR_B_IN4, HIGH);
  ledcWrite(MOTOR_EN_PWM, speed);
}

void turnLeft(uint8_t speed)
{
  if (!motorPwmReady)
    return;
  digitalWrite(MOTOR_A_IN1, LOW);
  digitalWrite(MOTOR_A_IN2, HIGH);
  digitalWrite(MOTOR_B_IN3, HIGH);
  digitalWrite(MOTOR_B_IN4, LOW);
  ledcWrite(MOTOR_EN_PWM, speed);
}

void turnRight(uint8_t speed)
{
  if (!motorPwmReady)
    return;
  digitalWrite(MOTOR_A_IN1, HIGH);
  digitalWrite(MOTOR_A_IN2, LOW);
  digitalWrite(MOTOR_B_IN3, LOW);
  digitalWrite(MOTOR_B_IN4, HIGH);
  ledcWrite(MOTOR_EN_PWM, speed);
}

void stopMotors()
{
  digitalWrite(MOTOR_A_IN1, LOW);
  digitalWrite(MOTOR_A_IN2, LOW);
  digitalWrite(MOTOR_B_IN3, LOW);
  digitalWrite(MOTOR_B_IN4, LOW);
  if (motorPwmReady)
  {
    ledcWrite(MOTOR_EN_PWM, 0);
  }
  else
  {
    digitalWrite(MOTOR_EN_PWM, LOW);
  }
}