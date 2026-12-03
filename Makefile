CC       ?= gcc
MODE     ?= debug
CPPFLAGS += -Iinclude -Igenerated
CFLAGS   += -std=c11 -Wall -Wextra -Wpedantic
LDLIBS   += -lm

ifeq ($(MODE),debug)
	CFLAGS += -Og -g3 \
						-fno-omit-frame-pointer
else ifeq ($(MODE),release)
	CFLAGS  += -O3 \
						 -DNDEBUG \
						 -flto \
						 -fomit-frame-pointer \
						 -ffast-math \
						 -fno-math-errno \
						 -funroll-loops \
						 -ffp-contract=fast \
						 -march=native -mtune=native
	LDFLAGS += -flto
else
	$(error invalid MODE $(MODE), use `debug` or `release`.)
endif

SRC_DIR   := src
BUILD_DIR := build/$(MODE)

SRCS      := $(wildcard $(SRC_DIR)/*.c)
OBJS      := $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)
DEPS      := $(OBJS:.o=.d)

TARGET    ?= $(BUILD_DIR)/breakdown

all: $(TARGET)

$(TARGET): $(OBJS) | $(BUILD_DIR)
	@$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	@$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c -o $@ $<

$(BUILD_DIR):
	@mkdir -p $@

-include $(DEPS)

clean:
	@rm -rf $(BUILD_DIR)

.PHONY: all clean
