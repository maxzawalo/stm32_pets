# Имя итогового файла прошивки
PROJECT = sd_card_reader_f103

# Пути к библиотекам
OPENCM3_DIR  = ../libopencm3
FREERTOS_DIR = ../rtos/FreeRTOS-Kernel

# Папки проекта
SRC_DIR   = src
INC_DIR   = inc
BUILD_DIR = build
DEST_DIR = /mnt/PRJ/$(PROJECT)

# Тулчейн ARM GCC
PREFIX  = arm-none-eabi-
CC      = $(PREFIX)gcc
OBJCOPY = $(PREFIX)objcopy
OBJDUMP = $(PREFIX)objdump
SIZE    = $(PREFIX)size

# Целевой микроконтроллер (STM32F103C8T6 - Cortex-M3)
ARCH_FLAGS = -mcpu=cortex-m3 -mthumb -msoft-float

# Исходные файлы проекта
SRCS = \
	$(SRC_DIR)/main.c \
	$(SRC_DIR)/sd_spi.c \
	$(SRC_DIR)/uart_io.c \
	$(SRC_DIR)/font5x7.c \
	$(SRC_DIR)/ili9341.c \
	$(SRC_DIR)/board_io.c \
	$(SRC_DIR)/file_menu.c \
	$(SRC_DIR)/text_utils.c \
	$(SRC_DIR)/freertos_port.c \
	$(SRC_DIR)/fatfs/ff.c \
	$(SRC_DIR)/fatfs/diskio.c 


FREERTOS_SRCS = \
	$(FREERTOS_DIR)/tasks.c \
	$(FREERTOS_DIR)/queue.c \
	$(FREERTOS_DIR)/list.c \
	$(FREERTOS_DIR)/timers.c \
	$(FREERTOS_DIR)/portable/MemMang/heap_4.c

ALL_SRCS = $(SRCS) $(FREERTOS_SRCS)

# Объектные файлы: заменяем ../ на _/, чтобы все .o складывались строго внутрь build/
OBJS = $(addprefix $(BUILD_DIR)/, $(subst ../,_/,$(ALL_SRCS:.c=.o)))
DEPS = $(OBJS:.o=.d)

# Пути поиска заголовочных файлов (.h)
INCLUDES = \
	-I$(INC_DIR) \
	-I$(SRC_DIR)/fatfs \
	-I$(OPENCM3_DIR)/include \
	-I$(FREERTOS_DIR)/include \
	-I$(FREERTOS_DIR)/portable/GCC/ARM_CM3

# Макросы для libopencm3
DEFINES = -DSTM32F1

# Карта подмены путей для DWARF (относительно корня проекта, куда кладется .elf)
DEBUG_MAP = \
	-fdebug-prefix-map=$(CURDIR)=. \
	-fdebug-prefix-map=$(abspath $(FREERTOS_DIR))=$(FREERTOS_DIR) \
	-fdebug-prefix-map=$(abspath $(OPENCM3_DIR))=$(OPENCM3_DIR)

# Флаги компиляции
CFLAGS = $(ARCH_FLAGS) $(DEFINES) $(INCLUDES) \
	-std=gnu11 -Og -gdwarf-2 \
	$(DEBUG_MAP) \
	-Wall -Wextra -Wshadow -Wredundant-decls \
	-fno-common -ffunction-sections -fdata-sections \
	-MMD -MP \
	-Ifatfs -Isrc

# Флаги линковщика:
# -Wl,--undefined=vector_table не дает --gc-sections выкинуть таблицу векторов libopencm3
LDSCRIPT = stm32f103c8.ld
LDFLAGS = $(ARCH_FLAGS) \
	--specs=nano.specs \
	--specs=nosys.specs \
	-T$(LDSCRIPT) \
	-L$(OPENCM3_DIR)/lib \
	-nostartfiles \
	-Wl,--gc-sections \
	-Wl,--undefined=vector_table \
	-Wl,-Map=$(BUILD_DIR)/$(PROJECT).map

LDLIBS = -lopencm3_stm32f1 -lm -lc -lgcc -lnosys

# ================= ЦЕЛИ СБОРКИ =================

.PHONY: all clean flash lib

all: $(BUILD_DIR)/$(PROJECT).bin $(BUILD_DIR)/$(PROJECT).hex
	@echo "=== Сборка завершена ==="
	$(SIZE) $(BUILD_DIR)/$(PROJECT).elf
	@mkdir -p $(DEST_DIR)/src $(DEST_DIR)/inc
	cp -f $(BUILD_DIR)/$(PROJECT).elf $(DEST_DIR)/
	cp -f $(BUILD_DIR)/$(PROJECT).hex $(DEST_DIR)/
	cp -rf $(SRC_DIR)/* $(DEST_DIR)/src/
	cp -rf $(INC_DIR)/* $(DEST_DIR)/inc/
	@echo "=== Проект собран в $(DEST_DIR)/ ==="



# Предварительная сборка libopencm3 (выполняется один раз: make lib)
lib:
	$(MAKE) -C $(OPENCM3_DIR) TARGETS=stm32/f1

# Линковка ELF
$(BUILD_DIR)/$(PROJECT).elf: $(OBJS) $(LDSCRIPT)
	@mkdir -p $(dir $@)
	$(CC) $(LDFLAGS) $(OBJS) $(LDLIBS) -o $@

# Генерация BIN и HEX
$(BUILD_DIR)/$(PROJECT).bin: $(BUILD_DIR)/$(PROJECT).elf
	$(OBJCOPY) -O binary $< $@

$(BUILD_DIR)/$(PROJECT).hex: $(BUILD_DIR)/$(PROJECT).elf
	$(OBJCOPY) -O ihex $< $@

# Компиляция файлов из текущей папки проекта (src/...)
$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $(abspath $<) -o $@

# Компиляция файлов из родительских папок (../rtos/...)
$(BUILD_DIR)/_/%.o: ../%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $(abspath $<) -o $@

# Прошивка через ST-Link
flash: $(BUILD_DIR)/$(PROJECT).bin
	st-flash --reset write $(BUILD_DIR)/$(PROJECT).bin 0x08000000

clean:
	rm -rf $(BUILD_DIR) $(PROJECT).elf $(PROJECT).hex

-include $(DEPS)