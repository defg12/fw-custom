#include "pch.h"
#include "board_overrides.h"
#include "ff.h"
#include "hal.h"

struct SdLoggingRange {
    uint16_t firstId;
    uint16_t count;
};

#define MLG_SOURCE(x) 0
#define LOG_FIELD_CONSTNESS_SPECIFIER_STORAGE const

namespace MLG { namespace Entries { struct Field {
    Field(int, const char* n, const char*, int) : name(n) {}
    Field(int, int, int, const char* n, const char*) : name(n) {}
    const char* name;
    const char* getName() const { return name; }
}; } }

#include <log_fields_generated.h>

Gpio getCommsLedPin() { return Gpio::Unassigned; }
Gpio getRunningLedPin() { return Gpio::Unassigned; }
Gpio getWarningLedPin() { return Gpio::Unassigned; }
Gpio getErrorLedPin() { return Gpio::Unassigned; }

static uint8_t      g_sdioClkDiv  = 6; // 6 -> 6000 kHz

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

#if HAL_USE_SDC
extern "C" {

    bool __real_sdcRead(SDCDriver *sdcp, uint32_t startblk, uint8_t *buf, uint32_t n);
    bool __wrap_sdcRead(SDCDriver *sdcp, uint32_t startblk, uint8_t *buf, uint32_t n) {
        if (sdcp == nullptr) return HAL_FAILED;
        for (int i = 0; i < 100 && sdcp->state != BLK_ACTIVE; i++) {
            chThdSleepMilliseconds(5);
        }
        if (sdcp->state != BLK_ACTIVE) {
            return HAL_FAILED;
        }
        return __real_sdcRead(sdcp, startblk, buf, n);
    }

    bool __real_sdcWrite(SDCDriver *sdcp, uint32_t startblk, const uint8_t *buf, uint32_t n);
    bool __wrap_sdcWrite(SDCDriver *sdcp, uint32_t startblk, const uint8_t *buf, uint32_t n) {
        if (sdcp == nullptr) return HAL_FAILED;
        for (int i = 0; i < 100 && sdcp->state != BLK_ACTIVE; i++) {
            chThdSleepMilliseconds(5);
        }
        if (sdcp->state != BLK_ACTIVE) {
            return HAL_FAILED;
        }
        return __real_sdcWrite(sdcp, startblk, buf, n);
    }

    static uint8_t sramWriteBounceBuf[512] __attribute__((aligned(4)));
    static uint8_t sramReadBounceBuf[512]  __attribute__((aligned(4)));

    static int stm32f4_sdio_write_sector(SDCDriver *sdcp, uint32_t sector, const uint32_t *buf32) {
        SDIO_TypeDef *sdio = sdcp->sdio;

        uint32_t clkcr = sdio->CLKCR;
        clkcr &= ~(SDIO_CLKCR_CLKDIV_Msk | SDIO_CLKCR_BYPASS | SDIO_CLKCR_PWRSAV | SDIO_CLKCR_HWFC_EN);
        clkcr |= ((uint32_t)g_sdioClkDiv << SDIO_CLKCR_CLKDIV_Pos) | SDIO_CLKCR_CLKEN;
        sdio->CLKCR = clkcr;

        uint32_t busyWait = 0;
        while (((GPIOC->IDR >> 8) & 1U) == 0U) {
            if (++busyWait > 500000U) return 1;
            if ((busyWait & 0xFFFU) == 0U) chThdYield();
        }

        uint32_t addr = (sdcp->cardmode & SDC_MODE_HIGH_CAPACITY) ? sector : (sector * 512U);

        sdio->ICR = 0xFFFFFFFFU;
        sdio->ARG = addr;
        sdio->CMD = 24U | SDIO_CMD_WAITRESP_0 | SDIO_CMD_CPSMEN;

        while ((sdio->STA & (SDIO_STA_CMDREND | SDIO_STA_CTIMEOUT | SDIO_STA_CCRCFAIL)) == 0U) {}
        if ((sdio->STA & SDIO_STA_CMDREND) == 0U) {
            sdio->ICR = 0xFFFFFFFFU;
            return 2;
        }
        sdio->ICR = SDIO_ICR_CMDRENDC;

        sdio->DTIMER = 0xFFFFFFFFU;
        sdio->DLEN = 512U;
        sdio->DCTRL = SDIO_DCTRL_DBLOCKSIZE_3 | SDIO_DCTRL_DBLOCKSIZE_0 | SDIO_DCTRL_DTEN;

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

        while ((sdio->STA & (SDIO_STA_DATAEND | SDIO_STA_DBCKEND | SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT | SDIO_STA_TXUNDERR)) == 0U) {}
        uint32_t endSta = sdio->STA;
        sdio->DCTRL = 0U;
        sdio->ICR = 0xFFFFFFFFU;

        if ((endSta & (SDIO_STA_DATAEND | SDIO_STA_DBCKEND)) == 0U) return 4;

        busyWait = 0;
        while (((GPIOC->IDR >> 8) & 1U) == 0U) {
            if (++busyWait > 500000U) return 5;
            if ((busyWait & 0xFFFU) == 0U) chThdYield();
        }
        return 0;
    }

    bool __wrap_sdc_lld_write(SDCDriver *sdcp, uint32_t startblk, const uint8_t *buf, uint32_t blocks) {
        if (sdcp == nullptr || sdcp->sdio == nullptr) return HAL_FAILED;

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
            chThdYield();
        }
        return HAL_SUCCESS;
    }

    static int stm32f4_sdio_read_sector(SDCDriver *sdcp, uint32_t sector, uint32_t *buf32) {
        SDIO_TypeDef *sdio = sdcp->sdio;

        uint32_t clkcr = sdio->CLKCR;
        clkcr &= ~(SDIO_CLKCR_CLKDIV_Msk | SDIO_CLKCR_BYPASS | SDIO_CLKCR_PWRSAV | SDIO_CLKCR_HWFC_EN);
        clkcr |= ((uint32_t)g_sdioClkDiv << SDIO_CLKCR_CLKDIV_Pos) | SDIO_CLKCR_CLKEN;
        sdio->CLKCR = clkcr;

        uint32_t busyWait = 0;
        while (((GPIOC->IDR >> 8) & 1U) == 0U) {
            if (++busyWait > 500000U) return 1;
            if ((busyWait & 0xFFFU) == 0U) chThdYield();
        }

        uint32_t addr = (sdcp->cardmode & SDC_MODE_HIGH_CAPACITY) ? sector : (sector * 512U);

        sdio->ICR = 0xFFFFFFFFU;
        sdio->DTIMER = 0xFFFFFFFFU;
        sdio->DLEN = 512U;
        sdio->DCTRL = SDIO_DCTRL_DBLOCKSIZE_3 | SDIO_DCTRL_DBLOCKSIZE_0 |
                      SDIO_DCTRL_DTDIR | SDIO_DCTRL_DTEN;

        sdio->ARG = addr;
        sdio->CMD = 17U | SDIO_CMD_WAITRESP_0 | SDIO_CMD_CPSMEN;

        while ((sdio->STA & (SDIO_STA_CMDREND | SDIO_STA_CTIMEOUT | SDIO_STA_CCRCFAIL)) == 0U) {}
        if ((sdio->STA & SDIO_STA_CMDREND) == 0U) {
            sdio->DCTRL = 0U;
            sdio->ICR = 0xFFFFFFFFU;
            return 2;
        }
        sdio->ICR = SDIO_ICR_CMDRENDC;

        uint32_t words = 0;
        while (words < 128U) {
            uint32_t sta = sdio->STA;
            if (sta & (SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT | SDIO_STA_RXOVERR | SDIO_STA_STBITERR)) {
                sdio->DCTRL = 0U;
                sdio->ICR = 0xFFFFFFFFU;
                return 3;
            }
            if (sta & SDIO_STA_RXDAVL) {
                buf32[words++] = sdio->FIFO;
            }
        }

        while ((sdio->STA & (SDIO_STA_DATAEND | SDIO_STA_DBCKEND | SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT | SDIO_STA_RXOVERR | SDIO_STA_STBITERR)) == 0U) {}
        uint32_t endSta = sdio->STA;
        sdio->DCTRL = 0U;
        sdio->ICR = 0xFFFFFFFFU;

        if ((endSta & (SDIO_STA_DATAEND | SDIO_STA_DBCKEND)) == 0U) return 4;
        return 0;
    }

    bool __wrap_sdc_lld_read(SDCDriver *sdcp, uint32_t startblk, uint8_t *buf, uint32_t blocks) {
        if (sdcp == nullptr || sdcp->sdio == nullptr) return HAL_FAILED;

        for (uint32_t i = 0; i < blocks; i++) {
            uint8_t *dst = buf + (i * 512U);
            bool useBounce = ((uintptr_t)dst < 0x20000000U) || (((uintptr_t)dst & 3U) != 0U);
            uint32_t *target32 = useBounce ? reinterpret_cast<uint32_t *>(sramReadBounceBuf)
                                           : reinterpret_cast<uint32_t *>(dst);

            int err = stm32f4_sdio_read_sector(sdcp, startblk + i, target32);
            if (err != 0) {
                efiPrintf("SDC_LLD_READ FAIL: step=%d sec=%lu", err, (unsigned long)(startblk + i));
                return HAL_FAILED;
            }
            if (useBounce) {
                memcpy(dst, sramReadBounceBuf, 512U);
            }
            chThdYield();
        }
        return HAL_SUCCESS;
    }
}
#endif

