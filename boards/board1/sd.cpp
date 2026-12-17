#include "pch.h"

#if HAL_USE_SDC

extern "C" bool sdc_lld_is_card_inserted(SDCDriver *sdcp) {
    (void)sdcp;
    return palReadPad(GPIOD, 3) == PAL_LOW;
}

extern "C" bool sdc_lld_is_write_protected(SDCDriver *sdcp) {
    (void)sdcp;
    return false;
}

#endif /* HAL_USE_SDC */
