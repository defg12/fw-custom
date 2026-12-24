/**
 * @file efifeatures.h
 * @brief Board-specific overrides for master efifeatures.h
 */

#pragma once

// Load default STM32F4 efifeatures.h first so our overrides cannot be overwritten
#include_next "efifeatures.h"

// Enable native SDIO driver, SD storage, and disable SPI SD card mode
#undef EFI_SDC_DEVICE
#define EFI_SDC_DEVICE SDCD1

#undef EFI_SPI_SD
#define EFI_SPI_SD FALSE

#undef EFI_STORAGE_SD
#define EFI_STORAGE_SD FALSE

// External flash
#undef EFI_STORAGE_INT_FLASH
#define EFI_STORAGE_INT_FLASH       FALSE

#undef EFI_STORAGE_MFS
#define EFI_STORAGE_MFS             TRUE
  
#undef EFI_SPI1
#define EFI_SPI1                    FALSE

#undef EXTERNAL_FLASH_SPI_DEVICE
#define EXTERNAL_FLASH_SPI_DEVICE   SPID1

#undef EXTERNAL_FLASH_CS_PIN
#define EXTERNAL_FLASH_CS_PIN       Gpio::A4
