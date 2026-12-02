# Holly clean-room Dreamcast boot ROM. See README.md for the rules and the
# source log.
CROSS   ?= sh4-linux-gnu-
CC      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
VERSION ?= 0.0.0-dev

CFLAGS  := -ml -m4-nofpu -O2 -ffreestanding -fno-builtin -nostdlib \
           -fno-pic -fno-common -Wall -Wextra -Werror -std=c11 \
           -DBOOTROM_VERSION='"$(VERSION)"'
ASFLAGS := -ml -m4-nofpu
LDFLAGS := -ml -m4-nofpu -nostdlib -nostartfiles -static -Wl,--build-id=none -T rom.ld

SRCS := src/start.S src/main.c src/serial.c src/video.c src/font.c \
        src/gdrom.c src/iso9660.c src/util.c src/syscalls.c src/syscall_entry.S
OBJS := $(patsubst src/%,build/%.o,$(SRCS))

all: build/holly-bootrom.bin

build/%.c.o: src/%.c src/*.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/%.S.o: src/%.S | build
	$(CC) $(ASFLAGS) -c $< -o $@
build:
	mkdir -p build

build/holly-bootrom.elf: $(OBJS) rom.ld
	$(CC) $(LDFLAGS) $(OBJS) -lgcc -o $@

# The ROM chip is 2 MiB; pad with 0xFF like an erased part.
build/holly-bootrom.bin: build/holly-bootrom.elf
	$(OBJCOPY) -O binary --pad-to 0x80200000 --gap-fill 0xff $< $@
	@test $$(stat -c %s $@) -eq 2097152 || (echo "ROM is not 2 MiB" && false)

clean:
	rm -rf build
.PHONY: all clean
