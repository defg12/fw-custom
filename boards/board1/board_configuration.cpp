#include "pch.h"
#include "board_overrides.h"
#include "ff.h"
#include "hal.h"
#include "boost_tables.h"
#include "fuel_tables.h"
#include "ignition_tables.h"
//#include "settings.h"

static const char defaultLuaScript[] =
#include "wb_heater.lua"
;

Gpio getCommsLedPin() { return Gpio::Unassigned; }
Gpio getRunningLedPin() { return Gpio::Unassigned; }
Gpio getWarningLedPin() { return Gpio::Unassigned; }
Gpio getErrorLedPin() { return Gpio::Unassigned; }

static uint8_t      g_sdioClkDiv  = 6; // 6 -> 6000 kHz
// #include "sdio_overrides.inc"

static void cmdSetSdDiv(int div) {
    if (div < 0 || div > 255) {
        efiPrintf("Usage: sddiv <0..255> (0=24MHz, 2=12MHz, 6=6MHz, 10=4MHz)");
        return;
    }
    uint32_t clkcr = SDIO->CLKCR;
    uint32_t currentDiv = (clkcr & SDIO_CLKCR_CLKDIV_Msk) >> SDIO_CLKCR_CLKDIV_Pos;
    if (currentDiv >= 100) {
        efiPrintf("SDIO still in 400 kHz init mode - mount card first!");
        return;
    }

    g_sdioClkDiv = (uint8_t)div;
    clkcr &= ~(SDIO_CLKCR_CLKDIV_Msk | SDIO_CLKCR_BYPASS | SDIO_CLKCR_PWRSAV);
    clkcr |= ((uint32_t)g_sdioClkDiv << SDIO_CLKCR_CLKDIV_Pos) | SDIO_CLKCR_CLKEN;
    SDIO->CLKCR = clkcr;

    efiPrintf("SDIO CLKDIV set to %u -> %lu kHz", g_sdioClkDiv, 48000UL / (g_sdioClkDiv + 2));
}

static void cmdSetSdMode(int bits) {
    static SDCConfig manual_cfg = { SDC_MODE_1BIT, 0 };
    if (bits == 1) {
        manual_cfg.bus_width = SDC_MODE_1BIT;
    } else if (bits == 4) {
        manual_cfg.bus_width = SDC_MODE_4BIT;
    } else {
        efiPrintf("Usage: sdbus 1  or  sdbus 4");
        return;
    }

    f_mount(nullptr, "", 0);
    sdcDisconnect(&SDCD1);
    sdcStop(&SDCD1);
    sdcStart(&SDCD1, &manual_cfg);
    if (sdcConnect(&SDCD1) == HAL_SUCCESS) {
        cmdSetSdDiv(g_sdioClkDiv);
        static FATFS fs;
        FRESULT res = f_mount(&fs, "", 1);
        efiPrintf("SD remounted in %d-bit mode, CLKDIV=%u (%lu kHz), f_mount=%d",
                  bits, g_sdioClkDiv, 48000UL / (g_sdioClkDiv + 2), (int)res);
    } else {
        efiPrintf("SD failed to connect in %d-bit mode!", bits);
    }
}

