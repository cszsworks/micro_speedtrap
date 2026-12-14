#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_VL53L0X.h>
#include "SpeedtrapWeb.h"

// =========================================
// Pin configuration
// =========================================

#define SDA_PIN 21
#define SCL_PIN 22

#define XSHUT_1 19
#define XSHUT_2 18

#define ADDRESS_1 0x30
#define ADDRESS_2 0x31

// =========================================
// Measurement configuration
// =========================================

constexpr uint32_t MEASUREMENT_INTERVAL_MS = 40;
constexpr uint32_t PASS_TIMEOUT_US = 3000000;
constexpr uint32_t MAX_SAMPLE_AGE_MS = 200;

// =========================================
// Global objects
// =========================================

Adafruit_VL53L0X sensor1;
Adafruit_VL53L0X sensor2;

SpeedtrapData data;

// =========================================
// Measurement state machine
// =========================================

enum class MeasurementState {
    IDLE,
    WAIT_SENSOR_1,
    WAIT_SENSOR_2,
    WAIT_CLEAR
};

MeasurementState state = MeasurementState::IDLE;

uint32_t firstTriggerTime = 0;

// =========================================
// Sensor state
// =========================================

struct SensorState {
    uint16_t distance = 0;
    float baseline = 0;

    bool detected = false;
    bool previousDetected = false;
    bool valid = false;

    uint32_t lastSampleTime = 0;
    uint32_t triggerTime = 0;
};

SensorState s1;
SensorState s2;

// =========================================
// Sensor initialization
// =========================================

void disableSensor(int pin) {
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
}

void enableSensor(int pin) {
    pinMode(pin, INPUT);
}

uint8_t probeAddress(uint8_t address) {
    Wire.beginTransmission(address);
    uint8_t error = Wire.endTransmission();

    Serial.printf(
        "Address 0x%02X: %s (code %d)\n",
        address,
        error == 0 ? "OK" : "FAIL",
        error
    );

    return error;
}

void fatalError(const char* message) {
    Serial.println(message);

    while (true) {
        delay(1000);
    }
}

void initializeSensors() {
    // Disable both sensors
    disableSensor(XSHUT_1);
    disableSensor(XSHUT_2);

    delay(200);

    // Initialize I2C
    Wire.begin(SDA_PIN, SCL_PIN);
    Wire.setClock(100000);
    Wire.setTimeOut(50);

    // Initialize sensor 1
    Serial.println("\nEnabling sensor 1...");

    enableSensor(XSHUT_1);
    delay(200);

    if (probeAddress(0x29) != 0) {
        fatalError("Sensor 1 not responding!");
    }

    if (!sensor1.begin(ADDRESS_1)) {
        fatalError("Sensor 1 initialization failed!");
    }

    if (probeAddress(ADDRESS_1) != 0) {
        fatalError("Sensor 1 address verification failed!");
    }

    // Initialize sensor 2
    Serial.println("\nEnabling sensor 2...");

    enableSensor(XSHUT_2);
    delay(200);

    if (probeAddress(0x29) != 0) {
        fatalError("Sensor 2 not responding!");
    }

    if (!sensor2.begin(ADDRESS_2)) {
        fatalError("Sensor 2 initialization failed!");
    }

    // Verify both sensors
    Serial.println("\nFinal verification:");

    uint8_t result1 = probeAddress(ADDRESS_1);
    uint8_t result2 = probeAddress(ADDRESS_2);

    if (result1 != 0 || result2 != 0) {
        fatalError("Final verification failed!");
    }

    Serial.println("\nBoth sensors initialized!");
}

// =========================================
// Automatic calibration
// =========================================

float calibrateSensor(Adafruit_VL53L0X& sensor) {
    constexpr int REQUIRED_SAMPLES = 30;
    constexpr int MAX_ATTEMPTS = 90;

    uint32_t sum = 0;
    int validSamples = 0;

    for (int i = 0; i < MAX_ATTEMPTS; i++) {
        VL53L0X_RangingMeasurementData_t measurement = {};

        auto error = sensor.rangingTest(
            &measurement,
            false
        );

        if (error == 0 &&
            measurement.RangeStatus == 0) {

            sum += measurement.RangeMilliMeter;
            validSamples++;
        }

        if (validSamples >= REQUIRED_SAMPLES) {
            break;
        }

        delay(5);
    }

    if (validSamples < REQUIRED_SAMPLES) {
        fatalError("Sensor calibration failed!");
    }

    return static_cast<float>(sum) / validSamples;
}

