.DEFAULT_GOAL = all
.DELETE_ON_ERROR:

CC          = gcc
SHDC       ?= sokol-shdc
BUILD      ?= debug
CPPFLAGS   ?= -Iinclude -Igenerated
CFLAGS     ?= -std=c23 -Wall -Wextra
LDFLAGS    ?=
LDLIBS     ?=
SHDCFLAGS  ?= --slang glsl430:metal_macos:hlsl5

PLATFORM ?= windows
ifeq ($(PLATFORM),windows)
	CFLAGS += -DSOKOL_D3D11 -mwin32
	LDLIBS += -lkernel32 -luser32 -lgdi32 -lshell32 -ld3d11 -ldxgi
	SHDCFLAGS ?= --slang hlsl5
else ifeq ($(PLATFORM),darwin)
	CFLAGS  += -DSOKOL_METAL -x objective-c
	LDLIBS  += -framework Cocoa \
						 -framework QuartzCore \
						 -framework Metal \
						 -framework MetalKit \
						 -framework AudioToolbox
	SHDCFLAGS ?= --slang metal_macos
else ifeq ($(PLATFORM),linux)
	CPPFLAGS  += -D_GNU_SOURCE
	CFLAGS    += -DSOKOL_GLCORE -pthread
	LDFLAGS   += -pthread
	LDLIBS    += -lX11 -lXi -lXcursor -lGL -ldl -lm
	SHDCFLAGS ?= --slang glsl430
endif

ifeq ($(BUILD),debug)
	CFLAGS  += -Og -g3 \
						-fno-omit-frame-pointer \
						-Werror
	LDFLAGS += -fsanitize=address,undefined
else ifeq ($(BUILD),release)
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
	$(error invalid BUILD $(BUILD), use `debug` or `release`.)
endif

SRC_DIR       := src
BUILD_DIR     := build/$(BUILD)
SHADER_DIR    := shaders
GENERATED_DIR := generated

SRCS := $(wildcard $(SRC_DIR)/*.c)
OBJS := $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)
DEPS := $(OBJS:.o=.d)

SHADERS        := ${wildcard $(SHADER_DIR)/*.glsl}
SHADER_HEADERS := $(SHADERS:$(SHADER_DIR)/%.glsl=$(GENERATED_DIR)/%.glsl.h)

TARGET    ?= $(BUILD_DIR)/breakdown

all: $(TARGET)

$(TARGET): $(OBJS) | $(BUILD_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c -o $@ $<

$(GENERATED_DIR)/%.glsl.h: $(SHADER_DIR)/%.glsl | $(GENERATED_DIR)
	$(SHDC) --input $< --output $@ $(SHDCFLAGS)

$(GENERATED_DIR):
	mkdir -p $@

$(OBJS): | $(SHADER_HEADERS)

$(BUILD_DIR):
	mkdir -p $@

-include $(DEPS)

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all clean