/*
#if HAL_USE_SDC
extern "C" {
    msg_t __real_sdcStart(SDCDriver *sdcp, const SDCConfig *cfg);
    msg_t __wrap_sdcStart(SDCDriver *sdcp, const SDCConfig *cfg) {
        (void)cfg;
        fixSdioPinsFloating();
        static SDCConfig dynamic_cfg;
        dynamic_cfg.bus_width = g_sdioBusMode;
        dynamic_cfg.slowdown  = 0;
        return __real_sdcStart(sdcp, &dynamic_cfg);
    }

    uint8_t __real_disk_initialize(uint8_t pdrv);
    uint8_t __wrap_disk_initialize(uint8_t pdrv) {
        uint8_t res = __real_disk_initialize(pdrv);
        if (res == 0U) {
            fixSdioPinsFloating();
            applySdioClkDiv();
        }
        return res;
    }

    static uint8_t sramWriteBounceBuf[512] __attribute__((aligned(4)));
    static uint8_t sramReadBounceBuf[512]  __attribute__((aligned(4)));
    static uint32_t totalSectorsWritten = 0;

    static int stm32f4_sdio_write_sector(SDCDriver *sdcp, uint32_t sector, const uint32_t *buf32) {
        SDIO_TypeDef *sdio = sdcp->sdio;

        uint32_t clkcr = sdio->CLKCR;
        clkcr &= ~(SDIO_CLKCR_CLKDIV_Msk | SDIO_CLKCR_BYPASS | SDIO_CLKCR_PWRSAV | SDIO_CLKCR_HWFC_EN);
        clkcr |= ((uint32_t)g_sdioClkDiv << SDIO_CLKCR_CLKDIV_Pos) | SDIO_CLKCR_CLKEN;
        sdio->CLKCR = clkcr;

        uint32_t busyWait = 0;
        while (((GPIOC->IDR >> 8) & 1U) == 0U) {
            if (++busyWait > 500000U) return 1;
            if ((busyWait & 0xFFFU) == 0U) chThdYield();
        }

        uint32_t addr = (sdcp->cardmode & SDC_MODE_HIGH_CAPACITY) ? sector : (sector * 512U);

        sdio->ICR = 0xFFFFFFFFU;
        sdio->ARG = addr;
        sdio->CMD = 24U | SDIO_CMD_WAITRESP_0 | SDIO_CMD_CPSMEN;

        while ((sdio->STA & (SDIO_STA_CMDREND | SDIO_STA_CTIMEOUT | SDIO_STA_CCRCFAIL)) == 0U) {}
        if ((sdio->STA & SDIO_STA_CMDREND) == 0U) {
            sdio->ICR = 0xFFFFFFFFU;
            return 2;
        }
        sdio->ICR = SDIO_ICR_CMDRENDC;

        sdio->DTIMER = 0xFFFFFFFFU;
        sdio->DLEN = 512U;
        sdio->DCTRL = SDIO_DCTRL_DBLOCKSIZE_3 | SDIO_DCTRL_DBLOCKSIZE_0 | SDIO_DCTRL_DTEN;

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

        while ((sdio->STA & (SDIO_STA_DATAEND | SDIO_STA_DBCKEND | SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT | SDIO_STA_TXUNDERR)) == 0U) {}
        uint32_t endSta = sdio->STA;
        sdio->DCTRL = 0U;
        sdio->ICR = 0xFFFFFFFFU;

        if ((endSta & (SDIO_STA_DATAEND | SDIO_STA_DBCKEND)) == 0U) return 4;

        busyWait = 0;
        while (((GPIOC->IDR >> 8) & 1U) == 0U) {
            if (++busyWait > 500000U) return 5;
            if ((busyWait & 0xFFFU) == 0U) chThdYield();
        }
        return 0;
    }

    bool __wrap_sdc_lld_write(SDCDriver *sdcp, uint32_t startblk, const uint8_t *buf, uint32_t blocks) {
        if (sdcp == nullptr || sdcp->sdio == nullptr) return HAL_FAILED;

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
            chThdYield();
        }
        return HAL_SUCCESS;
    }

    static int stm32f4_sdio_read_sector(SDCDriver *sdcp, uint32_t sector, uint32_t *buf32) {
        SDIO_TypeDef *sdio = sdcp->sdio;

        uint32_t clkcr = sdio->CLKCR;
        clkcr &= ~(SDIO_CLKCR_CLKDIV_Msk | SDIO_CLKCR_BYPASS | SDIO_CLKCR_PWRSAV | SDIO_CLKCR_HWFC_EN);
        clkcr |= ((uint32_t)g_sdioClkDiv << SDIO_CLKCR_CLKDIV_Pos) | SDIO_CLKCR_CLKEN;
        sdio->CLKCR = clkcr;

        uint32_t busyWait = 0;
        while (((GPIOC->IDR >> 8) & 1U) == 0U) {
            if (++busyWait > 500000U) return 1;
            if ((busyWait & 0xFFFU) == 0U) chThdYield();
        }

        uint32_t addr = (sdcp->cardmode & SDC_MODE_HIGH_CAPACITY) ? sector : (sector * 512U);

        sdio->ICR = 0xFFFFFFFFU;
        sdio->DTIMER = 0xFFFFFFFFU;
        sdio->DLEN = 512U;
        sdio->DCTRL = SDIO_DCTRL_DBLOCKSIZE_3 | SDIO_DCTRL_DBLOCKSIZE_0 |
                      SDIO_DCTRL_DTDIR | SDIO_DCTRL_DTEN;

        sdio->ARG = addr;
        sdio->CMD = 17U | SDIO_CMD_WAITRESP_0 | SDIO_CMD_CPSMEN;

        while ((sdio->STA & (SDIO_STA_CMDREND | SDIO_STA_CTIMEOUT | SDIO_STA_CCRCFAIL)) == 0U) {}
        if ((sdio->STA & SDIO_STA_CMDREND) == 0U) {
            sdio->DCTRL = 0U;
            sdio->ICR = 0xFFFFFFFFU;
            return 2;
        }
        sdio->ICR = SDIO_ICR_CMDRENDC;

        uint32_t words = 0;
        while (words < 128U) {
            uint32_t sta = sdio->STA;
            if (sta & (SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT | SDIO_STA_RXOVERR | SDIO_STA_STBITERR)) {
                sdio->DCTRL = 0U;
                sdio->ICR = 0xFFFFFFFFU;
                return 3;
            }
            if (sta & SDIO_STA_RXDAVL) {
                buf32[words++] = sdio->FIFO;
            }
        }

        while ((sdio->STA & (SDIO_STA_DATAEND | SDIO_STA_DBCKEND | SDIO_STA_DCRCFAIL | SDIO_STA_DTIMEOUT | SDIO_STA_RXOVERR | SDIO_STA_STBITERR)) == 0U) {}
        uint32_t endSta = sdio->STA;
        sdio->DCTRL = 0U;
        sdio->ICR = 0xFFFFFFFFU;

        if ((endSta & (SDIO_STA_DATAEND | SDIO_STA_DBCKEND)) == 0U) return 4;
        return 0;
    }

    bool __wrap_sdc_lld_read(SDCDriver *sdcp, uint32_t startblk, uint8_t *buf, uint32_t blocks) {
        if (sdcp == nullptr || sdcp->sdio == nullptr) return HAL_FAILED;

        for (uint32_t i = 0; i < blocks; i++) {
            uint8_t *dst = buf + (i * 512U);
            bool useBounce = ((uintptr_t)dst < 0x20000000U) || (((uintptr_t)dst & 3U) != 0U);
            uint32_t *target32 = useBounce ? reinterpret_cast<uint32_t *>(sramReadBounceBuf)
                                           : reinterpret_cast<uint32_t *>(dst);

            int err = stm32f4_sdio_read_sector(sdcp, startblk + i, target32);
            if (err != 0) {
                efiPrintf("SDC_LLD_READ FAIL: step=%d sec=%lu", err, (unsigned long)(startblk + i));
                return HAL_FAILED;
            }
            if (useBounce) {
                memcpy(dst, sramReadBounceBuf, 512U);
            }
            chThdYield();
        }
        return HAL_SUCCESS;
    }
}
#endif
*/

