#include "pch.h"
#include "board_overrides.h"

Gpio getCommsLedPin() {
	return Gpio::Unassigned;
	//return Gpio::B2;
}

Gpio getRunningLedPin() {
	return Gpio::Unassigned;
}

Gpio getWarningLedPin() {
	return Gpio::Unassigned;
}

Gpio getErrorLedPin() {
	return Gpio::Unassigned;
}

/*
#if HAL_USE_SDC
extern "C" {
bool __wrap_sdc_lld_is_write_protected(SDCDriver *sdcp) {
    (void)sdcp;
    return false;
}

static uint8_t sramWriteBounceBuf[512] __attribute__((aligned(4)));
static uint32_t totalSectorsWritten = 0;

// Direct polled single-block SDIO write in 4-bit mode at 24 MHz (BYPASS cleared)
static int stm32f4_sdio_write_sector(SDCDriver *sdcp, uint32_t sector, const uint32_t *buf32) {
    SDIO_TypeDef *sdio = sdcp->sdio;

    // 0. Ensure 4-bit bus width (WIDBUS_0) and 24 MHz clock (CLKDIV=0, BYPASS=0, HWFC_EN=0)
    uint32_t clkcr = sdio->CLKCR;
    if ((clkcr & SDIO_CLKCR_WIDBUS) != SDIO_CLKCR_WIDBUS_0) {
        sdio->ICR = 0xFFFFFFFFU;
        sdio->ARG = sdcp->rca;
        sdio->CMD = 55U | SDIO_CMD_WAITRESP_0 | SDIO_CMD_CPSMEN;
        while ((sdio->STA & (SDIO_STA_CMDREND | SDIO_STA_CTIMEOUT | SDIO_STA_CCRCFAIL)) == 0U) {}

        sdio->ICR = 0xFFFFFFFFU;
        sdio->ARG = 2U; // 2 = 4-bit bus width
        sdio->CMD = 6U | SDIO_CMD_WAITRESP_0 | SDIO_CMD_CPSMEN;
        while ((sdio->STA & (SDIO_STA_CMDREND | SDIO_STA_CTIMEOUT | SDIO_STA_CCRCFAIL)) == 0U) {}
        sdio->ICR = 0xFFFFFFFFU;
    }
    clkcr &= ~(SDIO_CLKCR_WIDBUS | SDIO_CLKCR_BYPASS | SDIO_CLKCR_HWFC_EN | 0xFFU);
    sdio->CLKCR = clkcr | SDIO_CLKCR_WIDBUS_0 | 0U;

    // 1. Wait until card is no longer busy on D0 (PC8), yielding so watchdog never trips
    uint32_t busyWait = 0;
    while (((GPIOC->IDR >> 8) & 1U) == 0U) {
        if (++busyWait > 500000U) {
            return 1;
        }
        if ((busyWait & 0xFFFU) == 0U) {
            chThdYield();
        }
    }

    // 2. Convert block address to byte address for SDSC (<2GB) cards
    uint32_t addr = (sdcp->cardmode & SDC_MODE_HIGH_CAPACITY) ? sector : (sector * 512U);

    // 3. Send CMD24 (WRITE_SINGLE_BLOCK) FIRST before enabling DPSM (DTEN)
    sdio->ICR = 0xFFFFFFFFU;
    sdio->ARG = addr;
    sdio->CMD = 24U | SDIO_CMD_WAITRESP_0 | SDIO_CMD_CPSMEN;

    while ((sdio->STA & (SDIO_STA_CMDREND | SDIO_STA_CTIMEOUT | SDIO_STA_CCRCFAIL)) == 0U) {}
    if ((sdio->STA & SDIO_STA_CMDREND) == 0U) {
        sdio->ICR = 0xFFFFFFFFU;
        return 2;
    }
    sdio->ICR = SDIO_ICR_CMDRENDC;

    // 4. Arm Data Path State Machine (DTEN=1) AFTER CMD24 response with max DTIMER
    sdio->DTIMER = 0xFFFFFFFFU;
    sdio->DLEN = 512U;
    sdio->DCTRL = SDIO_DCTRL_DBLOCKSIZE_3 | SDIO_DCTRL_DBLOCKSIZE_0 | SDIO_DCTRL_DTEN;

    // 5. Push 128 words (512 bytes) into SDIO->FIFO via CPU polling
    uint32_t words = 0;
    while (words < 128U) {
        uint32_t sta = sdio->STA;
        if (sta & (SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT | SDIO_STA_TXUNDERR)) {
            sdio->DCTRL = 0U;
            sdio->ICR = 0xFFFFFFFFU;
            return 3;
        }
        if ((sta & SDIO_STA_TXFIFOF) == 0U) {
            sdio->FIFO = buf32[words++];
        }
    }

    // 6. Wait for DATAEND or DBCKEND (Data Block End)
    while ((sdio->STA & (SDIO_STA_DATAEND | SDIO_STA_DBCKEND | SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT | SDIO_STA_TXUNDERR)) == 0U) {}
    uint32_t endSta = sdio->STA;
    sdio->DCTRL = 0U;
    sdio->ICR = 0xFFFFFFFFU;

    if ((endSta & (SDIO_STA_DATAEND | SDIO_STA_DBCKEND)) == 0U) {
        efiPrintf("STEP4 STA=0x%08lx CLKCR=0x%08lx", endSta, (uint32_t)sdio->CLKCR);
        return 4;
    }

    // 7. Wait for card to finish internal NAND flash programming (D0 returns HIGH)
    busyWait = 0;
    while (((GPIOC->IDR >> 8) & 1U) == 0U) {
        if (++busyWait > 500000U) {
            return 5;
        }
        if ((busyWait & 0xFFFU) == 0U) {
            chThdYield();
        }
    }

    return 0;
}

bool __wrap_sdc_lld_write(SDCDriver *sdcp, uint32_t startblk, const uint8_t *buf, uint32_t blocks) {
    if (sdcp == nullptr || sdcp->sdio == nullptr) {
        return HAL_FAILED;
    }

    for (uint32_t i = 0; i < blocks; i++) {
        const uint8_t *src = buf + (i * 512U);
        if (((uintptr_t)src < 0x20000000U) || (((uintptr_t)src & 3U) != 0U)) {
            memcpy(sramWriteBounceBuf, src, 512U);
            src = sramWriteBounceBuf;
        }

        int err = stm32f4_sdio_write_sector(sdcp, startblk + i, reinterpret_cast<const uint32_t *>(src));
        if (err != 0) {
            efiPrintf("SDC_LLD_WRITE FAIL: step=%d sec=%lu", err, (unsigned long)(startblk + i));
            return HAL_FAILED;
        }

        totalSectorsWritten++;
        if (totalSectorsWritten == 1U || (totalSectorsWritten % 500U) == 0U) {
            efiPrintf("SD WRITE OK: total=%lu sec=%lu",
                      (unsigned long)totalSectorsWritten, (unsigned long)(startblk + i));
        }

        chThdYield();
    }
    return HAL_SUCCESS;
}
}
#endif
*/

