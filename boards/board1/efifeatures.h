/**
 * @file efifeatures.h
 * @brief Board-specific overrides for master efifeatures.h
 */

#pragma once

// Enable SDIO driver and disable SPI SD card mode
#define EFI_SDC_DEVICE SDCD1
#define EFI_SPI_SD FALSE

// Forward to the default STM32F4 efifeatures.h for all remaining settings
#include_next "efifeatures.h"

