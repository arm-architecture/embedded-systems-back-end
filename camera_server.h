/**
 * @file camera_server.h
 * @brief Public interface for camera initialization and MJPEG streaming.
 */

#ifndef CAMERA_SERVER_H
#define CAMERA_SERVER_H

#include <Arduino.h>

/** Initializes the configured camera; returns false if initialization fails. */
bool initCamera();

/** Starts the MJPEG stream server on port 81. */
void startCameraStreamServer();

#endif