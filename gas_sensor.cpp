/**
 * @file gas_sensor.cpp
 * @brief Implements MQ-2 sampling and periodic report scheduling.
 */

#include "gas_sensor.h"
#include "config.h"

static hw_timer_t *gasTimer = NULL;
static volatile bool gasFlag = false;
static portMUX_TYPE gasMux = portMUX_INITIALIZER_UNLOCKED;

// Ultra-fast IRAM interrupt service routine: sets flag every 10 seconds
void IRAM_ATTR onGasTimerISR()
{
  portENTER_CRITICAL_ISR(&gasMux);
  gasFlag = true;
  portEXIT_CRITICAL_ISR(&gasMux);
}

void initGasSensor()
{
  analogReadResolution(12); // 0 - 4095
  analogSetPinAttenuation(MQ2_ANALOG_PIN, ADC_11db);

  // Configure 1 MHz hardware timer (1 tick = 1 microsecond)
  gasTimer = timerBegin(1000000);
  timerAttachInterrupt(gasTimer, &onGasTimerISR);
  timerAlarm(gasTimer, GAS_REPORT_INTERVAL_US, true, 0);
}

bool isGasReportDue()
{
  portENTER_CRITICAL(&gasMux);
  bool due = gasFlag;
  portEXIT_CRITICAL(&gasMux);
  return due;
}

void clearGasReportFlag()
{
  portENTER_CRITICAL(&gasMux);
  gasFlag = false;
  portEXIT_CRITICAL(&gasMux);
}

GasReading readGasSensor()
{
  // Fast 4-sample average without blocking delays
  long sum = 0;
  for (int i = 0; i < 4; i++)
  {
    sum += analogRead(MQ2_ANALOG_PIN);
  }
  
  int avgRaw = constrain((int)(sum / 4), 0, 4095);
  float divV = (avgRaw / 4095.0f) * 3.3f;
  float actualV = divV * 2.0f; // Reconstruct original 0-5V MQ-2 signal

  GasReading data;
  data.rawAdc = avgRaw;
  data.dividedVoltage = divV;
  data.estimatedSensorVoltage = actualV;
  data.alert = (divV >= GAS_ALERT_THRESHOLD_V);
  return data;
}