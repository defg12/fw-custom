#if HAL_USE_SDC
extern "C" {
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
        /* if (sdcp->state != BLK_ACTIVE) return HAL_FAILED; */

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
        /* if (sdcp->state != BLK_ACTIVE) return HAL_FAILED; */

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
/*
    static bool ensureSdcActive(SDCDriver *sdcp) {
        if (sdcp == nullptr || sdcp->sdio == nullptr) return false;
        if (sdcp->state == BLK_ACTIVE) return true;

        if (sdcp->state == BLK_READY || sdcp->state == BLK_STOP) {
            static const SDCConfig sdc1bitCfg = { SDC_MODE_1BIT, 0 };
            if (sdcp->state == BLK_READY) {
                sdcStop(sdcp);
            }
            sdcStart(sdcp, &sdc1bitCfg);
            if (sdcConnect(sdcp) == HAL_SUCCESS) {
                uint32_t clkcr = sdcp->sdio->CLKCR;
                clkcr &= ~(SDIO_CLKCR_CLKDIV_Msk | SDIO_CLKCR_BYPASS | SDIO_CLKCR_PWRSAV);
                clkcr |= ((uint32_t)g_sdioClkDiv << SDIO_CLKCR_CLKDIV_Pos) | SDIO_CLKCR_CLKEN;
                sdcp->sdio->CLKCR = clkcr;
                return (sdcp->state == BLK_ACTIVE);
            }
        }
        return (sdcp->state == BLK_ACTIVE);
    }

    bool __real_sdcRead(SDCDriver *sdcp, uint32_t startblk, uint8_t *buf, uint32_t n);
    bool __wrap_sdcRead(SDCDriver *sdcp, uint32_t startblk, uint8_t *buf, uint32_t n) {
        if (!ensureSdcActive(sdcp)) {
            return HAL_FAILED;
        }
        return __real_sdcRead(sdcp, startblk, buf, n);
    }

    bool __real_sdcWrite(SDCDriver *sdcp, uint32_t startblk, const uint8_t *buf, uint32_t n);
    bool __wrap_sdcWrite(SDCDriver *sdcp, uint32_t startblk, const uint8_t *buf, uint32_t n) {
        if (!ensureSdcActive(sdcp)) {
            return HAL_FAILED;
        }
        return __real_sdcWrite(sdcp, startblk, buf, n);
    } */ 
    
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
