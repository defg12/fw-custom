#pragma once
#include "pch.h"

// X-Axis: Engine Speed (RPM)
static constexpr uint16_t DEFAULT_BOOST_RPMS[BOOST_RPM_COUNT] = {
    1500, 2200, 3000, 3800, 4600, 5400, 6200, 7000
};

// Y-Axis: Throttle Position (%)
static constexpr uint8_t DEFAULT_BOOST_LOADS[BOOST_LOAD_COUNT] = {
    0, 15, 30, 45, 60, 75, 90, 100
};

// Open-Loop Base Duty Cycle Table (Units: 0 - 100% Solenoid Duty)
static constexpr uint8_t DEFAULT_BOOST_OPEN_LOOP[BOOST_LOAD_COUNT][BOOST_RPM_COUNT] = {
    // 1500, 2200, 3000, 3800, 4600, 5400, 6200, 7000 RPM
    {   0,    0,    0,    0,    0,    0,    0,    0 }, // 0% TPS
    {   0,    0,    0,    0,    0,    0,    0,    0 }, // 15% TPS
    {   0,    0,   10,   10,   10,   10,   10,   10 }, // 30% TPS
    {   0,   15,   20,   20,   20,   20,   20,   20 }, // 45% TPS
    {   0,   20,   30,   30,   30,   30,   30,   30 }, // 60% TPS
    {   0,   25,   35,   35,   35,   35,   35,   35 }, // 75% TPS
    {   0,   30,   40,   45,   45,   45,   45,   45 }, // 90% TPS
    {   0,   35,   45,   50,   50,   50,   50,   50 }, // 100% TPS
};

// Closed-Loop Target Boost Table (Units: kPa Absolute Pressure; 100 kPa = 0 bar)
static constexpr float DEFAULT_BOOST_CLOSED_LOOP[BOOST_LOAD_COUNT][BOOST_RPM_COUNT] = {
    // 1500, 2200, 3000, 3800, 4600, 5400, 6200, 7000 RPM
    { 100,  100,  100,  100,  100,  100,  100,  100 }, // 0% TPS (Atmospheric)
    { 100,  100,  100,  100,  100,  100,  100,  100 }, // 15% TPS
    { 100,  110,  115,  115,  115,  115,  115,  115 }, // 30% TPS (~0.15 bar)
    { 100,  120,  130,  130,  130,  130,  130,  130 }, // 45% TPS (~0.30 bar)
    { 100,  130,  145,  145,  145,  145,  145,  145 }, // 60% TPS (~0.45 bar)
    { 100,  140,  160,  160,  160,  160,  160,  160 }, // 75% TPS (~0.60 bar)
    { 100,  150,  170,  170,  170,  170,  170,  170 }, // 90% TPS (~0.70 bar)
    { 100,  150,  180,  180,  180,  180,  180,  180 }, // 100% TPS (~0.80 bar)
};
