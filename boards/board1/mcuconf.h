#pragma once

#include_next "mcuconf.h"

// Override SDIO settings after base definitions
#undef STM32_SDC_USE_SDIO
#define STM32_SDC_USE_SDIO                  TRUE

// 2. Free DMA2_Stream6 from any UART/Timer peripherals that might claim it
#undef STM32_UART_USE_USART6
#define STM32_UART_USE_USART6               FALSE

//#undef STM32_SERIAL_USE_USART6
//#define STM32_SERIAL_USE_USART6             FALSE

#undef STM32_TIM_TIM1_UP_DMA_STREAM
#define STM32_TIM_TIM1_UP_DMA_STREAM        STM32_DMA_STREAM_ID(2, 5)
  
#undef STM32_SDC_SDIO_DMA_STREAM
#define STM32_SDC_SDIO_DMA_STREAM           STM32_DMA_STREAM_ID(2, 6)

#undef STM32_SDC_SDIO_DMA_PRIORITY
#define STM32_SDC_SDIO_DMA_PRIORITY         3

#undef STM32_SDC_SDIO_4BIT
#define STM32_SDC_SDIO_4BIT                 FALSE
  
#undef STM32_ADC_ADC1_DMA_PRIORITY
#define STM32_ADC_ADC1_DMA_PRIORITY         1 

#undef STM32_SDC_WRITE_TIMEOUT_MS
#define STM32_SDC_WRITE_TIMEOUT_MS          2000ULL

#undef STM32_SDC_READ_TIMEOUT_MS
#define STM32_SDC_READ_TIMEOUT_MS           1000ULL

  
//#undef STM32_SDC_SDIO_DMA_PRIORITY
//#define STM32_SDC_SDIO_DMA_PRIORITY         3

//#undef STM32_SDC_SDIO_IRQ_PRIORITY
//#define STM32_SDC_SDIO_IRQ_PRIORITY         9

//#undef STM32_SDC_SDIO_DMA_STREAM
//#define STM32_SDC_SDIO_DMA_STREAM           STM32_DMA_STREAM_ID(2, 6)

//#undef STM32_SDC_SDIO_4BIT
//#define STM32_SDC_SDIO_4BIT                 FALSE

//#undef STM32_SDC_SDIO_UNALIGNED_SUPPORT
//#define STM32_SDC_SDIO_UNALIGNED_SUPPORT    TRUE
