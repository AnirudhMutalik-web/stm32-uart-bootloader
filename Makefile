.RECIPEPREFIX = >
BUILD   := build
CC      := arm-none-eabi-gcc
OBJCOPY := arm-none-eabi-objcopy
SIZE    := arm-none-eabi-size

CFLAGS  := -mcpu=cortex-m3 -mthumb -Os -g -ffreestanding -ffunction-sections -fdata-sections \
           -std=c11 -Wall -Wextra -Werror -Wconversion -Icommon
LDFLAGS := -nostartfiles -Wl,--gc-sections

COMMON  := startup/startup_stm32f103.c common/rcc.c common/gpio.c common/systick.c

.PHONY: app clean
app: $(BUILD)/app.bin

$(BUILD)/app.elf: app/main.c $(COMMON) linker/app.ld | $(BUILD)
> $(CC) $(CFLAGS) $(LDFLAGS) -Wl,-T,linker/app.ld -Wl,-Map=$(BUILD)/app.map -o $@ app/main.c $(COMMON)
> $(SIZE) $@

$(BUILD)/%.bin: $(BUILD)/%.elf
> $(OBJCOPY) -O binary $< $@

$(BUILD):
> mkdir -p $@

clean:
> rm -rf $(BUILD)

BOOT_SRC := bootloader/main.c startup/startup_stm32f103.c common/gpio.c common/systick.c \
            common/uart.c common/ringbuf.c common/crc32.c common/image.c common/flash.c common/flag.c common/proto.c

.PHONY: boot
boot: $(BUILD)/boot.bin

$(BUILD)/boot.elf: $(BOOT_SRC) linker/bootloader.ld | $(BUILD)
> $(CC) $(CFLAGS) $(LDFLAGS) -Wl,-T,linker/bootloader.ld -Wl,-Map=$(BUILD)/boot.map -o $@ $(BOOT_SRC)
> $(SIZE) $@

FT_SRC := bootloader/flashtest.c startup/startup_stm32f103.c common/gpio.c common/systick.c \
          common/uart.c common/ringbuf.c common/flash.c

.PHONY: flashtest
flashtest: $(BUILD)/flashtest.bin

$(BUILD)/flashtest.elf: $(FT_SRC) linker/bootloader.ld | $(BUILD)
> $(CC) $(CFLAGS) $(LDFLAGS) -Wl,-T,linker/bootloader.ld -Wl,-Map=$(BUILD)/flashtest.map -o $@ $(FT_SRC)
> $(SIZE) $@

CT_SRC := bootloader/crctest.c startup/startup_stm32f103.c common/gpio.c common/systick.c \
          common/uart.c common/ringbuf.c common/crc32.c

.PHONY: crctest
crctest: $(BUILD)/crctest.bin

$(BUILD)/crctest.elf: $(CT_SRC) linker/bootloader.ld | $(BUILD)
> $(CC) $(CFLAGS) $(LDFLAGS) -Wl,-T,linker/bootloader.ld -Wl,-Map=$(BUILD)/crctest.map -o $@ $(CT_SRC)
> $(SIZE) $@

PT_SRC := bootloader/pingtest.c startup/startup_stm32f103.c common/rcc.c common/gpio.c common/systick.c \
          common/uart.c common/ringbuf.c common/crc32.c common/proto.c

.PHONY: pingtest
pingtest: $(BUILD)/pingtest.bin

$(BUILD)/pingtest.elf: $(PT_SRC) linker/bootloader.ld | $(BUILD)
> $(CC) $(CFLAGS) $(LDFLAGS) -Wl,-T,linker/bootloader.ld -Wl,-Map=$(BUILD)/pingtest.map -o $@ $(PT_SRC)
> $(SIZE) $@