void calibrateSensors() {
    Serial.println("\nCalibrating sensors...");
    Serial.println("Keep both sensors unobstructed!");

    delay(1000);

    s1.baseline = calibrateSensor(sensor1);
    s2.baseline = calibrateSensor(sensor2);

    data.baseline1 = s1.baseline;
    data.baseline2 = s2.baseline;

    Serial.printf(
        "Baseline 1: %.2f mm\n",
        s1.baseline
    );

    Serial.printf(
        "Baseline 2: %.2f mm\n",
        s2.baseline
    );

    Serial.println("Calibration complete!");
}

// =========================================
// Continuous sensor measurement
// =========================================

void updateSensor(
    Adafruit_VL53L0X& sensor,
    SensorState& current
) {
    // Do not block while waiting for a measurement
    if (!sensor.isRangeComplete()) {
        return;
    }

    uint32_t sampleTime = micros();

    uint16_t distance = sensor.readRange();
    uint8_t status = sensor.readRangeStatus();

    // Ignore isolated invalid readings and retain the last valid sample.
    if (status != 0) {
        Serial.printf(
            "Sensor %d invalid: status=%u, distance=%u mm\n",
            (&sensor == &sensor1) ? 1 : 2,
            static_cast<unsigned>(status),
            static_cast<unsigned>(distance)
        );
        return;
    }

    current.valid = true;

    current.distance = distance;
    current.lastSampleTime = millis();

    // Difference from the calibrated empty distance
    float difference =
        current.baseline - current.distance;

    // Hysteresis prevents rapid state switching
    float releaseThreshold =
        data.detectionThresholdMm * 0.5f;

    // Object enters detection zone
    if (!current.detected &&
        difference >= data.detectionThresholdMm) {

        current.detected = true;
        current.triggerTime = sampleTime;
    }

    // Object leaves detection zone
    else if (current.detected &&
             difference <= releaseThreshold) {

        current.detected = false;
    }
}

bool sensorHealthy(const SensorState& sensor) {
    return sensor.valid &&
        (millis() - sensor.lastSampleTime
         <= MAX_SAMPLE_AGE_MS);
}

// =========================================
// Speed calculation
// =========================================

void registerPass(
    uint32_t secondTriggerTime,
    const char* direction
) {
    uint32_t elapsedUs =
        secondTriggerTime - firstTriggerTime;

    // Reject invalid or expired measurements
    if (elapsedUs == 0 ||
        elapsedUs > PASS_TIMEOUT_US) {

        state = MeasurementState::WAIT_CLEAR;
        return;
    }

    // Convert microseconds to milliseconds
    float elapsedMs = elapsedUs / 1000.0f;

    // mm/ms is equivalent to m/s
    // Multiply by 3.6 to obtain km/h
    float speedKmh =
        (data.sensorDistanceMm / elapsedMs) * 3.6f;

    // Store measurement results
    data.lastSpeedKmh = speedKmh;
    data.lastElapsedMs = elapsedMs;
    data.passCount++;
    data.direction = direction;

    // Print measurement to Serial Monitor
    Serial.printf(
        "PASS #%lu | %s | %.2f ms | %.2f km/h\n",
        static_cast<unsigned long>(data.passCount),
        direction,
        elapsedMs,
        speedKmh
    );

    // Prevent duplicate measurements
    state = MeasurementState::WAIT_CLEAR;
}

// =========================================
// Measurement state machine
// =========================================

