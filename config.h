/**
 * @file config.h
 * @brief Shared Wi-Fi, sensor, motor, PWM, and camera settings.
 *
 * Pin assignments must match the robot's wiring. Keep Wi-Fi credentials local
 * to the device and do not publish them.
 */

#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// Wi-Fi Credentials
static constexpr char WIFI_SSID[] = "INFINITUM5425_2.4";
static constexpr char WIFI_PASS[] = "9uEEGFKKP4";

// MQ-2 Gas Sensor (via 10k/10k Voltage Divider)
// Uses GPIO 32 (ADC1) so it does not
// collide with camera Y8 on GPIO 34
#define MQ2_PIN 32

// 10 seconds in microseconds
#define GAS_REPORT_INTERVAL_US 10000000ULL

// Divided pin threshold (~2.50V at MQ-2 A0)
#define GAS_ALERT_THRESHOLD_V 1.25f

// L298N Motor Driver Pins
#define MOTOR_L_EN 14
#define MOTOR_L_IN1 12
#define MOTOR_L_IN2 13

#define MOTOR_R_IN3 15
#define MOTOR_R_IN4 2
#define MOTOR_R_EN 33

// --- PWM Configuration ---
#define PWM_FREQ 1000
#define PWM_RES 8         // 8-bit resolution (0 - 255)
#define DEFAULT_SPEED 200 // Default duty cycle (0 - 255)

// --- Freenove ESP32-WROVER-CAM Pinout (OV2640) ---
#define PWDN_GPIO_NUM -1
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 21
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27

#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 19
#define Y4_GPIO_NUM 18
#define Y3_GPIO_NUM 5
#define Y2_GPIO_NUM 4
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

#endif