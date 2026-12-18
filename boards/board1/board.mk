ifneq ($(PROJECT_CPU),simulator)
#include $(PROJECT_DIR)/hw_layer/drivers/flash/w25q/w25q_single_spi.mk
BOARDCPPSRC += \
    $(BOARD_DIR)/board_configuration.cpp
#    $(BOARD_DIR)/sd.cpp 
#LDFLAGS += -Wl,--wrap=sdc_lld_is_card_inserted
#    $(BOARD_DIR)/board_storage.cpp
BOARDINC += $(BOARD_DIR)
DDEFS += -DLED_CRITICAL_ERROR_BRAIN_PIN=Gpio::Unassigned
DDEFS += -DEFI_STORAGE_MFS=FALSE
DDEFS += -DEFI_STORAGE_INT_FLASH=TRUE
DDEFS += -DEFI_I2C_SUPPORT=FALSE
DDEFS += -DSKIP_CAN2_INIT=TRUE
DDEFS += -DEFI_BLUETOOTH=FALSE
DDEFS += -DEFI_PCA9685=FALSE
#USE_OPT += -Wl,--wrap=sdc_lld_is_write_protected -Wl,--wrap=sdc_lld_write
#USE_OPT += -Wl,--wrap=sdc_lld_is_write_protected -Wl,--wrap=disk_write -Wl,--wrap=sdc_lld_wait_transaction_end
#DDEFS += -DEFI_SDC_DEVICE=SDCD1
#DDEFS += -DHAL_USE_SDC=TRUE
#DDEFS += -DSTM32_SDC_USE_SDIO1=TRUE
#DDEFS += -DEFI_HPFP=FALSE
#DDEFS += -DEFI_MAIN_RELAY_CONTROL=FALSE
#DDEFS += -DEFI_WIDEBAND_FIRMWARE_UPDATE=FALSE
#DDEFS += -DEFI_VVT_CONTROL=FALSE
#DDEFS += -DEFI_ALTERNATOR_CONTROL=FALSE
#DDEFS += -DEFI_TCU=FALSE
#DDEFS += -DEFI_ELECTRONIC_THROTTLE_BODY=FALSE
#DDEFS += -DEFI_BLUETOOTH=FALSE
#DDEFS += -DEFI_NMEA=FALSE
#DDEFS += -DEFI_MAX_31855=FALSE
#DDEFS += -DEFI_CJ125=FALSE
#DDEFS += -DEFI_LUA=FALSE
#USE_OPT += -Wl,--wrap=sdc_lld_is_write_protected -Wl,--wrap=disk_write
endif
