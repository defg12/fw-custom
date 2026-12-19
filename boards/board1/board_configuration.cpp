#include "pch.h"
#include "board_overrides.h"
#include "ff.h"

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

struct SdioPinSnapshot {
    int d0, d1, d2, d3, clk, cmd;
    uint32_t sta;
    uint32_t clkcr;
};

static SdioPinSnapshot captureSdioPins() {
    SdioPinSnapshot s;
    s.d0    = palReadPad(GPIOC, 8);
    s.d1    = palReadPad(GPIOC, 9);
    s.d2    = palReadPad(GPIOC, 10);
    s.d3    = palReadPad(GPIOC, 11);
    s.clk   = palReadPad(GPIOC, 12);
    s.cmd   = palReadPad(GPIOD, 2);
    s.sta   = SDIO->STA;
    s.clkcr = SDIO->CLKCR;
    return s;
}

static void printSnapshot(const char* label, const SdioPinSnapshot& s) {
    efiPrintf("[%s] D0=%d D1=%d D2=%d D3=%d CLK=%d CMD=%d | STA=0x%08lx CLKCR=0x%08lx",
              label, s.d0, s.d1, s.d2, s.d3, s.clk, s.cmd, s.sta, s.clkcr);
}

// 1. Runtime clock divider override: sets SDIO->CLKCR divider (48 MHz / (div + 2))
static void setSdioClockDiv(uint8_t div) {
    uint32_t clkcr = SDIO->CLKCR;
    uint32_t currentDiv = (clkcr & SDIO_CLKCR_CLKDIV_Msk) >> SDIO_CLKCR_CLKDIV_Pos;
    if (currentDiv >= 100) {
        efiPrintf("SDIO still in 400 kHz init mode (CLKDIV=%lu) - mount card first!", currentDiv);
        return;
    }

    clkcr &= ~(SDIO_CLKCR_CLKDIV_Msk | SDIO_CLKCR_BYPASS);
    clkcr |= ((uint32_t)div << SDIO_CLKCR_CLKDIV_Pos) | SDIO_CLKCR_CLKEN;
    SDIO->CLKCR = clkcr;

    efiPrintf("SDIO CLKDIV set to %u -> %lu kHz", div, 48000UL / (div + 2));
}

// 2. Decode all ChibiOS SDCDriver error flags, SDIO->STA bits, and DMA2 Stream 6 counters
static void debugSdioError(const char* stage, FRESULT fres) {
    sdcflags_t sdcErr = sdcGetAndClearErrors(&SDCD1);
    uint32_t sta = SDIO->STA;
    uint32_t clkcr = SDIO->CLKCR;

    efiPrintf("SDIO DEBUG [%s]: f_res=%d | sdcState=%d | sdcErr=0x%04x | STA=0x%08lx | CLKCR=0x%08lx",
              stage, (int)fres, (int)SDCD1.state, (unsigned int)sdcErr, sta, clkcr);

    uint32_t dcount  = SDIO->DCOUNT;
    uint32_t dmaHisr = (DMA2->HISR >> 16) & 0x3FU;
    uint32_t dmaNdtr = DMA2_Stream6->NDTR;
    efiPrintf("  HW Counters: DCOUNT=%lu bytes left | DMA2_S6_NDTR=%lu words left | DMA2_S6_HISR=0x%02lx",
              dcount, dmaNdtr, dmaHisr);

    if (fres == FR_WRITE_PROTECTED)    efiPrintf("  f_res: FR_WRITE_PROTECTED (Card or socket is write-protected!)");
    if (sdcErr == SDC_NO_ERROR)        efiPrintf("  sdcErr: NONE");
    if (sdcErr & SDC_CMD_CRC_ERROR)    efiPrintf("  sdcErr: SDC_CMD_CRC_ERROR (0x01)");
    if (sdcErr & SDC_DATA_CRC_ERROR)   efiPrintf("  sdcErr: SDC_DATA_CRC_ERROR (0x02)");
    if (sdcErr & SDC_CMD_TIMEOUT)      efiPrintf("  sdcErr: SDC_CMD_TIMEOUT (0x04)");
    if (sdcErr & SDC_DATA_TIMEOUT)     efiPrintf("  sdcErr: SDC_DATA_TIMEOUT (0x08)");
    if (sdcErr & SDC_TX_UNDERRUN)      efiPrintf("  sdcErr: SDC_TX_UNDERRUN (0x10)");
    if (sdcErr & SDC_RX_OVERRUN)       efiPrintf("  sdcErr: SDC_RX_OVERRUN (0x20)");
    if (sdcErr & SDC_STARTBIT_ERROR)   efiPrintf("  sdcErr: SDC_STARTBIT_ERROR (0x40)");
    if (sdcErr & SDC_OVERFLOW_ERROR)   efiPrintf("  sdcErr: SDC_OVERFLOW_ERROR (0x80)");
    if (sdcErr & SDC_UNHANDLED_ERROR)  efiPrintf("  sdcErr: SDC_UNHANDLED_ERROR (0x100)");

    if (sta & SDIO_STA_CCRCFAIL)       efiPrintf("  STA: CCRCFAIL (Cmd CRC fail)");
    if (sta & SDIO_STA_DCRCFAIL)       efiPrintf("  STA: DCRCFAIL (Data CRC fail)");
    if (sta & SDIO_STA_CTIMEOUT)       efiPrintf("  STA: CTIMEOUT (Cmd timeout)");
    if (sta & SDIO_STA_DTIMEOUT)       efiPrintf("  STA: DTIMEOUT (Data timeout)");
    if (sta & SDIO_STA_TXUNDERR)       efiPrintf("  STA: TXUNDERR (TX FIFO underrun)");
    if (sta & SDIO_STA_RXOVERR)        efiPrintf("  STA: RXOVERR (RX FIFO overrun)");
    if (sta & SDIO_STA_STBITERR)       efiPrintf("  STA: STBITERR (Start bit error)");
    if (sta & SDIO_STA_CMDACT)         efiPrintf("  STA: CMDACT (Cmd transfer active)");
    if (sta & SDIO_STA_TXACT)          efiPrintf("  STA: TXACT (Data TX active)");
    if (sta & SDIO_STA_RXACT)          efiPrintf("  STA: RXACT (Data RX active)");
}