static void customBoardInitHardware() {
    /* Configure SkyStar microSD slot pins for SDIO (AF12) with 50 MHz slew rate */
    palSetPadMode(GPIOC, 8,  PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_PULLUP);
    palSetPadMode(GPIOC, 9,  PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_PULLUP);
    palSetPadMode(GPIOC, 10, PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_PULLUP);
    palSetPadMode(GPIOC, 11, PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_PULLUP);
    palSetPadMode(GPIOC, 12, PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST);
    palSetPadMode(GPIOD, 2,  PAL_MODE_ALTERNATE(12) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_PULLUP);
    palSetPadMode(GPIOD, 3,  PAL_MODE_INPUT | PAL_STM32_PUPDR_PULLUP);
}

static void customBoardConfigOverrides() {
    /* Force SkyStar PRO REF3033 3.3V precision ADC reference */
    engineConfiguration->adcVcc = 3.3f;
	engineConfiguration->vbattDividerCoeff = 7.25f;
    engineConfiguration->vbattAdcChannel = EFI_ADC_8; // PB0

	/* Analog Scaling, Oil Pressure & Thermistor Pull-Ups */
    engineConfiguration->clt.config.bias_resistor = 2400;
    engineConfiguration->iat.config.bias_resistor = 2400;
	
    /* Hardcode PB5 (Crank / VR trigger input) on every boot */
    engineConfiguration->triggerInputPins[0] = Gpio::B5;
    //engineConfiguration->triggerInputPins[1] = Gpio::Unassigned;

    /* Hardcode ETB H-Bridge pins on every boot (Dir + PWM + Disable) */
    //engineConfiguration->etbIo[0].directionPin1 = Gpio::D7; // ETB Direction (PD7)
    //engineConfiguration->etbIo[0].controlPin = Gpio::C6;   // ETB PWM (PC6)
    //engineConfiguration->etbIo[0].disablePin = Gpio::B6;    // ETB Disable (PB6)
    //engineConfiguration->etb_use_two_wires = false;

    
    //engineConfiguration->auxTempSensor1.config.bias_resistor = 2400;
    //engineConfiguration->auxTempSensor2.config.bias_resistor = 2400;
}

