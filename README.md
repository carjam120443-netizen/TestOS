# TestOS

An experimental, from-scratch x86_64 operating system. This repository is the
sandbox: prototypes can be replaced, redesigned, or discarded without touching
the separate CarsonOS projects.

## Current milestone: first kernel boot

TestOS currently uses GRUB 2 as a temporary Multiboot2 loader. The kernel itself
is freestanding C plus x86 assembly. The entry stub builds minimal identity
page tables, enables long mode, and transfers control to the C kernel.

The first kernel milestone prints its startup banner to the VGA text buffer and
COM1 serial port, then halts. Serial output is especially useful in VirtualBox
and QEMU because it remains available even when a graphical display is awkward.

## Build requirements

On a Debian/Ubuntu build machine, install the build tools once:

```sh
sudo apt update
sudo apt install build-essential binutils grub-pc-bin grub-common xorriso qemu-system-x86
```

The OS image itself does not need an internet connection. After the build tools
are installed, compilation and ISO creation are local.

## Build and run

From the repository root:

```sh
make check
make iso
make run
```

The ISO is written to `build/testos.iso`. Attach it to a new VirtualBox VM
configured as a 64-bit PC with at least 512 MiB RAM. Start with EFI disabled
(the initial GRUB setup is BIOS/Multiboot2); UEFI support can be added as a
separate boot path later.

For VirtualBox serial output, configure a serial port as COM1 and connect it
to a host pipe or file. QEMU's `make run` target sends COM1 output to the
terminal automatically.

## Layout

- `boot/boot.S` — Multiboot2 header and 32-bit-to-64-bit transition.
- `kernel/main.c` — freestanding kernel entry, serial output, and VGA text.
- `grub/grub.cfg` — temporary boot menu.
- `linker.ld` — kernel ELF layout.
- `Makefile` — build, validation, ISO, and emulator targets.

## Scope and safety

This is experimental code. Test it in an emulator first, not on a physical
machine or a disk containing data you care about. The initial memory map is a
deliberately simple 1 GiB identity map, not a general-purpose memory manager.
