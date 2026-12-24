#pragma once

#include "pch.h"

static void setDefaultFuelTables() {
   
    static const float defaultBattBins[VBAT_INJECTOR_CURVE_SIZE] = {
        8.0f, 10.0f, 11.0f, 12.0f, 13.0f, 14.0f, 15.0f, 16.0f
    };
    static const float defaultPressBins[2] = {
        200.0f, 400.0f
    };
    static const float defaultBattLagTable[2][VBAT_INJECTOR_CURVE_SIZE] = {
        { 2.70f, 1.92f, 1.60f, 1.37f, 1.20f, 1.09f, 1.00f, 0.92f }, // 200 kPa (2 bar - bottom row in TS)
        { 3.00f, 2.18f, 1.84f, 1.59f, 1.40f, 1.27f, 1.16f, 1.08f }  // 400 kPa (4 bar - top row in TS)
    };

    for (int v = 0; v < VBAT_INJECTOR_CURVE_SIZE; v++) {
        engineConfiguration->injector.battLagCorrBattBins[v] = defaultBattBins[v];
    }
    for (int p = 0; p < 2; p++) {
        engineConfiguration->injector.battLagCorrPressBins[p] = defaultPressBins[p];
        for (int v = 0; v < VBAT_INJECTOR_CURVE_SIZE; v++) {
            engineConfiguration->injector.battLagCorrTable[p][v] = defaultBattLagTable[p][v];
        }
    }
    
    static const uint8_t defaultTpsBins[TPS_TPS_ACCEL_TABLE] = {
        0, 5, 10, 20, 35, 50, 75, 100
    };

    static const float defaultTpsAccel[TPS_TPS_ACCEL_TABLE][TPS_TPS_ACCEL_TABLE] = {
        { 0.0f, 0.4f, 0.9f, 1.5f, 2.1f, 2.6f, 3.1f, 3.5f }, // From 0%
        { 0.0f, 0.0f, 0.5f, 1.1f, 1.7f, 2.2f, 2.7f, 3.1f }, // From 5%
        { 0.0f, 0.0f, 0.0f, 0.6f, 1.2f, 1.7f, 2.2f, 2.6f }, // From 10%
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.7f, 1.2f, 1.7f, 2.1f }, // From 20%
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f, 1.1f, 1.5f }, // From 35%
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f, 1.0f }, // From 50%
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f }, // From 75%
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }  // From 100%
    };

    for (int fromIdx = 0; fromIdx < TPS_TPS_ACCEL_TABLE; fromIdx++) {
        config->tpsTpsAccelFromRpmBins[fromIdx] = defaultTpsBins[fromIdx];
        config->tpsTpsAccelToRpmBins[fromIdx] = defaultTpsBins[fromIdx];
        for (int toIdx = 0; toIdx < TPS_TPS_ACCEL_TABLE; toIdx++) {
            config->tpsTpsAccelTable[fromIdx][toIdx] = defaultTpsAccel[fromIdx][toIdx];
        }
    }

    // 4. Shared 16 RPM bins
    static const uint16_t defaultFuelRpms[FUEL_RPM_COUNT] = {
        700, 950, 1200, 1500, 1800, 2200, 2600, 3000,
        3400, 3800, 4200, 4600, 5000, 5600, 6200, 6800
    };

    for (int i = 0; i < FUEL_RPM_COUNT; i++) {
        config->veRpmBins[i] = defaultFuelRpms[i];
        config->lambdaRpmBins[i] = defaultFuelRpms[i];
    }

    // 5. 15x16 Base VE table (%) for VAG 1.8T 20V (25 kPa -> 235 kPa)
    static const uint16_t defaultVeLoads[FUEL_LOAD_COUNT] = {
        25, 30, 40, 50, 60, 70, 85, 100,
        115, 130, 150, 175, 200, 220, 235
    };

    static const uint8_t defaultVe[FUEL_LOAD_COUNT][FUEL_RPM_COUNT] = {
        { 45, 46, 48, 49, 51, 52, 54, 56, 58, 59, 60, 61, 61, 60, 59, 58 }, // 25 kPa
        { 47, 48, 50, 52, 53, 55, 57, 58, 60, 61, 62, 63, 63, 62, 61, 60 }, // 30 kPa (Idle)
        { 50, 52, 54, 56, 57, 59, 61, 63, 65, 66, 67, 68, 68, 67, 66, 65 }, // 40 kPa
        { 53, 55, 57, 59, 61, 63, 65, 67, 69, 70, 71, 72, 72, 71, 70, 68 }, // 50 kPa
        { 56, 58, 60, 63, 65, 67, 69, 71, 73, 75, 76, 77, 77, 76, 75, 73 }, // 60 kPa
        { 58, 61, 63, 66, 68, 71, 73, 76, 78, 79, 80, 81, 81, 80, 78, 76 }, // 70 kPa
        { 61, 64, 67, 70, 73, 75, 78, 80, 82, 84, 85, 85, 85, 84, 82, 80 }, // 85 kPa
        { 64, 67, 70, 73, 76, 79, 82, 84, 86, 87, 88, 89, 89, 87, 85, 84 }, // 100 kPa (Atm WOT)
        { 66, 69, 72, 75, 78, 81, 84, 86, 88, 90, 91, 91, 91, 90, 88, 86 }, // 115 kPa
        { 67, 70, 74, 77, 80, 83, 86, 88, 90, 92, 93, 93, 93, 92, 90, 88 }, // 130 kPa
        { 69, 72, 75, 78, 81, 84, 87, 89, 92, 93, 94, 95, 95, 93, 91, 90 }, // 150 kPa
        { 70, 73, 76, 79, 82, 85, 88, 90, 93, 94, 95, 96, 96, 94, 92, 91 }, // 175 kPa
        { 71, 74, 77, 80, 83, 86, 89, 91, 94, 95, 96, 97, 97, 95, 93, 92 }, // 200 kPa (1.0 bar)
        { 73, 76, 79, 82, 85, 88, 91, 93, 96, 97, 98, 98, 98, 97, 95, 93 }, // 220 kPa (1.2 bar)
        { 74, 77, 80, 83, 86, 89, 92, 94, 97, 98, 99, 99, 99, 98, 96, 94 }  // 235 kPa
    };

    for (int loadIdx = 0; loadIdx < FUEL_LOAD_COUNT; loadIdx++) {
        config->veLoadBins[loadIdx] = defaultVeLoads[loadIdx];
        for (int rpmIdx = 0; rpmIdx < FUEL_RPM_COUNT; rpmIdx++) {
            config->veTable[loadIdx][rpmIdx] = defaultVe[loadIdx][rpmIdx];
        }
    }

    // 6. 16x16 Target Lambda table
    static constexpr size_t LAMBDA_LOAD_COUNT = efi::size(config->lambdaLoadBins);
    static const uint16_t defaultLambdaLoads[16] = {
        20, 25, 30, 40, 50, 60, 70, 85,
        100, 115, 130, 150, 175, 200, 220, 235
    };

    static const float defaultLambda[16][16] = {
        { 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f }, // 20 kPa (Bottom in TS)
        { 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f }, // 25 kPa
        { 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f }, // 30 kPa
        { 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f }, // 40 kPa
        { 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f }, // 50 kPa
        { 0.952f, 0.952f, 0.952f, 0.952f, 0.952f, 0.952f, 0.952f, 0.952f, 0.952f, 0.952f, 0.952f, 0.952f, 0.952f, 0.952f, 0.952f, 0.952f }, // 60 kPa
        { 0.918f, 0.918f, 0.918f, 0.918f, 0.918f, 0.918f, 0.918f, 0.918f, 0.918f, 0.918f, 0.918f, 0.918f, 0.918f, 0.918f, 0.918f, 0.918f }, // 70 kPa
        { 0.898f, 0.898f, 0.898f, 0.898f, 0.898f, 0.898f, 0.898f, 0.898f, 0.898f, 0.898f, 0.898f, 0.898f, 0.898f, 0.898f, 0.898f, 0.898f }, // 85 kPa
        { 0.891f, 0.891f, 0.891f, 0.891f, 0.891f, 0.891f, 0.891f, 0.891f, 0.891f, 0.891f, 0.891f, 0.891f, 0.891f, 0.891f, 0.891f, 0.891f }, // 100 kPa
        { 0.878f, 0.878f, 0.878f, 0.878f, 0.878f, 0.878f, 0.878f, 0.878f, 0.878f, 0.878f, 0.878f, 0.878f, 0.878f, 0.878f, 0.878f, 0.878f }, // 115 kPa
        { 0.857f, 0.857f, 0.857f, 0.857f, 0.857f, 0.857f, 0.857f, 0.857f, 0.857f, 0.857f, 0.857f, 0.857f, 0.857f, 0.857f, 0.857f, 0.857f }, // 130 kPa
        { 0.837f, 0.837f, 0.837f, 0.837f, 0.837f, 0.837f, 0.837f, 0.837f, 0.837f, 0.837f, 0.837f, 0.837f, 0.837f, 0.837f, 0.837f, 0.837f }, // 150 kPa
        { 0.803f, 0.803f, 0.803f, 0.803f, 0.803f, 0.803f, 0.803f, 0.803f, 0.803f, 0.803f, 0.803f, 0.803f, 0.803f, 0.803f, 0.803f, 0.803f }, // 175 kPa
        { 0.769f, 0.769f, 0.769f, 0.769f, 0.769f, 0.769f, 0.769f, 0.769f, 0.769f, 0.769f, 0.769f, 0.769f, 0.769f, 0.769f, 0.769f, 0.769f }, // 200 kPa
        { 0.748f, 0.748f, 0.748f, 0.748f, 0.748f, 0.748f, 0.748f, 0.748f, 0.748f, 0.748f, 0.748f, 0.748f, 0.748f, 0.748f, 0.748f, 0.748f }, // 220 kPa
        { 0.728f, 0.728f, 0.728f, 0.728f, 0.728f, 0.728f, 0.728f, 0.728f, 0.728f, 0.728f, 0.728f, 0.728f, 0.728f, 0.728f, 0.728f, 0.728f }  // 235 kPa (Top in TS)
    };

    for (size_t loadIdx = 0; loadIdx < LAMBDA_LOAD_COUNT; loadIdx++) {
        config->lambdaLoadBins[loadIdx] = defaultLambdaLoads[loadIdx];
        for (size_t rpmIdx = 0; rpmIdx < efi::size(config->lambdaRpmBins); rpmIdx++) {
            config->lambdaTable[loadIdx][rpmIdx] = defaultLambda[loadIdx][rpmIdx];
        }
    }
}