static bool shouldLogSdField(const char* name) {
    if (!name) return false;
    static const char* const keywords[] = {
        "Time", "RPM", "CLT", "IAT", "TPS", "MAP", "Baro", "Lambda", "AFR",
        "VBatt", "VBat", "VIgn", "Oil", "Pulse", "Injection", "Duty", "Ign",
        "Advance", "Dwell", "Idle", "Launch", "Trigger", "Sync", "Fuel", "STFT", "Error"
    };
    for (const char* kw : keywords) {
        if (strstr(name, kw) != nullptr) {
            return true;
        }
    }
    return false;
}

static void configureDefaultSdLoggingProfile() {
    memset(config->sdLoggingFieldMask, 0, sizeof(config->sdLoggingFieldMask));
    engineConfiguration->useCustomSdLoggingProfile = true;
    config->sdLoggingSchemaId = sdLoggingSchemaId;

    const auto* range = sdLoggingRanges;
    uint16_t offset = 0;
    for (const auto& field : fields) {
        const uint16_t id = range->firstId + offset;
        if (++offset == range->count) {
            ++range;
            offset = 0;
        }
        if (id != UINT16_MAX && shouldLogSdField(field.getName())) {
            config->sdLoggingFieldMask[id / 8] |= (1u << (id % 8));
        }
    }
}

