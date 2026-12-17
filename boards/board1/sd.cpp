#include "pch.h"

#if HAL_USE_SDC

extern "C" bool __wrap_sdc_lld_is_card_inserted(SDCDriver *sdcp) {
    (void)sdcp;
    return palReadPad(GPIOD, 3) == PAL_LOW;
}

#endif /* HAL_USE_SDC */
