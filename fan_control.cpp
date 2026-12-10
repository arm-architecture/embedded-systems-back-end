/**
 * @file fan_control.cpp
 * @brief Controls the blower fan using an independent 25 kHz LEDC channel.
 */

#include "fan_control.h"
#include "config.h"

static bool fanPwmReady = false;

bool initFanControl()
{
  pinMode(FAN_PWM_PIN, OUTPUT);
  digitalWrite(FAN_PWM_PIN, LOW);

  if (!ledcAttachChannel(FAN_PWM_PIN, FAN_PWM_FREQ, PWM_RES,
                         FAN_PWM_CHANNEL))
  {
    return false;
  }

  fanPwmReady = true;
  uint8_t appliedDuty = 0;
  if (!setFanDuty(FAN_DEFAULT_DUTY, appliedDuty))
  {
    fanPwmReady = false;
    ledcDetach(FAN_PWM_PIN);
    digitalWrite(FAN_PWM_PIN, LOW);
    return false;
  }

  return true;
}

bool setFanDuty(uint8_t requestedDuty, uint8_t &appliedDuty)
{
  if (!fanPwmReady)
  {
    return false;
  }

  if (requestedDuty == 0)
  {
    appliedDuty = 0;
  }
  else if (requestedDuty < FAN_MIN_DUTY)
  {
    appliedDuty = FAN_MIN_DUTY;
  }
  else
  {
    appliedDuty = requestedDuty;
  }

  return ledcWrite(FAN_PWM_PIN, appliedDuty);
}
