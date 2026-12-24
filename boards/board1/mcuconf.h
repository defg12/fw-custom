#pragma once

#include_next "mcuconf.h"

// SDIO settings (uses DMA2 Stream 3)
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

// SPI1 settings (RX on DMA2 Stream 2, TX moved to DMA2 Stream 5 to avoid SDIO collision)
#undef STM32_SPI_USE_SPI1
#define STM32_SPI_USE_SPI1                  TRUE

#undef STM32_SPI_SPI1_RX_DMA_STREAM
#define STM32_SPI_SPI1_RX_DMA_STREAM        STM32_DMA_STREAM_ID(2, 2)

#undef STM32_SPI_SPI1_TX_DMA_STREAM
#define STM32_SPI_SPI1_TX_DMA_STREAM        STM32_DMA_STREAM_ID(2, 5)