static void debugSdioError(const char* stage, FRESULT fres) {
    sdcflags_t sdcErr = sdcGetAndClearErrors(&SDCD1);
    uint32_t sta = SDIO->STA;
    uint32_t clkcr = SDIO->CLKCR;

    efiPrintf("SDIO DEBUG [%s]: f_res=%d | sdcState=%d | sdcErr=0x%04x | STA=0x%08lx | CLKCR=0x%08lx",
              stage, (int)fres, (int)SDCD1.state, (unsigned int)sdcErr, sta, clkcr);
    efiPrintf("  HW Counters: DCOUNT=%lu bytes left | DMA2_S3_NDTR=%lu words left | DMA2_S3_HISR=0x%02lx",
              SDIO->DCOUNT, DMA2_Stream3->NDTR, (DMA2->HISR >> 16) & 0x3FU);

    if (fres == FR_WRITE_PROTECTED) efiPrintf("  f_res: FR_WRITE_PROTECTED");
    if (sdcErr == SDC_NO_ERROR)     efiPrintf("  sdcErr: NONE");
    if (sdcErr & 0x01)              efiPrintf("  sdcErr: SDC_CMD_CRC_ERROR (0x01)");
    if (sdcErr & 0x02)              efiPrintf("  sdcErr: SDC_DATA_CRC_ERROR (0x02)");
    if (sdcErr & 0x04)              efiPrintf("  sdcErr: SDC_CMD_TIMEOUT (0x04)");
    if (sdcErr & 0x08)              efiPrintf("  sdcErr: SDC_DATA_TIMEOUT (0x08)");
    if (sdcErr & 0x10)              efiPrintf("  sdcErr: SDC_TX_UNDERRUN (0x10)");
    if (sdcErr & 0x20)              efiPrintf("  sdcErr: SDC_RX_OVERRUN (0x20)");
    if (sdcErr & 0x40)              efiPrintf("  sdcErr: SDC_STARTBIT_ERROR (0x40)");
    if (sdcErr & 0x80)              efiPrintf("  sdcErr: SDC_OVERFLOW_ERROR (0x80)");
    if (sdcErr & 0x100)             efiPrintf("  sdcErr: SDC_UNHANDLED_ERROR (0x100)");

    if (sta & SDIO_STA_CCRCFAIL)    efiPrintf("  STA: CCRCFAIL");
    if (sta & SDIO_STA_DCRCFAIL)    efiPrintf("  STA: DCRCFAIL");
    if (sta & SDIO_STA_CTIMEOUT)    efiPrintf("  STA: CTIMEOUT");
    if (sta & SDIO_STA_DTIMEOUT)    efiPrintf("  STA: DTIMEOUT");
    if (sta & SDIO_STA_TXUNDERR)    efiPrintf("  STA: TXUNDERR");
    if (sta & SDIO_STA_RXOVERR)     efiPrintf("  STA: RXOVERR");
    if (sta & SDIO_STA_STBITERR)    efiPrintf("  STA: STBITERR");
}

static void printSdioPins() {
    uint32_t clkcr = SDIO->CLKCR;
    uint32_t clkdiv = (clkcr & SDIO_CLKCR_CLKDIV_Msk) >> SDIO_CLKCR_CLKDIV_Pos;
    bool bypass     = (clkcr & SDIO_CLKCR_BYPASS) != 0;
    uint32_t freqKhz = bypass ? 48000 : (48000 / (clkdiv + 2));
    uint32_t widbus = (clkcr & SDIO_CLKCR_WIDBUS_Msk) >> SDIO_CLKCR_WIDBUS_Pos;
    const char* busMode = (widbus == 0) ? "1-bit" : (widbus == 1) ? "4-bit" : "Other";

    efiPrintf("[NOW] D0=%d D1=%d D2=%d D3=%d CLK=%d CMD=%d | STA=0x%08lx CLKCR=0x%08lx",
              (int)palReadPad(GPIOC, 8), (int)palReadPad(GPIOC, 9), (int)palReadPad(GPIOC, 10),
              (int)palReadPad(GPIOC, 11), (int)palReadPad(GPIOC, 12), (int)palReadPad(GPIOD, 2),
              SDIO->STA, clkcr);
    efiPrintf("SDIO Config: Bus=%s | Clock=%lu kHz (CLKDIV=%lu, BYPASS=%d)",
              busMode, freqKhz, clkdiv, bypass ? 1 : 0);
    efiPrintf("GPIO Regs: GPIOC MODER=0x%08lx PUPDR=0x%08lx | GPIOD MODER=0x%08lx PUPDR=0x%08lx",
              GPIOC->MODER, GPIOC->PUPDR, GPIOD->MODER, GPIOD->PUPDR);
}

