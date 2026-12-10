/**
 * @file motor_control.h
 * @brief Public functions for controlling the robot's left and right tracks.
 */

#ifndef MOTOR_CONTROL_H
#define MOTOR_CONTROL_H

#include <Arduino.h>

/** Configures motor pins and PWM, leaving both tracks stopped. */
bool initMotors();

/** Returns true when the shared motor PWM output initialized successfully. */
bool motorsReady();

/** Drives both tracks forward at the requested PWM duty cycle (0-255). */
void moveForward(uint8_t speed);

/** Drives both tracks backward at the requested PWM duty cycle (0-255). */
void moveBackward(uint8_t speed);

/** Turns left by driving the tracks in opposite directions. */
void turnLeft(uint8_t speed);

/** Turns right by driving the tracks in opposite directions. */
void turnRight(uint8_t speed);

/** Stops both tracks by setting their PWM duty cycles to zero. */
void stopMotors();

#endif