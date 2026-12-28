/* Andes machine-mode reset. No stack access until early_start. */
.option norelax
.section .reset,"ax"
.globl _start
_start:
    .option push
    .option norvc
    jal zero, trampoline
    .option pop
image_header:
    .ascii "SPV@"
    .word 0x48001000
    .ascii "AMAO"
    .word 0xc000,0x4800db28,0x4800db34,4
    /* Record type, start, length and byte sum. verify.py seals CPU. */
    .ascii "CPU\0"
    .word 0x48000000,0x1f0d0,0xb194a5
    .ascii "MOD\0"
    .word 0x48037000,0,0
    .ascii "PBK\0"
    .word 0x48037000,0,0
    .ascii "EXT\0"
    .word 0x48037000,0x47,0x8ca
    /* Map the page-aligned end of the flash window before setting gp. */
    lui a5,0x20000
    lw a5,16(a5)
    .4byte 0x0317fd5b /* bbc a5,17,window_done */
    lui a5,0x20000
    lw a4,36(a5)
    lui a5,0x20090
    sw a4,52(a5)
    lui a4,0x4c000
    lw a3,8(a4)
    sw a3,56(a5)
    lw a5,8(a4)
    lw a4,16(a4)
    add a5,a5,a4
    slli a1,a5,20
    beqz a1,1f
    lui a4,0xfffff
    and a5,a5,a4
    lui a4,1
    .option push
    .option norvc
    add a5,a5,a4
    .option pop
1:  lui a4,0x20090
    sw a5,60(a4)
    li a5,33
    sw a5,48(a4)
window_done:
    ret
    c.nop
trampoline:
    lui t0,%hi(early_start)
    addi t0,t0,%lo(early_start)
    .option push
    .option norvc
    jr t0
    .option pop
    .org 0xb0
early_start:
    lla t0, stack_top
    mv sp,t0
    c.jal .-0x5a  /* 00ba -> 0060 */
    jal ra,cpu_init
    nop
    .org 0x1000
cpu_init:
    lui t0,0x20005
    lw t1,16(t0)
    lw t2,20(t0)
    or t0,t1,t2
    beqz t0,1f
    csrr t0,mcause
    beqz t0,1f
    jal zero,halt
1:  lla gp,__global_pointer$
    lla t0,early_stack
    mv sp,t0
    lui t0,0x20003
    addi t0,t0,36
    lw t1,0(t0)
    .option push
    .option norvc
    li t2,-2
    and t1,t1,t2
    .option pop
    sw t1,0(t0)
    li t0,0x6000
    csrrs t0,mstatus,t0
    fscsr zero
    li t0,3
    csrs 0x7ca,t0
    li t0,0x4a
    csrw 0x7d0,t0
    lla t0,irq_table
    csrw mtvec,t0
    c.jal .+0x276 /* 106e -> 12e4 */
halt:
    j halt
    .org 0x1072
    .2byte 0

/* Pointer table selected by the vendor CSR configuration. */
.section .vectors,"a"
.globl irq_table
irq_table:
    .word machine_trap, unused, unused, irq3
    .rept 4
    .word unused
    .endr
    .word irq8,irq9,irq10,irq11
    .rept 9
    .word unused
    .endr
    .word irq21,irq22,irq23,dma_wrapper
    .rept 7
    .word unused
    .endr
    .word irq32,unused,usb_wrapper,unused,irq36,irq37
    .rept 5
    .word unused
    .endr

    .section .vector_padding,"a"
    .word 0 /* vector padding */
.section .handoff,"ax"
    lla t0,stack_top
    mv sp,t0
    c.jal .+0x2f6  /* 664a -> 6940 */
    c.jal .+0x2b0  /* 664c -> 68fc */
    jal ra,run_application
1:  j 1b
