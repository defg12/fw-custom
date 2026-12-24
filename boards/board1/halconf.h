#pragma once

#include_next "halconf.h"

#undef HAL_USE_SDC
#define HAL_USE_SDC                 TRUE

#undef HAL_USE_SPI
#define HAL_USE_SPI                 TRUE