static void cmdSdioErr() { debugSdioError("console_check", FR_OK); }

static void cmdSdUnmount() {
    FRESULT res = f_mount(nullptr, "", 0);
    if (res == FR_OK) efiPrintf("SD card FatFs volume unmounted OK.");
    else debugSdioError("f_unmount", res);
}

static void customBoardInitHardware() {
    //palSetPadMode(GPIOA, 4, PAL_MODE_OUTPUT_PUSHPULL | PAL_STM32_OSPEED_HIGHEST);
    //palSetPad(GPIOA, 4);
    
    palSetPadMode(GPIOC, 8,  PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_FLOATING);
    palSetPadMode(GPIOC, 9,  PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_FLOATING);
    palSetPadMode(GPIOC, 10, PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_FLOATING);
    palSetPadMode(GPIOC, 11, PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_FLOATING);
    palSetPadMode(GPIOC, 12, PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_FLOATING);
    palSetPadMode(GPIOD, 2,  PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_FLOATING);
    palSetPadMode(GPIOD, 3,  PAL_MODE_INPUT);

    addConsoleActionI("sddiv", cmdSetSdDiv);
    addConsoleActionI("sdbus", cmdSetSdMode);
    addConsoleAction("sdiopins", printSdioPins);
    addConsoleAction("sdioerr", cmdSdioErr);
    addConsoleAction("sdunmount", cmdSdUnmount);
    chThdSleepMilliseconds(150);
}

static void customBoardConfigOverrides() {
    engineConfiguration->adcVcc = 3.3f;
    engineConfiguration->vbattDividerCoeff = 7.25f;
    engineConfiguration->vbattAdcChannel = EFI_ADC_8; // PB0
    engineConfiguration->clt.config.bias_resistor = 2400;
    engineConfiguration->iat.config.bias_resistor = 2400;
    engineConfiguration->oilTempSensor.config.bias_resistor = 2400;
    engineConfiguration->fuelTempSensor.config.bias_resistor = 2400;
    engineConfiguration->auxTempSensor1.config.bias_resistor = 2400;
    engineConfiguration->auxTempSensor2.config.bias_resistor = 2400;
    
    // Only load compiled wb_heater.lua if the Lua script buffer is currently empty
    //const char* currentScript = getLuaScript();
    //if (currentScript == nullptr || currentScript[0] == '\0') {
    //    setLuaScript(defaultLuaScript);
    //}    
}

static void setDefaultIgnitionPins() {
    for (size_t i = 0; i < efi::size(engineConfiguration->ignitionPins); i++) {
        engineConfiguration->ignitionPins[i] = Gpio::Unassigned;
    }
    engineConfiguration->ignitionPins[0] = Gpio::D12;
    engineConfiguration->ignitionPins[1] = Gpio::D13;
    engineConfiguration->ignitionPins[2] = Gpio::D14;
    engineConfiguration->ignitionPins[3] = Gpio::D15;
}

static void setDefaultInjectorPins() {
    for (size_t i = 0; i < efi::size(engineConfiguration->injectionPins); i++) {
        engineConfiguration->injectionPins[i] = Gpio::Unassigned;
    }
    engineConfiguration->injectionPins[0] = Gpio::E9;
    engineConfiguration->injectionPins[1] = Gpio::E11;
    engineConfiguration->injectionPins[2] = Gpio::E13;
    engineConfiguration->injectionPins[3] = Gpio::E14;
}

