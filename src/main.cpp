
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_VL53L0X.h>

#define SDA_PIN 21
#define SCL_PIN 22

#define XSHUT_1 19
#define XSHUT_2 18

#define ADDRESS_1 0x30
#define ADDRESS_2 0x31

Adafruit_VL53L0X sensor1;
Adafruit_VL53L0X sensor2;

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

    Serial.printf("Address 0x%02X: %s (code %d)\n",
                  address,
                  error == 0 ? "OK" : "FAIL",
                  error);

    return error;
}

void setup() {
    Serial.begin(115200);
    delay(1000);

    // Disable both sensors
    disableSensor(XSHUT_1);
    disableSensor(XSHUT_2);

    delay(200);

    Wire.begin(SDA_PIN, SCL_PIN);
    Wire.setClock(100000);
    Wire.setTimeOut(50);

    // Initialize first sensor
    Serial.println("\nEnabling sensor 1...");
    enableSensor(XSHUT_1);
    delay(200);

    if (probeAddress(0x29) != 0) {
        Serial.println("Sensor 1 not responding!");
        while (true) delay(1000);
    }

    if (!sensor1.begin(ADDRESS_1)) {
        Serial.println("Sensor 1 initialization failed!");
        while (true) delay(1000);
    }

    probeAddress(ADDRESS_1);

    // Initialize second sensor
    Serial.println("\nEnabling sensor 2...");
    enableSensor(XSHUT_2);
    delay(200);

    if (probeAddress(0x29) != 0) {
        Serial.println("Sensor 2 not responding!");
        while (true) delay(1000);
    }

    if (!sensor2.begin(ADDRESS_2)) {
        Serial.println("Sensor 2 initialization failed!");
        while (true) delay(1000);
    }

    probeAddress(ADDRESS_2);

    // Verify both sensors
    Serial.println("\nFinal verification:");

    uint8_t result1 = probeAddress(ADDRESS_1);
    uint8_t result2 = probeAddress(ADDRESS_2);

    if (result1 != 0 || result2 != 0) {
        Serial.println("Final verification failed!");
        while (true) delay(1000);
    }

    Serial.println("\nBoth sensors initialized!");
    Serial.println("Starting distance measurements...");
}

void printDistance(Adafruit_VL53L0X &sensor) {
    VL53L0X_RangingMeasurementData_t measurement = {};

    auto error = sensor.rangingTest(&measurement, false);

    if (error == 0 && measurement.RangeStatus == 0) {
        Serial.printf("%4d mm", measurement.RangeMilliMeter);
    } else {
        Serial.printf("Invalid (status %d, error %d)",
                      measurement.RangeStatus, error);
    }
}

void loop() {
    Serial.print("Sensor 1: ");
    printDistance(sensor1);

    Serial.print(" | Sensor 2: ");
    printDistance(sensor2);

    Serial.println();

    delay(100);
}