void processMeasurement() {
    // Detect rising edges
    bool rising1 =
        s1.detected && !s1.previousDetected;

    bool rising2 =
        s2.detected && !s2.previousDetected;

    // Store previous states
    s1.previousDetected = s1.detected;
    s2.previousDetected = s2.detected;

    // Abort measurement if a sensor is unhealthy
    if (!sensorHealthy(s1) ||
        !sensorHealthy(s2)) {

        state = MeasurementState::WAIT_CLEAR;
        return;
    }

    switch (state) {

        // ---------------------------------
        // Waiting for the first sensor
        // ---------------------------------

        case MeasurementState::IDLE:

            // Simultaneous detection is ambiguous
            if (rising1 && rising2) {
                state = MeasurementState::WAIT_CLEAR;
            }

            // Sensor 1 triggered first
            else if (rising1) {
                firstTriggerTime = s1.triggerTime;
                state = MeasurementState::WAIT_SENSOR_2;

                Serial.println("Sensor 1 triggered");
            }

            // Sensor 2 triggered first
            else if (rising2) {
                firstTriggerTime = s2.triggerTime;
                state = MeasurementState::WAIT_SENSOR_1;

                Serial.println("Sensor 2 triggered");
            }

            break;

        // ---------------------------------
        // Sensor 1 -> Sensor 2
        // ---------------------------------

        case MeasurementState::WAIT_SENSOR_2:

            if (rising2) {
                registerPass(
                    s2.triggerTime,
                    "1 -> 2"
                );
            }

            else if (
                micros() - firstTriggerTime >
                PASS_TIMEOUT_US
            ) {
                Serial.println("Measurement timeout");
                state = MeasurementState::WAIT_CLEAR;
            }

            break;

        // ---------------------------------
        // Sensor 2 -> Sensor 1
        // ---------------------------------

        case MeasurementState::WAIT_SENSOR_1:

            if (rising1) {
                registerPass(
                    s1.triggerTime,
                    "2 -> 1"
                );
            }

            else if (
                micros() - firstTriggerTime >
                PASS_TIMEOUT_US
            ) {
                Serial.println("Measurement timeout");
                state = MeasurementState::WAIT_CLEAR;
            }

            break;

        // ---------------------------------
        // Wait until both sensors are clear
        // ---------------------------------

        case MeasurementState::WAIT_CLEAR:

            if (!s1.detected && !s2.detected) {
                state = MeasurementState::IDLE;
            }

            break;
    }
}

// =========================================
// Update data for the HTTP server
// =========================================

void updateWebData() {
    data.distance1 = s1.distance;
    data.distance2 = s2.distance;

    data.detected1 = s1.detected;
    data.detected2 = s2.detected;

    data.valid1 = sensorHealthy(s1);
    data.valid2 = sensorHealthy(s2);

    data.measurementPending =
        state == MeasurementState::WAIT_SENSOR_1 ||
        state == MeasurementState::WAIT_SENSOR_2;
}

// =========================================
// Arduino setup
// =========================================

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println("\n========================");
    Serial.println("Micro Speedtrap");
    Serial.println("========================");

    // Initialize both distance sensors
    initializeSensors();

    // Measure the empty distance below each sensor
    calibrateSensors();

    // Configure faster measurements
    if (!sensor1.setMeasurementTimingBudgetMicroSeconds(33000) ||
        !sensor2.setMeasurementTimingBudgetMicroSeconds(33000)) {

        fatalError("Unable to set measurement timing budget!");
    }

    // Start independent continuous measurements
    sensor1.startRangeContinuous(MEASUREMENT_INTERVAL_MS);
    // ide kell 1 delay, hogy a második szenzor ne zavarja az elsőt, mert mindkettő ugyanazon az I2C címen van kezdetben, és a második szenzor bekapcsolása előtt az elsőnek el kell kezdenie a mérést.
    delay(20);

    sensor2.startRangeContinuous(MEASUREMENT_INTERVAL_MS);

    // Wait until both sensors are clear before measuring
    state = MeasurementState::WAIT_CLEAR;

    // Initialize WiFi and HTTP server
    setupWebServer(data);

    Serial.println("\nMicro Speedtrap ready!");
}

// =========================================
// Arduino main loop
// =========================================

void loop() {
    // Read both sensors without blocking
    updateSensor(sensor1, s1);
    updateSensor(sensor2, s2);

    // Process object detection and speed measurement
    processMeasurement();

    // Update shared web server data
    updateWebData();

    // Process incoming HTTP requests
    handleWebServer();

    // Allow background ESP32 tasks to execute
    delay(1);
}