static void customBoardDefaultConfiguration() {
    setDefaultIgnitionPins();
    setDefaultInjectorPins();
    setDefaultFuelTables();
    setDefaultIgnitionTables();
    setDefaultBoostTables();
    
    engineConfiguration->useMetricOnInterface = true;
    
    // VAG 1.8T APU Engine Geometry, Firing Order & Sequential Modes
    engineConfiguration->cylindersCount = 4;
    engineConfiguration->displacement = 1.781f;
    engineConfiguration->injector.flow = 330.0f;
    engineConfiguration->firingOrder = FO_1_3_4_2;
    engineConfiguration->injectionMode = IM_SEQUENTIAL;
    engineConfiguration->ignitionMode = IM_INDIVIDUAL_COILS;
    engineConfiguration->fuelReferencePressure = 300.0f;
    engineConfiguration->mapErrorDetectionTooHigh = 250.0f;
    //engineConfiguration->tpsAccelLength = 4;
    engineConfiguration->tpsAccelEnrichmentThreshold = 2.0f;
    
     // Crank (60-2 via MAX9924) & Cam (4-window Bosch Quick Start)
    engineConfiguration->trigger.type = trigger_type_e::TT_TOOTHED_WHEEL_60_2;
    engineConfiguration->triggerInputPins[0] = Gpio::B5;
    engineConfiguration->camInputs[0] = Gpio::B4;
    engineConfiguration->vvtMode[0] = VVT_BOSCH_QUICK_START;
    engineConfiguration->globalTriggerAngleOffset = 78.0f; // Verify with timing light!

    // No Idle Valve (Manual idle via throttle screw + timing stabilization)
    engineConfiguration->idle.solenoidPin = Gpio::Unassigned;
    engineConfiguration->idle.stepperDirectionPin = Gpio::Unassigned;
    engineConfiguration->idle.stepperStepPin = Gpio::Unassigned;
    engineConfiguration->stepperEnablePin = Gpio::Unassigned;
    engineConfiguration->useIdleTimingPidControl = true; // Helps stabilize idle RPM without an IACV
        
    // Fuel Pump
    engineConfiguration->fuelPumpPin = Gpio::E3;
    engineConfiguration->fuelPumpPinMode = OM_DEFAULT;
    engineConfiguration->startUpFuelPumpDuration = 3.0f;

    // Radiator Cooling Fan Relay
    engineConfiguration->fanPin = Gpio::B15; 
    engineConfiguration->fanPinMode = OM_DEFAULT;
    engineConfiguration->fanOnTemperature = 90;
    engineConfiguration->fanOffTemperature = 85;
    engineConfiguration->disableFan1WhenStopped = false; // Keep running briefly after key-off/stall if desired
    
    // Launch activation switch input pin
    engineConfiguration->launchActivatePin = Gpio::E0;
    engineConfiguration->launchActivatePinMode = PI_DEFAULT;
    engineConfiguration->launchControlEnabled = true;
    engineConfiguration->launchRpm = 3500;
    engineConfiguration->launchActivationMode = SWITCH_INPUT_LAUNCH;
    engineConfiguration->launchRpmWindow = 500;
    engineConfiguration->launchSparkCutEnable = true;
    engineConfiguration->launchFuelCutEnable = false;
    engineConfiguration->launchTimingRetard = 10;
    engineConfiguration->launchSmoothRetard = true;

    // O2 Heater
    engineConfiguration->luaOutputPins[0] = Gpio::E6;
    setLuaScript(defaultLuaScript);
    
    // Enable Boost control (1.8T N75)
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
    
    // SPI
    engineConfiguration->is_enabled_spi_1 = false;
    engineConfiguration->spi1mosiPin = Gpio::Unassigned;
    engineConfiguration->spi1misoPin = Gpio::Unassigned;
    engineConfiguration->spi1sckPin  = Gpio::Unassigned;
    engineConfiguration->is_enabled_spi_2 = false;
    engineConfiguration->spi2mosiPin = Gpio::Unassigned;
    engineConfiguration->spi2misoPin = Gpio::Unassigned;
    engineConfiguration->spi2sckPin  = Gpio::Unassigned;
    engineConfiguration->is_enabled_spi_3 = false;
    engineConfiguration->spi3mosiPin = Gpio::Unassigned;
    engineConfiguration->spi3misoPin = Gpio::Unassigned;
    engineConfiguration->spi3sckPin  = Gpio::Unassigned;
    
    // SD Card
    engineConfiguration->isSdCardEnabled = true;
    engineConfiguration->sdCardCsPin = Gpio::Unassigned;
    engineConfiguration->sdCardSpiDevice = SPI_NONE;
    
    // Analog inputs
    engineConfiguration->clt.adcChannel = EFI_ADC_0;
    engineConfiguration->tps1_1AdcChannel = EFI_ADC_1;
    //engineConfiguration->oilPressure.hwChannel = EFI_ADC_2;
    engineConfiguration->map.sensor.hwChannel = EFI_ADC_3;
    //engineConfiguration->auxLinear1.hwChannel = EFI_ADC_9; 
    //engineConfiguration->auxTempSensor1.adcChannel = EFI_ADC_11;
    //engineConfiguration->auxTempSensor2.adcChannel = EFI_ADC_12;
    engineConfiguration->afr.hwChannel = EFI_ADC_14;
    engineConfiguration->iat.adcChannel = EFI_ADC_15;
    engineConfiguration->oilPressure.hwChannel = EFI_ADC_NONE;
    engineConfiguration->tps1_2AdcChannel = EFI_ADC_NONE;
    engineConfiguration->tps2_1AdcChannel = EFI_ADC_NONE;
    engineConfiguration->tps2_2AdcChannel = EFI_ADC_NONE;
    engineConfiguration->throttlePedalPositionAdcChannel = EFI_ADC_NONE;
    engineConfiguration->throttlePedalPositionSecondAdcChannel = EFI_ADC_NONE;
    engineConfiguration->mafAdcChannel = EFI_ADC_NONE;
    engineConfiguration->auxTempSensor1.adcChannel = EFI_ADC_NONE;
    engineConfiguration->auxTempSensor2.adcChannel = EFI_ADC_NONE;
    engineConfiguration->auxLinear1.hwChannel = EFI_ADC_NONE;
    engineConfiguration->auxLinear2.hwChannel = EFI_ADC_NONE;
    engineConfiguration->analogInputDividerCoefficient = (4.7f + 6.8f) / 6.8f;

    // Analog Wideband calibration (0–5V = 10.0–20.0 AFR)
    engineConfiguration->enableAemXSeries = false;
    engineConfiguration->afr.v1 = 0.0f;
    engineConfiguration->afr.value1 = 10.0f;
    engineConfiguration->afr.v2 = 5.0f;
    engineConfiguration->afr.value2 = 20.0f;
    
    // ETB
    for (size_t i = 0; i < efi::size(engineConfiguration->etbIo); i++) {
        engineConfiguration->etbIo[i].directionPin1 = Gpio::Unassigned;
        engineConfiguration->etbIo[i].directionPin2 = Gpio::Unassigned;
        engineConfiguration->etbIo[i].controlPin = Gpio::Unassigned;
        engineConfiguration->etbIo[i].disablePin = Gpio::Unassigned;
    }
    
    // CAN
    engineConfiguration->canRxPin = Gpio::D0;
    engineConfiguration->canTxPin = Gpio::D1;
    engineConfiguration->can2RxPin = Gpio::Unassigned;
    engineConfiguration->can2TxPin = Gpio::Unassigned;
    engineConfiguration->canWriteEnabled = false;
    engineConfiguration->canReadEnabled = false;
    engineConfiguration->canNbcType = CAN_BUS_NBC_NONE;
    
    // Serial
    engineConfiguration->binarySerialTxPin = Gpio::D5;
    engineConfiguration->binarySerialRxPin = Gpio::D6;
}

void setup_custom_board_overrides() {
    custom_board_InitHardware = customBoardInitHardware;
    custom_board_ConfigOverrides = customBoardConfigOverrides;
    custom_board_DefaultConfiguration = customBoardDefaultConfiguration;
    
}
