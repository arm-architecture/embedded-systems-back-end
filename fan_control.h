/**
 * @file fan_control.h
 * @brief PWM speed control for the 4-wire cooling fan.
 */

#ifndef FAN_CONTROL_H
#define FAN_CONTROL_H

#include <Arduino.h>

/** Configures the fan PWM output and starts it at the default duty. */
bool initFanControl();

/** Applies a requested duty, clamping active values to the fan's usable range. */
bool setFanDuty(uint8_t requestedDuty, uint8_t &appliedDuty);

#endif
