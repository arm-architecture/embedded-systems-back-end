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
static constexpr char WIFI_SSID[] = "NOC";
static constexpr char WIFI_PASS[] = "123456789Xx";

// MQ-2 Gas Sensor (via 10k/10k Voltage Divider)
#define MQ2_ANALOG_PIN 32

// 10 seconds in microseconds
#define GAS_REPORT_INTERVAL_US 10000000ULL

// 1.25 V at the ESP32 pin corresponds to approximately 2.50 V before division.
#define GAS_ALERT_THRESHOLD_V 1.25f

// L298N Motor Driver Pins
// Motor A drives the left track; motor B drives the right track.
#define MOTOR_A_IN1 14
#define MOTOR_A_IN2 13
// GPIO12 is the MTDI boot strap; keep it LOW at reset with an external pull-down.
#define MOTOR_B_IN3 12
// GPIO15 is also a strapping pin; keep the driver input high-impedance at reset.
#define MOTOR_B_IN4 15
// Invert a motor channel when needed to make both tracks move forward together.
static constexpr bool MOTOR_A_REVERSED = false;
static constexpr bool MOTOR_B_REVERSED = false;
#define MOTOR_EN_PWM 33
// Camera uses timer 0/channel 0. Core 3 maps channel 2 to timer 1 and 4 to timer 2.
#define MOTOR_PWM_CHANNEL 2
#define MOTOR_PWM_FREQ 1000

// 5V 4-wire blower fan PWM control
// GPIO2 is a strapping pin; verify the fan PWM input permits normal boot.
#define FAN_PWM_PIN 2
#define FAN_PWM_CHANNEL 4
#define FAN_PWM_FREQ 25000
#define FAN_DEFAULT_DUTY 255

// Shared PWM configuration
#define PWM_RES 8
#define DEFAULT_SPEED 200 // Motor duty cycle (0 - 255)

// --- Freenove ESP32-WROVER-CAM Pinout (OV2640) ---
#define CAMERA_LEDC_CHANNEL LEDC_CHANNEL_0
#define CAMERA_LEDC_TIMER LEDC_TIMER_0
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