// 3. Command: 'sdclk2' - force CLKDIV = 2 (12 MHz) at runtime
static void cmdSdClk2() {
    setSdioClockDiv(2);
}

// 4. Command: 'sdwp' - check driver write-protect state & SD card CSD WP bits
static void cmdCheckWriteProtect() {
    bool drvWp = blkIsWriteProtected(&SDCD1);
    uint32_t csd0 = SDCD1.csd[0];
    bool permWp = (csd0 & (1U << 13)) != 0;
    bool tmpWp  = (csd0 & (1U << 12)) != 0;

    efiPrintf("Write Protect Check: DriverWP=%s | Card_PERM_WP=%s | Card_TMP_WP=%s (CSD[0]=0x%08lx)",
              drvWp ? "LOCKED (TRUE)" : "OFF (FALSE)",
              permWp ? "LOCKED" : "OFF",
              tmpWp ? "LOCKED" : "OFF",
              csd0);
}

// 5. Command: 'sdiopins' - inspect current pins, bus width, and clock speed
static void printSdioPins() {
    SdioPinSnapshot s = captureSdioPins();
    printSnapshot("NOW", s);

    uint32_t clkdiv = (s.clkcr & SDIO_CLKCR_CLKDIV_Msk) >> SDIO_CLKCR_CLKDIV_Pos;
    bool clkEnabled = (s.clkcr & SDIO_CLKCR_CLKEN) != 0;
    bool bypass     = (s.clkcr & SDIO_CLKCR_BYPASS) != 0;
    bool hwFlowCtrl = (s.clkcr & SDIO_CLKCR_HWFC_EN) != 0;
    uint32_t freqKhz = bypass ? 48000 : (48000 / (clkdiv + 2));

    uint32_t widbus = (s.clkcr & SDIO_CLKCR_WIDBUS_Msk) >> SDIO_CLKCR_WIDBUS_Pos;
    const char* busMode = (widbus == 0) ? "1-bit" : (widbus == 1) ? "4-bit" : (widbus == 2) ? "8-bit" : "Reserved";

    efiPrintf("SDIO Config: Bus=%s | Clock=%lu kHz (CLKDIV=%lu, CLKEN=%d, BYPASS=%d, HWFC=%d)",
              busMode, freqKhz, clkdiv, clkEnabled ? 1 : 0, bypass ? 1 : 0, hwFlowCtrl ? 1 : 0);
    efiPrintf("GPIO Regs: GPIOC MODER=0x%08lx PUPDR=0x%08lx | GPIOD MODER=0x%08lx PUPDR=0x%08lx",
              GPIOC->MODER, GPIOC->PUPDR, GPIOD->MODER, GPIOD->PUPDR);
}

// 6. Command: 'sdioerr' - check latched errors anytime from console
static void cmdSdioErr() {
    debugSdioError("console_check", FR_OK);
}

