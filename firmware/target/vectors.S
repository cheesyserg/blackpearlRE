/* Andes nested interrupt ABI. The 176-byte frame includes twelve bytes
   of padding above the FPU bank. Match the original for every vector. */
.section .irq_frames,"ax"
.option norelax
.macro bank op, first, regs:vararg
    .set slot,\first
    .irp r,\regs
        \op \r,slot(sp)
        .set slot,slot-4
    .endr
.endm
.macro integer_bank op
    bank \op,172,ra,t0,t1,t2,s0,s1,a0,a1,a2,a3,a4,a5,a6,a7,s2,s3,s4,t3,t4,t5,t6
.endm
.macro float_bank op
    bank \op,76,ft0,ft1,ft2,ft3,ft4,ft5,ft6,ft7,fa0,fa1,fa2,fa3,fa4,fa5,fa6,fa7,ft8,ft9,ft10,ft11
.endm
.macro frame name, line, handler
    .globl \name
\name:
    addi sp,sp,-176
    integer_bank sw
    float_bank fsw
    csrr s3,mepc
    csrr s4,mstatus
    csrr s2,0x7c4
    frcsr s0
    csrr s1,0x801
    csrrsi a5,mstatus,8
    call \handler
    lui a5,0x10200
    li a4,\line
    sw a4,4(a5)
    fence io,io
    csrrci a5,mstatus,8
    csrw mstatus,s4
    csrw mepc,s3
    csrw 0x7c4,s2
    fscsr s0,s0
    csrw 0x801,s1
    integer_bank lw
    float_bank flw
    addi sp,sp,176
    mret
    c.nop
    .if \line < 32
        c.nop
    .endif
.endm
.macro acknowledge name,line
    .globl \name
\name:
    addi sp,sp,-32
    bank sw,28,a0,a1,a2,a3,a4,a5,a6
    csrr a2,mepc
    csrr a1,mstatus
    csrr a3,0x7c4
    frcsr a5
    csrr a4,0x801
    csrrsi a0,mstatus,8
    lui a0,0x10200
    li a6,\line
    sw a6,4(a0)
    fence io,io
    csrrci a0,mstatus,8
    csrw mstatus,a1
    csrw mepc,a2
    csrw 0x7c4,a3
    fscsr a5,a5
    csrw 0x801,a4
    bank lw,28,a0,a1,a2,a3,a4,a5,a6
    c.addi16sp sp,32
    mret
    c.nop
.endm

frame usb_wrapper,34,usb_entry
frame dma_wrapper,24,dma_irq
frame irq3,3,body3
frame irq8,8,body8
frame irq9,9,body9
frame irq10,10,body10
frame irq11,11,body11
frame irq32,32,body32
acknowledge irq22,22
frame irq21,21,body21
frame irq36,36,body36
frame irq23,23,body23
acknowledge irq37,37
c.nop

.section .default_vector,"ax"
    c.nop
    c.nop
.globl unused
unused:
1:  c.j 1b
    c.nop

.section .common_vector,"ax"
timer_hook:
    ret
    c.nop
.globl timer_irq
timer_irq:
    addi sp,sp,-16
    bank sw,12,ra,s0,s1
    li s1,128
    csrrc a5,mie,s1
    .4byte 0xfa43940b /* Andes addigp s0,-0x685c, interval and tick count */
    lw a0,0(s0)
    c.jal .-0x42      /* 669e to schedule_timer */
    lw a5,4(s0)
    addi a5,a5,1
    sw a5,4(s0)
    csrrsi a5,mstatus,8
    c.jal timer_hook
    csrrs s1,mie,s1
    bank lw,12,ra,s0,s1
    addi sp,sp,16
    ret
    c.nop
software_hook:
    ret
    c.nop

.globl machine_trap
machine_trap:
    addi sp,sp,-176
    integer_bank sw
    float_bank fsw
    csrr a0,mcause
    csrr s0,mepc
    csrr s4,mstatus
    csrr s3,0x7c4
    csrr s2,0x801
    frcsr s1
    blt a0,zero,interrupt
exception:
    .option push
    .option norvc
    mv a1,s0
    call exception_handler
1:  j 1b
interrupt:
    /* Andes extract cause bits 30..0. Branch on 7 to timer and on
       values other than 3 to exception. GNU as lacks these mnemonics. */
    .4byte 0x780527db
    .4byte 0x0877d65b
    .4byte 0xbe37e45b
    jal ra,software_hook
    .option pop
    csrr a5,mhartid
    slli a5,a5,12
    lui a4,0x12600
    addi a4,a4,4
    add a5,a5,a4
    li a4,1
    .option push
    .option norvc
    sw a4,0(a5)
    .option pop
restore_trap:
    csrw mstatus,s4
    csrw mepc,s0
    csrw 0x7c4,s3
    csrw 0x801,s2
    fscsr s1,s1
    integer_bank lw
    float_bank flw
    addi sp,sp,176
    mret
timer:
    jal ra,timer_irq
    c.j restore_trap
    c.nop
