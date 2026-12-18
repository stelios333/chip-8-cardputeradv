#pragma once
#include <Arduino.h>
constexpr int BATTERY_PIN = 10;

inline float getBatteryVoltage() {
    int adcMilliVolts = analogReadMilliVolts(BATTERY_PIN);

    return (adcMilliVolts / 500.0f);
}

inline int getBatteryPercentage() {
    int mv = analogReadMilliVolts(BATTERY_PIN) * 2;

    int percentage = (mv - 3300) * 100 / (float)(4150 - 3300);

    return constrain(percentage, 0, 100);
}