static void setDefaultIgnitionPins() {
    for (size_t i = 0; i < efi::size(engineConfiguration->ignitionPins); i++) {
        engineConfiguration->ignitionPins[i] = Gpio::Unassigned;
    }

    engineConfiguration->ignitionPins[0] = Gpio::D12; // Coil 1 (PD12)
    engineConfiguration->ignitionPins[1] = Gpio::D13; // Coil 2 (PD13)
    engineConfiguration->ignitionPins[2] = Gpio::D14; // Coil 3 (PD14)
    engineConfiguration->ignitionPins[3] = Gpio::D15; // Coil 4 (PD15)
}

/* Helper: Clear and assign Injector outputs */
static void setDefaultInjectorPins() {
    for (size_t i = 0; i < efi::size(engineConfiguration->injectionPins); i++) {
        engineConfiguration->injectionPins[i] = Gpio::Unassigned;
    }

    engineConfiguration->injectionPins[0] = Gpio::E9;  // Injector 1 (PE9)
    engineConfiguration->injectionPins[1] = Gpio::E11; // Injector 2 (PE11)
    engineConfiguration->injectionPins[2] = Gpio::E13; // Injector 3 (PE13)
    engineConfiguration->injectionPins[3] = Gpio::E14; // Injector 4 (PE14)
}