// 7. Command: 'sdformat' - format SD card as FAT32 and remount
static void cmdSdFormat() {
    static BYTE workBuf[FF_MAX_SS];
    static FATFS fs;

    setSdioClockDiv(2);
    cmdCheckWriteProtect();
    efiPrintf("Formatting SD card (FAT32)...");
    f_mount(nullptr, "", 0);

    MKFS_PARM opt = { FM_FAT32, 0, 0, 0, 0 };
    FRESULT res = f_mkfs("", &opt, workBuf, sizeof(workBuf));
    if (res != FR_OK) {
        debugSdioError("f_mkfs", res);
        return;
    }

    res = f_mount(&fs, "", 1);
    if (res != FR_OK) {
        debugSdioError("f_mount", res);
        return;
    }

    efiPrintf("SD card formatted and mounted OK!");
}

// 8. Command: 'sdtestread' - read back sdtest.txt and verify contents
static void cmdSdTestRead() {
    FIL fil;
    UINT br = 0;
    static char readBuf[512];
    memset(readBuf, 0, sizeof(readBuf));

    setSdioClockDiv(2);
    SdioPinSnapshot snapBefore = captureSdioPins();

    FRESULT resOpen = f_open(&fil, "sdtest.txt", FA_READ);
    if (resOpen != FR_OK) {
        printSnapshot("BEFORE_READ_OPEN", snapBefore);
        debugSdioError("f_open_read", resOpen);
        return;
    }

    FRESULT resRead = f_read(&fil, readBuf, sizeof(readBuf), &br);
    SdioPinSnapshot snapDuring = captureSdioPins();
    f_close(&fil);
    SdioPinSnapshot snapAfter = captureSdioPins();

    printSnapshot("BEFORE_READ", snapBefore);
    printSnapshot("DURING_READ", snapDuring);
    printSnapshot("AFTER_READ ", snapAfter);

    if (resRead != FR_OK) {
        debugSdioError("f_read", resRead);
        return;
    }

    efiPrintf("sdtest.txt read OK (%u bytes): first 16 chars = '%.16s'", br, readBuf);
}

// 9. Command: 'sdtestwrite' - check WP, force CLKDIV=2, write 512B with pin snapshots, verify read-back
static void cmdSdTestWrite() {
    FIL fil;
    UINT bw = 0, br = 0;
    static char writeBuf[512];
    static char verifyBuf[512];

    for (size_t i = 0; i < sizeof(writeBuf) - 2; i++) {
        writeBuf[i] = 'A' + (i % 26);
    }
    writeBuf[510] = '\r';
    writeBuf[511] = '\n';
    memset(verifyBuf, 0, sizeof(verifyBuf));

    setSdioClockDiv(2);
    cmdCheckWriteProtect();

    SdioPinSnapshot snapBefore = captureSdioPins();

    FRESULT resOpen = f_open(&fil, "sdtest.txt", FA_WRITE | FA_CREATE_ALWAYS);
    if (resOpen != FR_OK) {
        printSnapshot("BEFORE_OPEN", snapBefore);
        debugSdioError("f_open", resOpen);
        return;
    }

    FRESULT resWrite = f_write(&fil, writeBuf, sizeof(writeBuf), &bw);
    SdioPinSnapshot snapDuring = captureSdioPins();

    FRESULT resClose = f_close(&fil);
    SdioPinSnapshot snapAfter = captureSdioPins();

    printSnapshot("BEFORE_WRITE", snapBefore);
    printSnapshot("DURING_WRITE", snapDuring);
    printSnapshot("AFTER_CLOSE ", snapAfter);

    if (resWrite != FR_OK || bw != sizeof(writeBuf)) {
        debugSdioError("f_write", resWrite);
        return;
    }
    if (resClose != FR_OK) {
        debugSdioError("f_close", resClose);
        return;
    }

    FRESULT resVerifyOpen = f_open(&fil, "sdtest.txt", FA_READ);
    if (resVerifyOpen != FR_OK) {
        debugSdioError("verify_open", resVerifyOpen);
        return;
    }
    FRESULT resVerifyRead = f_read(&fil, verifyBuf, sizeof(verifyBuf), &br);
    f_close(&fil);

    if (resVerifyRead != FR_OK || br != sizeof(writeBuf)) {
        debugSdioError("verify_read", resVerifyRead);
        return;
    }

    if (memcmp(writeBuf, verifyBuf, sizeof(writeBuf)) == 0) {
        efiPrintf("SUCCESS: 512 bytes written and verified byte-for-byte!");
    } else {
        efiPrintf("VERIFY MISMATCH: Read back %u bytes, but data did not match!", br);
    }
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
	addConsoleAction("sdclk2", cmdSdClk2);
	addConsoleAction("sdwp", cmdCheckWriteProtect);
    addConsoleAction("sdiopins", printSdioPins);
    addConsoleAction("sdioerr", cmdSdioErr);
    addConsoleAction("sdformat", cmdSdFormat);
    addConsoleAction("sdtestread", cmdSdTestRead);
    addConsoleAction("sdtestwrite", cmdSdTestWrite);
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
