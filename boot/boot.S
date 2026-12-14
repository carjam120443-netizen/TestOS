/* TestOS: Multiboot2 bootstrap, 32-bit protected mode to x86_64. */
.set MB2_MAGIC, 0xe85250d6
.set MB2_ARCH, 0
.set MB2_HEADER_LEN, mb2_header_end - mb2_header
.set MB2_CHECKSUM, -(MB2_MAGIC + MB2_ARCH + MB2_HEADER_LEN)

.section .multiboot,"a"
.align 8
mb2_header:
    .long MB2_MAGIC
    .long MB2_ARCH
    .long MB2_HEADER_LEN
    .long MB2_CHECKSUM
    /* Request a 1024x768x32 framebuffer from GRUB. */
    .short 5
    .short 0
    .long 20
    .long 1024
    .long 768
    .long 32
    .align 8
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
    movl %eax, boot_magic
    movl %ebx, boot_info

    /* Four page directories identity-map the first 4 GiB with 2 MiB pages. */
    movl $pml4_table, %edi
    xorl %eax, %eax
    movl $(4096*3/4), %ecx
    rep stosl
    movl $pdpt_table, %eax
    orl $0x003, %eax
    movl %eax, pml4_table

    movl $pd0, %eax
    orl $0x003, %eax
    movl %eax, pdpt_table
    movl $pd1, %eax
    orl $0x003, %eax
    movl %eax, pdpt_table+8
    movl $pd2, %eax
    orl $0x003, %eax
    movl %eax, pdpt_table+16
    movl $pd3, %eax
    orl $0x003, %eax
    movl %eax, pdpt_table+24

    movl $pd0, %edi
    movl $0x00000083, %eax
    movl $2048, %ecx
1:
    movl %eax, (%edi)
    movl $0, 4(%edi)
    addl $0x00200000, %eax
    addl $8, %edi
    loop 1b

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
    .quad 0
    .quad 0x00AF9A000000FFFF
    .quad 0x00CF92000000FFFF
gdt64_end:
gdt64_pointer:
    .word gdt64_end-gdt64-1
    .long gdt64

.section .bss
.align 8
boot_magic: .skip 4
boot_info: .skip 4
.align 4096
pml4_table: .skip 4096
.align 4096
pdpt_table: .skip 4096
.align 4096
pd0: .skip 4096
.align 4096
pd1: .skip 4096
.align 4096
pd2: .skip 4096
.align 4096
pd3: .skip 4096
.align 16
stack_bottom: .skip 16384
stack_top:
.section .note.GNU-stack,"",@progbits
