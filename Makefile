CC := gcc
LD := ld
GRUB_FILE := grub-file
GRUB_MKRESCUE := grub-mkrescue
QEMU := qemu-system-x86_64

BUILD := build
ISO_ROOT := $(BUILD)/iso
KERNEL := $(BUILD)/testos.elf
ISO := $(BUILD)/testos.iso

CFLAGS := -std=gnu11 -O2 -Wall -Wextra -Werror -ffreestanding \
          -fno-stack-protector -fno-pic -fno-pie -fno-builtin \
          -m64 -mno-red-zone -mcmodel=kernel
ASFLAGS := -m64 -ffreestanding -fno-pic -fno-pie
LDFLAGS := -nostdlib -z max-page-size=0x1000 -T linker.ld

.PHONY: all iso run debug check clean

all: iso

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/boot.o: boot/boot.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/main.o: kernel/main.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(KERNEL): $(BUILD)/boot.o $(BUILD)/main.o linker.ld
	$(LD) $(LDFLAGS) -o $@ $(BUILD)/boot.o $(BUILD)/main.o

check: $(KERNEL)
	$(GRUB_FILE) --is-x86-multiboot2 $(KERNEL)
	@echo "Multiboot2 kernel header: OK"

$(ISO): $(KERNEL) grub/grub.cfg
	mkdir -p $(ISO_ROOT)/boot/grub
	cp $(KERNEL) $(ISO_ROOT)/boot/testos.elf
	cp grub/grub.cfg $(ISO_ROOT)/boot/grub/grub.cfg
	$(GRUB_MKRESCUE) -o $@ $(ISO_ROOT)

iso: $(ISO)
	@echo "Built $(ISO)"

run: $(ISO)
	$(QEMU) -cdrom $(ISO) -m 512M -serial stdio

debug: $(ISO)
	$(QEMU) -cdrom $(ISO) -m 512M -serial stdio -no-reboot -no-shutdown -d int,cpu_reset

clean:
	rm -rf $(BUILD)
