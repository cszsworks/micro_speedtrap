#include <unity.h>

// Atnevezzuk a program indito es futo reszet, hogy ne zavarjanak be.
#define setup firmwareSetup
#define loop firmwareLoop
#include "../../src/main.cpp"
#undef setup
#undef loop

// A webes reszt most nem kell elinditani
void setupWebServer(SpeedtrapData&) {}
void handleWebServer() {}

// Tiszta allapotot adunk a kovetkezo probanak
static void resetTestState() {
    state = MeasurementState::IDLE;
    s1 = SensorState{};
    s2 = SensorState{};
    s1.valid = true;
    s2.valid = true;
    s1.lastSampleTime = millis();
    s2.lastSampleTime = millis();
    data.passCount = 0;
    data.lastSpeedKmh = 0;
    data.direction = "-";
}

// Ugy teszunk, mintha a szenzor most latna egy targyat.
static void triggerSensor(SensorState& sensor, uint32_t triggerTime) {
    sensor.detected = true;
    sensor.triggerTime = triggerTime;
    sensor.lastSampleTime = millis();
}

// Ellenorizzuk az 1-esrol 2-esre torteno atmenetet.
void testForwardPass() {
    resetTestState();

    triggerSensor(s1, 100000);
    processMeasurement();
    triggerSensor(s2, 200000);
    processMeasurement();

    TEST_ASSERT_EQUAL_STRING("1 -> 2", data.direction.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, data.passCount);
    TEST_ASSERT_TRUE(data.lastSpeedKmh > 0);
}

// Ellenorizzuk a 2-esrol 1-esre torteno atmenetet.
void testReversePass() {
    resetTestState();

    triggerSensor(s2, 100000);
    processMeasurement();
    triggerSensor(s1, 200000);
    processMeasurement();

    TEST_ASSERT_EQUAL_STRING("2 -> 1", data.direction.c_str());
    TEST_ASSERT_EQUAL_UINT32(1, data.passCount);
    TEST_ASSERT_TRUE(data.lastSpeedKmh > 0);
}

// Elinditjuk a ket probat.
void setup() {
    Serial.begin(115200);
    UNITY_BEGIN();
    RUN_TEST(testForwardPass);
    RUN_TEST(testReversePass);
    UNITY_END();
}

void loop() {
    delay(1000);
}
