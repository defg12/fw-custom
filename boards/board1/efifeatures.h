/**
 /**
 * @file efifeatures.h
 * @brief Board-specific overrides for master efifeatures.h
 */

#pragma once

#include_next "efifeatures.h"

#undef EFI_SDC_DEVICE
#define EFI_SDC_DEVICE              SDCD1

#undef EFI_SPI_SD
#define EFI_SPI_SD                  FALSE

#undef EFI_STORAGE_SD
#define EFI_STORAGE_SD              FALSE

#undef EFI_STORAGE_INT_FLASH
#define EFI_STORAGE_INT_FLASH       FALSE

#undef EFI_STORAGE_MFS
#define EFI_STORAGE_MFS             TRUE

#undef EFI_SPI1
#define EFI_SPI1                    FALSE

#undef EFI_I2C_SUPPORT
#define EFI_I2C_SUPPORT             FALSE

#undef SKIP_CAN2_INIT
#define SKIP_CAN2_INIT              TRUE

#undef BOARD_PCA9685_COUNT
#define BOARD_PCA9685_COUNT         0

#undef EFI_TCU
#define EFI_TCU                     FALSE

#undef EFI_SENT_SUPPORT
#define EFI_SENT_SUPPORT            FALSE

#undef EFI_HPFP
#define EFI_HPFP                    FALSE

#undef EFI_WIDEBAND_FIRMWARE_UPDATE
#define EFI_WIDEBAND_FIRMWARE_UPDATE FALSE

#undef EFI_ONBOARD_MEMS
#define EFI_ONBOARD_MEMS            FALSE

#undef EFI_STEPPER_MOTOR
#define EFI_STEPPER_MOTOR           FALSE

#undef LED_CRITICAL_ERROR_BRAIN_PIN
#define LED_CRITICAL_ERROR_BRAIN_PIN Gpio::B2

