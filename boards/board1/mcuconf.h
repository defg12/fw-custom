#pragma once

#include_next "mcuconf.h"

// Override SDIO settings after base definitions
#undef STM32_SDC_USE_SDIO
#define STM32_SDC_USE_SDIO                  TRUE

#undef STM32_SDC_SDIO_UNALIGNED_SUPPORT
#define STM32_SDC_SDIO_UNALIGNED_SUPPORT    TRUE

#undef STM32_SDC_SDIO_CLOCK_DELAY
#define STM32_SDC_SDIO_CLOCK_DELAY          10

#undef STM32_SDC_SDIO_DMA_PRIORITY
#define STM32_SDC_SDIO_DMA_PRIORITY         3

#undef STM32_SDC_SDIO_IRQ_PRIORITY
#define STM32_SDC_SDIO_IRQ_PRIORITY         9

#undef STM32_SPI_USE_SPI1
#define STM32_SPI_USE_SPI1                  TRUE

// Move SPI1 DMA streams off DMA2 Stream 3 (used by SDIO) onto DMA2 Stream 0 & Stream 5
#undef STM32_SPI_SPI1_RX_DMA_STREAM
#define STM32_SPI_SPI1_RX_DMA_STREAM        STM32_DMA_STREAM_ID(2, 0)

#undef STM32_SPI_SPI1_TX_DMA_STREAM
#define STM32_SPI_SPI1_TX_DMA_STREAM        STM32_DMA_STREAM_ID(2, 5)
