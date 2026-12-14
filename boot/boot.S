/* TestOS x86_64 bootstrap: GRUB enters in 32-bit protected mode. */
.set MB2_MAGIC, 0xe85250d6
.set MB2_ARCH, 0
.set MB2_HEADER_LEN, mb2_header_end - mb2_header
.set MB2_CHECKSUM, -(MB2_MAGIC + MB2_ARCH + MB2_HEADER_LEN)

/* GRUB must find this header within the first 32 KiB of the image. */
.section .multiboot,"a"
.align 8
mb2_header:
    .long MB2_MAGIC
    .long MB2_ARCH
    .long MB2_HEADER_LEN
    .long MB2_CHECKSUM
    /* Required end tag. */
    .short 0
    .short 0
    .long 8
mb2_header_end:

.section .text
.code32
.global _start
.type _start, @function
.extern kernel_main

_start:
    cli
    cld
    movl $stack_top, %esp

    /* Preserve Multiboot2 registers for the C entry point. */
    movl %eax, boot_magic
    movl %ebx, boot_info

    /* Identity-map the first 1 GiB using 2 MiB pages. */
    movl $pml4_table, %edi
    xorl %eax, %eax
    movl $(4096 * 3 / 4), %ecx
    rep stosl

    movl $pdpt_table, %eax
    orl $0x003, %eax
    movl %eax, pml4_table
    movl $pd_table, %eax
    orl $0x003, %eax
    movl %eax, pdpt_table

    movl $pd_table, %edi
    movl $0x00000083, %eax
    movl $512, %ecx
1:
    movl %eax, (%edi)
    movl $0, 4(%edi)
    addl $0x00200000, %eax
    addl $8, %edi
    loop 1b

    /* Enable PAE, load the page tables, then enable long mode + paging. */
    movl %cr4, %eax
    orl $(1 << 5), %eax
    movl %eax, %cr4
    movl $pml4_table, %eax
    movl %eax, %cr3

    movl $0xC0000080, %ecx
    rdmsr
    orl $(1 << 8), %eax
    wrmsr

    lgdt gdt64_pointer
    movl %cr0, %eax
    orl $(1 << 31), %eax
    movl %eax, %cr0

    ljmp $0x08, $long_mode_start

.code64
long_mode_start:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    xorw %ax, %ax
    movw %ax, %fs
    movw %ax, %gs

    movq $stack_top, %rsp
    andq $-16, %rsp

    movl boot_magic(%rip), %edi
    movl boot_info(%rip), %esi
    call kernel_main

2:
    cli
    hlt
    jmp 2b

.align 8
gdt64:
    .quad 0x0000000000000000
    .quad 0x00AF9A000000FFFF
    .quad 0x00CF92000000FFFF
gdt64_end:
gdt64_pointer:
    .word gdt64_end - gdt64 - 1
    .long gdt64

.section .bss
.align 8
boot_magic:
    .skip 4
boot_info:
    .skip 4

.align 4096
pml4_table:
    .skip 4096
.align 4096
pdpt_table:
    .skip 4096
.align 4096
pd_table:
    .skip 4096

.align 16
stack_bottom:
    .skip 16384
stack_top:

.section .note.GNU-stack,"",@progbits
