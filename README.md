# TestOS

An experimental, from-scratch x86_64 operating system. This repository is the sandbox: prototypes can be replaced, redesigned, or discarded without touching the separate CarsonOS projects.

## Current milestone: experimental graphical desktop

TestOS boots through GRUB 2 using Multiboot2. The assembly bootstrap switches from 32-bit protected mode into 64-bit long mode and identity-maps the first 4 GiB using 2 MiB pages. GRUB is asked for a 1024x768x32 RGB framebuffer.

The freestanding C kernel draws a procedural purple night-sky, moon, mountain, and lake wallpaper directly into the framebuffer. No external wallpaper file, network connection, or runtime asset download is needed.

The first debug desktop includes:
- A terminal window and an About TestOS window.
- A simple window manager with focus/raise, title-bar dragging, resizing, minimize, maximize/restore, and close controls.
- A taskbar that can restore open windows.
- Basic PS/2 mouse and keyboard input.
- A deliberately tiny shell input demo (help and echo-style display); most commands are placeholders while the desktop and input path are tested.
- COM1 serial messages for automated boot validation.

This is a debug milestone, not a stable desktop. Expect bugs, missing features, and rough edges. The framebuffer path currently expects a 32-bit RGB mode and a framebuffer address within the first 4 GiB.

## Build requirements

On Debian/Ubuntu:

    sudo apt update
    sudo apt install build-essential binutils grub-pc-bin grub-common xorriso mtools qemu-system-x86

## Build and run

    make check
    make iso
    make run

The ISO is written to build/testos.iso. Use a VirtualBox VM configured as Other/Unknown (64-bit), with at least 512 MiB RAM. Start with EFI disabled. Attach the ISO as an optical disk and boot.

GitHub Actions builds the ISO and runs a headless QEMU boot smoke test. The workflow uploads the ISO and serial log as artifacts.

## Layout

- boot/boot.S — Multiboot2 framebuffer request, page tables, and long-mode transition.
- kernel/main.c — framebuffer renderer, procedural wallpaper, window manager, PS/2 input, and shell input demo.
- grub/grub.cfg — graphical GRUB menu and kernel entry.
- linker.ld — kernel ELF layout.
- Makefile — build, validation, ISO, and emulator targets.
- .github/workflows/build.yml — CI build and QEMU smoke test.

## Scope and safety

TestOS is experimental. Test it in VirtualBox or QEMU first, not on a physical machine or a disk containing data you care about. Networking, Wi-Fi, persistent storage, and a general-purpose memory manager are intentionally out of scope.
