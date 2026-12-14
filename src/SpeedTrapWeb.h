
#pragma once

#include <Arduino.h>

struct SpeedtrapData {

    // Configuration
    float sensorDistanceMm = 100.0f;
    float detectionThresholdMm = 15.0f;

    // Sensor readings
    uint16_t distance1 = 0;
    uint16_t distance2 = 0;

    float baseline1 = 0;
    float baseline2 = 0;

    bool detected1 = false;
    bool detected2 = false;

    bool valid1 = false;
    bool valid2 = false;

    // Measurement results
    float lastSpeedKmh = 0;
    float lastElapsedMs = 0;

    uint32_t passCount = 0;

    bool measurementPending = false;

    String direction = "-";
};

void setupWebServer(SpeedtrapData& data);
void handleWebServer();
