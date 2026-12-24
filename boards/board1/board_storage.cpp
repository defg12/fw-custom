/**
 * @file board_storage.cpp
 * @brief External SPI1 NOR flash storage configuration (PA4-PA7, 2x512KB banks)
 */

#include "pch.h"

#if !defined(EFI_BOOTLOADER) && (EFI_STORAGE_MFS == TRUE)

#include "hal_serial_nor.h"
#include "hal_mfs.h"

/* SPI1 storage on PA4-PA7 */
#define EFI_FLASH_SPI_CS_GPIO	GPIOA
#define EFI_FLASH_SPI_CS_PIN	4

#define EFI_FLASH_SPI_AF		5U
#define EFI_FLASH_SPI_SCK		Gpio::A5
#define EFI_FLASH_SPI_MISO		Gpio::A6
#define EFI_FLASH_SPI_MOSI		Gpio::A7
#define EFI_FLASH_SDPID			SPID1

//static NO_CACHE SNORDriver snor1;
//static NO_CACHE snor_nocache_buffer_t snor1buf;
/* Place SNOR state & DMA buffer in standard SRAM1 (.ram0) because STM32F407 DMA2 cannot access CCM RAM */
static __attribute__((section(".ram0"))) SNORDriver snor1;
static __attribute__((section(".ram0"))) snor_nocache_buffer_t snor1buf;


/*
 * SPI1 is clocked from APB2 (84 MHz on STM32F4).
 * BR = 001 (div 4) -> 21 MHz SPI clock.
 */
static const SPIConfig W25SpiCfg = {
	.circular = false,
#ifdef _CHIBIOS_RT_CONF_VER_6_1_
	.end_cb = NULL,
#else
	.slave = false,
	.data_cb = NULL,
	.error_cb = NULL,
#endif
	.ssport = EFI_FLASH_SPI_CS_GPIO,
	.sspad = EFI_FLASH_SPI_CS_PIN,
	.cr1 =
		SPI_CR1_8BIT_MODE |
		SPI_CR1_BR_0 |
		0,
	.cr2 =
		SPI_CR2_8BIT_MODE |
		0,
    //.cr1 = SPI_CR1_BR_1 | SPI_CR1_BR_0, // 84 MHz / 16 = 5.25 MHz (8-bit default on STM32F4)
	//.cr2 = 0,
};

static const SNORConfig W25FlashConfig = {
	.busp = &EFI_FLASH_SDPID,
	.buscfg = &W25SpiCfg
};

/*
 * 2 x 512 KB banks = 1 MB total MFS storage (requires >= 1 MB / 8 Mbit flash chip).
 * Garbage collection only runs roughly once every ~19 tune writes.
 */
const MFSConfig mfsd_nor_config = {
	.flashp			= (BaseFlash *)&snor1,
	.erased			= 0xFFFFFFFFU,
	.bank_size		= 512 * 1024U,
	.bank0_start	= 0U,
	.bank0_sectors	= 128U,		/* 128 * 4 KB = 512 KB */
	.bank1_start	= 128U,
	.bank1_sectors	= 128U		/* 128 * 4 KB = 512 KB */
};

bool boardInitMfs()
{
	palSetPad(EFI_FLASH_SPI_CS_GPIO, EFI_FLASH_SPI_CS_PIN);
	palSetPadMode(EFI_FLASH_SPI_CS_GPIO, EFI_FLASH_SPI_CS_PIN,
		PAL_MODE_OUTPUT_PUSHPULL | PAL_STM32_OSPEED_HIGHEST);
	palSetPadMode(getBrainPinPort(EFI_FLASH_SPI_SCK), getBrainPinIndex(EFI_FLASH_SPI_SCK),
		PAL_MODE_ALTERNATE(EFI_FLASH_SPI_AF) | PAL_STM32_OSPEED_HIGHEST);
	palSetPadMode(getBrainPinPort(EFI_FLASH_SPI_MISO), getBrainPinIndex(EFI_FLASH_SPI_MISO),
		PAL_MODE_ALTERNATE(EFI_FLASH_SPI_AF) | PAL_STM32_OSPEED_HIGHEST);
	palSetPadMode(getBrainPinPort(EFI_FLASH_SPI_MOSI), getBrainPinIndex(EFI_FLASH_SPI_MOSI),
		PAL_MODE_ALTERNATE(EFI_FLASH_SPI_AF) | PAL_STM32_OSPEED_HIGHEST);

#if SNOR_SHARED_BUS == FALSE
	spiStart(&EFI_FLASH_SDPID, &W25SpiCfg);
#endif

	snorObjectInit(&snor1, &snor1buf);
	snorStart(&snor1, &W25FlashConfig);
	
    const flash_descriptor_t *desc = snorGetDescriptor(&snor1);
	if ((desc == nullptr) || (desc->sectors_count == 0U)) {
		efiPrintf("W25Q init failed! JEDEC ID: 0x%02x 0x%02x 0x%02x",
			snor1buf.buf[0], snor1buf.buf[1], snor1buf.buf[2]);
		return false;
	}
	return true;
}

const MFSConfig *boardGetMfsConfig()
{
	return &mfsd_nor_config;
}

#endif /* EFI_STORAGE_MFS == TRUE */
