CC        := cc
CFLAGS    := -std=c11 \
             -Wall -Wextra -Wpedantic \
             -O3 \
             -flto \
             -fomit-frame-pointer \
						 -ffast-math \
						 -fno-math-errno \
						 -funroll-loops \
						 -ffp-contract=fast \
             -march=native -mtune=native \
             $(shell pkg-config --cflags sdl3)
LDFLAGS   := -lm $(shell pkg-config --libs sdl3)

SRC       := ./main.c
TARGET    := ./breakdown

all: $(TARGET)

$(TARGET): $(SRC)
	@$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	@rm -f $(TARGET)

.PHONY: all clean
