# Firmware esclavo TacMag para CH32V203C8T6 (D6: 64 KB flash, 20 KB RAM).
# Requiere en tools/ (fuera de git, ver README.md):
#   tools/riscv-gcc/       xPack riscv-none-elf-gcc
#   tools/ch32v20x-sdk/    SDK oficial openwch/ch32v20x
ROOT := ../../..
SDK  := $(ROOT)/tools/ch32v20x-sdk/EVT/EXAM
TC   := $(ROOT)/tools/riscv-gcc/bin/riscv-none-elf-
CC   := $(TC)gcc
OBJCOPY := $(TC)objcopy
SIZE := $(TC)size

BUILD := build
TARGET := $(BUILD)/tacmag_slave
ifeq ($(USB),1)
USB_MA ?= 0
BUILD := build/usb-$(USB_MA)
TARGET := $(BUILD)/tacmag_usb
CDC := $(SDK)/USB/USBFS/DEVICE/SimulateCDC/User
endif
CFLAGS := -march=rv32imac_zicsr_zifencei -mabi=ilp32 -msmall-data-limit=8 \
          -mno-save-restore -Os -std=gnu99 -Wall -Wextra \
          -ffunction-sections -fdata-sections -fno-common \
          -DTACMAG_TARGET_CH32V203 -DCH32V20x_D6 \
          -I.. -I../../common -I. \
          -I$(SDK)/SRC/Peripheral/inc -I$(SDK)/SRC/Core \
          -I$(SDK)/USART/USART_HalfDuplex/User
LDFLAGS := -march=rv32imac_zicsr_zifencei -mabi=ilp32 -nostartfiles \
           -T$(SDK)/SRC/Ld/Link.ld -Wl,--gc-sections \
           -Wl,-Map=$(TARGET).map -specs=nano.specs -specs=nosys.specs

SRCS := ../main_ch32v203.c ../hal_ch32v203.c ../tacmag_node.c \
        ../tacmag_light.c ../tacmag_touch.c ../tacmag_idle.c \
        ../../common/tacmag_protocol.c \
        $(SDK)/SRC/Core/core_riscv.c \
        $(SDK)/USART/USART_HalfDuplex/User/system_ch32v20x.c \
        $(SDK)/SRC/Peripheral/src/ch32v20x_gpio.c \
        $(SDK)/SRC/Peripheral/src/ch32v20x_usart.c \
        $(SDK)/SRC/Peripheral/src/ch32v20x_adc.c \
        $(SDK)/SRC/Peripheral/src/ch32v20x_rcc.c \
        $(SDK)/SRC/Peripheral/src/ch32v20x_iwdg.c \
        $(SDK)/SRC/Peripheral/src/ch32v20x_dbgmcu.c \
        $(SDK)/SRC/Peripheral/src/ch32v20x_misc.c
ASM  := $(SDK)/SRC/Startup/startup_ch32v20x_D6.S
ifeq ($(USB),1)
CFLAGS += -DTACMAG_USB_GATEWAY -DTACMAG_ENABLE_ECO_CLOCK=0 -DTACMAG_ENABLE_SLEEP=0 \
          -DUSB_NET_MA=$(USB_MA) -I$(CDC)/USB_Device -I$(CDC)/UART -I$(SDK)/SRC/Debug
SRCS += usb_gateway.c $(CDC)/USB_Device/usb_desc.c
endif
OBJS := $(addprefix $(BUILD)/,$(notdir $(SRCS:.c=.o))) $(BUILD)/startup.o
ifeq ($(USB),1)
OBJS += $(BUILD)/cdc.o
endif
vpath %.c $(sort $(dir $(SRCS)))

all: $(TARGET).elf $(TARGET).bin $(TARGET).hex
	$(SIZE) $(TARGET).elf

# GCC estándar usa el atributo machine. No modificar el SDK de WCH.
ifeq ($(USB),1)
$(BUILD)/cdc.o: $(CDC)/USB_Device/ch32v20x_usbfs_device.c | $(BUILD)
	sed 's/WCH-Interrupt-fast/machine/g' $< > $(BUILD)/cdc.c
	$(CC) $(CFLAGS) -c $(BUILD)/cdc.c -o $@
endif

$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/startup.o: $(ASM) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $@

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex $< $@

clean:
	rm -rf build

.PHONY: all clean