static void customBoardDefaultConfiguration() {
    setDefaultIgnitionPins();
    setDefaultInjectorPins();

    engineConfiguration->useMetricOnInterface = true;

    /* Crank & Cam Trigger Inputs */
    //engineConfiguration->triggerInputPins[0] = Gpio::B5;         // Crank input
	//engineConfiguration->camInputs[0] = Gpio::B4;                // Cam input
    for (size_t i = 0; i < efi::size(engineConfiguration->triggerInputPins); i++) {
        engineConfiguration->triggerInputPins[i] = Gpio::Unassigned;
    }
    
	for (size_t i = 0; i < efi::size(engineConfiguration->camInputs); i++) {
        engineConfiguration->camInputs[i] = Gpio::Unassigned;
    }

	engineConfiguration->binarySerialTxPin = Gpio::Unassigned;
	engineConfiguration->binarySerialRxPin = Gpio::Unassigned;

	// 2. Disable all SPI buses (prevents SPI3 from claiming PC10/PC11/PC12)
	engineConfiguration->is_enabled_spi_1 = false;
	engineConfiguration->is_enabled_spi_2 = false;
	engineConfiguration->is_enabled_spi_3 = false;
	engineConfiguration->spi1mosiPin = Gpio::Unassigned;
	engineConfiguration->spi1misoPin = Gpio::Unassigned;
	engineConfiguration->spi1sckPin  = Gpio::Unassigned;
	engineConfiguration->spi3mosiPin = Gpio::Unassigned;
	engineConfiguration->spi3misoPin = Gpio::Unassigned;
	engineConfiguration->spi3sckPin  = Gpio::Unassigned;
	
    /* Enable SD Card via 4-bit SDIO */
    engineConfiguration->isSdCardEnabled = true;
    engineConfiguration->sdCardCsPin = Gpio::Unassigned;
    engineConfiguration->sdCardSpiDevice = SPI_NONE;
	
    /* Analog Sensors (Strictly 0-3.3V max on SkyStar PRO) */
    //engineConfiguration->clt.adcChannel = EFI_ADC_0;             // PA0
    //engineConfiguration->tps1_1AdcChannel = EFI_ADC_1;           // PA1
    //engineConfiguration->map.sensor.hwChannel = EFI_ADC_3;       // PA3
	//engineConfiguration->vbattAdcChannel = EFI_ADC_8; // PB0
	//engineConfiguration->iat.adcChannel = EFI_ADC_15;            // PC5
    engineConfiguration->clt.adcChannel = EFI_ADC_NONE;
    engineConfiguration->iat.adcChannel = EFI_ADC_NONE;
    engineConfiguration->tps1_1AdcChannel = EFI_ADC_NONE;
    engineConfiguration->tps1_2AdcChannel = EFI_ADC_NONE;
	engineConfiguration->tps2_1AdcChannel = EFI_ADC_NONE;
    engineConfiguration->tps2_2AdcChannel = EFI_ADC_NONE;
    engineConfiguration->throttlePedalPositionAdcChannel = EFI_ADC_NONE;
	engineConfiguration->throttlePedalPositionSecondAdcChannel = EFI_ADC_NONE;
    engineConfiguration->map.sensor.hwChannel = EFI_ADC_NONE;
    engineConfiguration->mafAdcChannel = EFI_ADC_NONE;
	engineConfiguration->oilPressure.hwChannel = EFI_ADC_NONE;      // PA2
    engineConfiguration->auxLinear1.hwChannel = EFI_ADC_NONE;       // PB1
    engineConfiguration->auxTempSensor1.adcChannel = EFI_ADC_NONE; // PC0
    engineConfiguration->auxLinear2.hwChannel = EFI_ADC_NONE;      // PC1
    engineConfiguration->auxTempSensor2.adcChannel = EFI_ADC_NONE; // PC2
    
    /* Disable Electronic Throttle Body (ETB 1 & ETB 2) */
    for (size_t i = 0; i < efi::size(engineConfiguration->etbIo); i++) {
        engineConfiguration->etbIo[i].directionPin1 = Gpio::Unassigned;
        engineConfiguration->etbIo[i].directionPin2 = Gpio::Unassigned;
        engineConfiguration->etbIo[i].controlPin = Gpio::Unassigned;
        engineConfiguration->etbIo[i].disablePin = Gpio::Unassigned;
    }
	
    engineConfiguration->can2RxPin = Gpio::Unassigned;
    engineConfiguration->can2TxPin = Gpio::Unassigned;

    engineConfiguration->binarySerialTxPin = Gpio::Unassigned;
    engineConfiguration->binarySerialRxPin = Gpio::Unassigned;
	
	//engineConfiguration->analogInputDividerCoefficient = (4.7f + 6.8f) / 6.8f; // 1.691176f

	//engineConfiguration->tpsMin = convertVoltageTo10bitADC(0.50f);
    //engineConfiguration->tpsMax = convertVoltageTo10bitADC(4.50f);

    /* CAN Bus (CAN1 on PD0 / PD1, CAN2 disabled) */
    engineConfiguration->canRxPin = Gpio::D0;
    engineConfiguration->canTxPin = Gpio::D1;
    //engineConfiguration->can2RxPin = Gpio::Unassigned;
    //engineConfiguration->can2TxPin = Gpio::Unassigned;

    /* Serial Configuration (USB OTG1 + USART2 on PD5/PD6, USART1 disabled) */
    //engineConfiguration->binarySerialTxPin = Gpio::D5;
    //engineConfiguration->binarySerialRxPin = Gpio::D6;
    //engineConfiguration->uartConsoleSerialSpeed = 115200;
}

void setup_custom_board_overrides() {
    custom_board_InitHardware = customBoardInitHardware;
    custom_board_ConfigOverrides = customBoardConfigOverrides;
    custom_board_DefaultConfiguration = customBoardDefaultConfiguration;
}
