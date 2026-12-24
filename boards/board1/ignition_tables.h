#pragma once

#include "pch.h"

static void setDefaultIgnitionTables() {
    static const uint16_t defaultIgnRpms[IGN_RPM_COUNT] = {
        700, 950, 1200, 1500, 1800, 2200, 2600, 3000,
        3400, 3800, 4200, 4600, 5000, 5600, 6200, 6800
    };
    static const uint16_t defaultIgnLoads[IGN_LOAD_COUNT] = {
        25, 30, 40, 50, 60, 70, 85, 100,
        115, 130, 150, 175, 200, 220, 235
    };

    // Conservative 98 RON timing (deg BTDC) for 9.5:1 CR 1.8T 20V head up to 1.2 bar
    static const float defaultIgn[IGN_LOAD_COUNT][IGN_RPM_COUNT] = {
        { 14.0f, 16.0f, 20.0f, 24.0f, 28.0f, 32.0f, 34.0f, 36.0f, 37.0f, 38.0f, 38.0f, 38.0f, 38.0f, 38.0f, 38.0f, 38.0f }, // 25 kPa
        { 12.0f, 14.0f, 18.0f, 22.0f, 26.0f, 30.0f, 33.0f, 35.0f, 36.0f, 37.0f, 37.0f, 37.0f, 37.0f, 37.0f, 37.0f, 37.0f }, // 30 kPa (Idle)
        { 11.0f, 13.0f, 17.0f, 21.0f, 25.0f, 29.0f, 32.0f, 34.0f, 35.0f, 36.0f, 36.0f, 36.0f, 36.0f, 36.0f, 36.0f, 36.0f }, // 40 kPa
        { 10.0f, 12.0f, 16.0f, 20.0f, 24.0f, 28.0f, 31.0f, 33.0f, 34.0f, 35.0f, 35.0f, 35.0f, 35.0f, 35.0f, 35.0f, 35.0f }, // 50 kPa
        {  9.0f, 11.0f, 15.0f, 19.0f, 23.0f, 27.0f, 29.0f, 31.0f, 32.0f, 33.0f, 34.0f, 34.0f, 34.0f, 34.0f, 34.0f, 34.0f }, // 60 kPa
        {  8.0f, 10.0f, 14.0f, 17.0f, 21.0f, 25.0f, 27.0f, 29.0f, 30.0f, 31.0f, 32.0f, 32.0f, 32.0f, 32.0f, 32.0f, 32.0f }, // 70 kPa
        {  7.0f,  9.0f, 12.0f, 15.0f, 19.0f, 22.0f, 25.0f, 27.0f, 28.0f, 29.0f, 30.0f, 30.0f, 30.0f, 30.0f, 30.0f, 30.0f }, // 85 kPa
        {  6.0f,  8.0f, 10.0f, 13.0f, 16.0f, 19.0f, 22.0f, 24.0f, 25.0f, 26.0f, 27.0f, 27.5f, 28.0f, 28.0f, 28.0f, 28.0f }, // 100 kPa (WOT)
        {  5.0f,  7.0f,  9.0f, 11.5f, 14.0f, 17.0f, 19.5f, 21.5f, 22.5f, 23.5f, 24.5f, 25.0f, 25.5f, 26.0f, 26.0f, 26.0f }, // 115 kPa
        {  4.0f,  6.0f,  8.0f, 10.0f, 12.5f, 15.0f, 17.5f, 19.0f, 20.0f, 21.0f, 22.0f, 23.0f, 23.5f, 24.0f, 24.0f, 24.0f }, // 130 kPa
        {  3.0f,  5.0f,  7.0f,  8.5f, 10.5f, 13.0f, 15.0f, 16.5f, 17.5f, 18.5f, 19.5f, 20.5f, 21.0f, 21.5f, 21.5f, 21.5f }, // 150 kPa
        {  2.0f,  4.0f,  5.5f,  7.0f,  8.5f, 10.5f, 12.5f, 14.0f, 15.0f, 16.0f, 17.0f, 18.0f, 18.5f, 19.0f, 19.0f, 19.0f }, // 175 kPa
        {  1.0f,  3.0f,  4.0f,  5.5f,  7.0f,  8.5f, 10.0f, 11.5f, 12.5f, 13.5f, 14.5f, 15.5f, 16.0f, 16.5f, 16.5f, 16.5f }, // 200 kPa (1.0 bar)
        {  0.0f,  2.0f,  3.0f,  4.0f,  5.5f,  7.0f,  8.5f,  9.5f, 10.5f, 11.5f, 12.5f, 13.5f, 14.0f, 14.5f, 14.5f, 14.5f }, // 220 kPa (1.2 bar)
        {  0.0f,  1.0f,  2.0f,  3.0f,  4.0f,  5.5f,  7.0f,  8.0f,  9.0f, 10.0f, 11.0f, 12.0f, 12.5f, 13.0f, 13.0f, 13.0f }  // 235 kPa
    };

    for (int i = 0; i < IGN_RPM_COUNT; i++) {
        config->ignitionRpmBins[i] = defaultIgnRpms[i];
    }
    for (int loadIdx = 0; loadIdx < IGN_LOAD_COUNT; loadIdx++) {
        config->ignitionLoadBins[loadIdx] = defaultIgnLoads[loadIdx];
        for (int rpmIdx = 0; rpmIdx < IGN_RPM_COUNT; rpmIdx++) {
            config->ignitionTable[loadIdx][rpmIdx] = defaultIgn[loadIdx][rpmIdx];
        }
    }
}
