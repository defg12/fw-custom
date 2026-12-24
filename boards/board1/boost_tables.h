#pragma once

#include "pch.h"

static void setDefaultBoostTables() {
    engineConfiguration->isBoostControlEnabled = true;
    engineConfiguration->boostControlPin = Gpio::E2;
    engineConfiguration->boostControlPinMode = OM_DEFAULT;
    engineConfiguration->boostPwmFrequency = 25;
    engineConfiguration->boostType = OPEN_LOOP;
    engineConfiguration->minimumBoostClosedLoopMap = 120;
    engineConfiguration->boostPid.offset = 0;
    engineConfiguration->boostPid.pFactor = 0.5f;
    engineConfiguration->boostPid.iFactor = 0.3f;
    engineConfiguration->boostPid.dFactor = 0.0f;
    engineConfiguration->boostPid.minValue = -15;
    engineConfiguration->boostPid.maxValue = 15;

    static constexpr uint16_t defaultBoostRpms[BOOST_RPM_COUNT] = {
        1500, 2200, 2800, 3400, 4000, 4800, 5600, 6500
    };
    static constexpr uint8_t defaultBoostLoads[BOOST_LOAD_COUNT] = {
        0, 15, 25, 40, 55, 70, 85, 100
    };

    // Conservative N75 duty (%) starting map toward ~1.2 bar
    static constexpr uint8_t defaultBoostOpenLoop[BOOST_LOAD_COUNT][BOOST_RPM_COUNT] = {
        {  0,  0,  0,  0,  0,  0,  0,  0 }, // 0% TPS
        {  0,  0,  0,  0,  0,  0,  0,  0 }, // 15% TPS
        {  0,  0,  0,  0,  0,  0,  0,  0 }, // 25% TPS
        {  0,  0, 10, 10,  8,  5,  0,  0 }, // 40% TPS
        {  0, 15, 30, 28, 25, 22, 18, 15 }, // 55% TPS
        {  0, 30, 48, 46, 44, 40, 36, 30 }, // 70% TPS
        {  0, 40, 60, 58, 55, 52, 48, 42 }, // 85% TPS
        {  0, 45, 68, 65, 62, 60, 56, 50 }  // 100% TPS (WOT)
    };

    // Target MAP (kPa) if switched to CLOSED_LOOP later
    static constexpr uint8_t defaultBoostClosedLoop[BOOST_LOAD_COUNT][BOOST_RPM_COUNT] = {
        { 100, 100, 100, 100, 100, 100, 100, 100 },
        { 100, 100, 100, 100, 100, 100, 100, 100 },
        { 100, 100, 110, 110, 110, 110, 100, 100 },
        { 100, 110, 130, 130, 130, 125, 120, 115 },
        { 100, 125, 155, 155, 155, 150, 145, 140 },
        { 100, 140, 180, 180, 180, 175, 165, 155 },
        { 100, 155, 205, 205, 200, 195, 185, 175 },
        { 100, 165, 220, 220, 220, 215, 205, 195 }
    };

    for (int i = 0; i < BOOST_RPM_COUNT; i++) {
        config->boostRpmBins[i] = defaultBoostRpms[i];
    }
    for (int loadIdx = 0; loadIdx < BOOST_LOAD_COUNT; loadIdx++) {
        config->boostOpenLoopLoadBins[loadIdx] = defaultBoostLoads[loadIdx];
        config->boostClosedLoopLoadBins[loadIdx] = defaultBoostLoads[loadIdx];
        for (int rpmIdx = 0; rpmIdx < BOOST_RPM_COUNT; rpmIdx++) {
            config->boostTableOpenLoop[loadIdx][rpmIdx] = defaultBoostOpenLoop[loadIdx][rpmIdx];
            config->boostTableClosedLoop[loadIdx][rpmIdx] = defaultBoostClosedLoop[loadIdx][rpmIdx];
        }
    }
}
