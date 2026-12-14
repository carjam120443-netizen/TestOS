#include <stddef.h>
#include <stdint.h>

#define MULTIBOOT2_BOOT_MAGIC 0x36d76289u
#define COM1 0x3F8u
#define VGA_TEXT ((volatile uint16_t *)0xB8000)
#define VGA_WIDTH 80u
#define VGA_HEIGHT 25u

static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void serial_init(void) {
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x03); /* 38400 baud divisor */
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03); /* 8 data bits, no parity, one stop bit */
    outb(COM1 + 2, 0xC7);
    outb(COM1 + 4, 0x0B);
}

static void serial_putc(char c) {
    while ((inb(COM1 + 5) & 0x20u) == 0u) {
        __asm__ volatile ("pause");
    }
    outb(COM1, (uint8_t)c);
}

static void serial_write(const char *text) {
    while (*text != '\0') {
        if (*text == '\n') serial_putc('\r');
        serial_putc(*text++);
    }
}

static void vga_write(const char *text, uint8_t color) {
    static size_t row = 0;
    static size_t column = 0;

    while (*text != '\0') {
        char c = *text++;
        if (c == '\n') {
            column = 0;
            if (++row >= VGA_HEIGHT) row = 0;
            continue;
        }
        VGA_TEXT[row * VGA_WIDTH + column] =
            (uint16_t)((uint8_t)c | ((uint16_t)color << 8));
        if (++column >= VGA_WIDTH) {
            column = 0;
            if (++row >= VGA_HEIGHT) row = 0;
        }
    }
}

static void write_both(const char *text) {
    serial_write(text);
    vga_write(text, 0x0F);
}

void kernel_main(uint32_t boot_magic, uint32_t multiboot_info_address) {
    serial_init();

    write_both("\n");
    write_both("TestOS x86_64\n");
    write_both("------------------------------\n");

    if (boot_magic == MULTIBOOT2_BOOT_MAGIC) {
        write_both("Multiboot2 handoff received.\n");
    } else {
        write_both("WARNING: unexpected boot protocol magic.\n");
    }

    write_both("Long mode initialized.\n");
    write_both("Identity-mapped first 1 GiB.\n");
    write_both("Kernel initialized.\n");
    write_both("Welcome to the experiment.\n");
    write_both("testos:> ");

    (void)multiboot_info_address;

    for (;;) {
        __asm__ volatile ("hlt");
    }
}
