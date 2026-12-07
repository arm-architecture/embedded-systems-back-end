/**
 * @file web_api.h
 * @brief Public interface for the robot control and gas-reading HTTP API.
 */

#ifndef WEB_API_H
#define WEB_API_H

#include "gas_sensor.h"
#include <Arduino.h>

/** Starts the HTTP API server on port 80. */
void startWebApiServer();

/** Saves the most recent gas reading for requests to the gas endpoint. */
void updateLatestGasData(const GasReading &reading);

#endif