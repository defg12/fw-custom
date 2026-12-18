#include "pch.h"
#include "board_overrides.h"

Gpio getCommsLedPin() {
	return Gpio::B2;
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

#if HAL_USE_SDC
extern "C" {
bool __wrap_sdc_lld_is_write_protected(SDCDriver *sdcp) {
    (void)sdcp;
    return false;
}

int __real_disk_write(uint8_t pdrv, const uint8_t *buff, uint32_t sector, unsigned int count);

// Normal SRAM bounce buffer (0x2000xxxx) accessible by DMA2, unlike CCM RAM (0x1000xxxx)
static uint8_t sramWriteBounceBuf[512] __attribute__((aligned(4)));

int __wrap_disk_write(uint8_t pdrv, const uint8_t *buff, uint32_t sector, unsigned int count) {
    // Cleanly gate SDIO_CK before changing CLKDIV=6 (6 MHz) so clock phase never glitches
    if (SDCD1.sdio != nullptr) {
        uint32_t clkcr = SDCD1.sdio->CLKCR;
        if ((clkcr & 0xFFU) != 6U) {
            SDCD1.sdio->CLKCR = clkcr & ~(SDIO_CLKCR_CLKEN | SDIO_CLKCR_HWFC_EN);
            __NOP(); __NOP(); __NOP(); __NOP();
            uint32_t new_clkcr = (clkcr & ~(0xFFU | SDIO_CLKCR_HWFC_EN)) | 6U;
            SDCD1.sdio->CLKCR = new_clkcr & ~SDIO_CLKCR_CLKEN;
            __NOP(); __NOP(); __NOP(); __NOP();
            SDCD1.sdio->CLKCR = new_clkcr | SDIO_CLKCR_CLKEN;
        }
    }

    // Bounce buffers in CCM RAM (0x1000xxxx) or Flash (0x0800xxxx) through normal SRAM
    if ((uintptr_t)buff < 0x20000000U) {
        for (unsigned int i = 0; i < count; i++) {
            memcpy(sramWriteBounceBuf, buff + (i * 512U), 512U);
            int res = __real_disk_write(pdrv, sramWriteBounceBuf, sector + i, 1U);
            if (res != 0) {
                efiPrintf("BOUNCE FAIL: err=0x%02lx D0=%d MODC=0x%08lx AFRHC=0x%08lx MODD=0x%08lx AFRLD=0x%08lx",
                          (uint32_t)SDCD1.errors,
                          (int)((GPIOC->IDR >> 8) & 1U),
                          (uint32_t)GPIOC->MODER,
                          (uint32_t)GPIOC->AFR[1],
                          (uint32_t)GPIOD->MODER,
                          (uint32_t)GPIOD->AFR[0]);
                return res;
            }
        }
        return 0;
    }

    int res = __real_disk_write(pdrv, buff, sector, count);
    if (res != 0) {
        efiPrintf("FAIL: err=0x%02lx D0=%d MODC=0x%08lx AFRHC=0x%08lx MODD=0x%08lx AFRLD=0x%08lx",
                  (uint32_t)SDCD1.errors,
                  (int)((GPIOC->IDR >> 8) & 1U),
                  (uint32_t)GPIOC->MODER,
                  (uint32_t)GPIOC->AFR[1],
                  (uint32_t)GPIOD->MODER,
                  (uint32_t)GPIOD->AFR[0]);
    }
    return res;
}
}
#endif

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