static void customBoardInitHardware() {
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
}

static void customBoardConfigOverrides() {
    engineConfiguration->adcVcc = 3.3f;
    engineConfiguration->vbattDividerCoeff = 7.25f;
    engineConfiguration->vbattAdcChannel = EFI_ADC_8; // PB0
    engineConfiguration->clt.config.bias_resistor = 2400;
    engineConfiguration->iat.config.bias_resistor = 2400;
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
    configureDefaultSdLoggingProfile();
    
    engineConfiguration->useMetricOnInterface = true;
    engineConfiguration->triggerInputPins[0] = Gpio::B5;
    engineConfiguration->camInputs[0] = Gpio::B4;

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

    engineConfiguration->isSdCardEnabled = true;
    engineConfiguration->sdCardCsPin = Gpio::Unassigned;
    engineConfiguration->sdCardSpiDevice = SPI_NONE;

    engineConfiguration->clt.adcChannel = EFI_ADC_0;
    engineConfiguration->tps1_1AdcChannel = EFI_ADC_1;
    engineConfiguration->map.sensor.hwChannel = EFI_ADC_3;
    engineConfiguration->iat.adcChannel = EFI_ADC_15;
    engineConfiguration->tps1_2AdcChannel = EFI_ADC_NONE;
    engineConfiguration->tps2_1AdcChannel = EFI_ADC_NONE;
    engineConfiguration->tps2_2AdcChannel = EFI_ADC_NONE;
    engineConfiguration->throttlePedalPositionAdcChannel = EFI_ADC_NONE;
    engineConfiguration->throttlePedalPositionSecondAdcChannel = EFI_ADC_NONE;
    engineConfiguration->mafAdcChannel = EFI_ADC_NONE;
    engineConfiguration->oilPressure.hwChannel = EFI_ADC_NONE;
    engineConfiguration->auxLinear1.hwChannel = EFI_ADC_NONE;
    engineConfiguration->auxTempSensor1.adcChannel = EFI_ADC_NONE;
    engineConfiguration->auxLinear2.hwChannel = EFI_ADC_NONE;
    engineConfiguration->auxTempSensor2.adcChannel = EFI_ADC_NONE;
    engineConfiguration->analogInputDividerCoefficient = (4.7f + 6.8f) / 6.8f;

    for (size_t i = 0; i < efi::size(engineConfiguration->etbIo); i++) {
        engineConfiguration->etbIo[i].directionPin1 = Gpio::Unassigned;
        engineConfiguration->etbIo[i].directionPin2 = Gpio::Unassigned;
        engineConfiguration->etbIo[i].controlPin = Gpio::Unassigned;
        engineConfiguration->etbIo[i].disablePin = Gpio::Unassigned;
    }

    for (size_t i = 0; i < efi::size(engineConfiguration->pca9685_address); i++) {
        engineConfiguration->pca9685_address[i] = 0;
    }
    
    //engineConfiguration->canRxPin = Gpio::D0;
    //engineConfiguration->canTxPin = Gpio::D1;
    engineConfiguration->canRxPin = Gpio::Unassigned;
    engineConfiguration->canTxPin = Gpio::Unassigned;
    engineConfiguration->can2RxPin = Gpio::Unassigned;
    engineConfiguration->can2TxPin = Gpio::Unassigned;
    engineConfiguration->canWriteEnabled = false;
    engineConfiguration->canReadEnabled = false;
    engineConfiguration->canNbcType = CAN_BUS_NBC_NONE;
    //engineConfiguration->binarySerialTxPin = Gpio::D5;
    //engineConfiguration->binarySerialRxPin = Gpio::D6;
}

void setup_custom_board_overrides() {
    custom_board_InitHardware = customBoardInitHardware;
    custom_board_ConfigOverrides = customBoardConfigOverrides;
    custom_board_DefaultConfiguration = customBoardDefaultConfiguration;
}
