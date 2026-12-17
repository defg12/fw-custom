#pragma once

#include_next "mcuconf.h"

#undef STM32_SDC_USE_SDIO1
#define STM32_SDC_USE_SDIO1 TRUE

#undef STM32_SDC_SDIO_4BIT
#define STM32_SDC_SDIO_4BIT                 FALSE

