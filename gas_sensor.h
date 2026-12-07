/**
 * @file gas_sensor.h
 * @brief MQ-2 reading type and sensor functions used by the firmware.
 */

#ifndef GAS_SENSOR_H
#define GAS_SENSOR_H

#include <Arduino.h>

/** Values calculated from one averaged MQ-2 sensor measurement. */
struct GasReading
{
  /** Average 12-bit ADC reading, from 0 through 4095. */
  int rawAdc;
  /** Voltage at the ESP32 ADC pin after the voltage divider. */
  float dividedVoltage;
  /** Estimated sensor output voltage before the voltage divider. */
  float estimatedSensorVoltage;
  /** True when the divided voltage reaches the configured alert threshold. */
  bool alert;
};

/** Configures the ADC and starts the periodic gas-report timer. */
void initGasSensor();

/** Returns true after the timer requests a gas report. */
bool isGasReportDue();

/** Clears the pending gas-report flag after it has been handled. */
void clearGasReportFlag();

/** Samples the sensor and returns averaged, converted data. */
GasReading readGasSensor();

#endif