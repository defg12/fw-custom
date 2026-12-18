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
#define EFI_STORAGE_SD TRUE
