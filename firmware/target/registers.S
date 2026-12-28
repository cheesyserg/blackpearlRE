/* RV32 shared prologues. t0 is the continuation register, leaving ra
   available for the caller's return. Entry points share fall-through code.
   This ABI cannot be expressed by an ordinary C function call. */
.section .register_frames,"ax"
.option rvc
.option norelax
save_12:
    addi sp,sp,-64
    li t1,0
    sw s11,12(sp)
    j .Lten
save_11:
    addi sp,sp,-64
    li t1,-16
.Lten:
    sw s10,16(sp)
    sw s9,20(sp)
    sw s8,24(sp)
    sw s7,28(sp)
    j .Lsix
save_7:
    addi sp,sp,-64
    li t1,-32
.Lsix:
    sw s6,32(sp)
    sw s5,36(sp)
    sw s4,40(sp)
    sw s3,44(sp)
    sw s2,48(sp)
    sw s1,52(sp)
    sw s0,56(sp)
    sw ra,60(sp)
    sub sp,sp,t1
    jr t0
save_3:
    addi sp,sp,-16
    sw s2,0(sp)
    sw s1,4(sp)
    sw s0,8(sp)
    sw ra,12(sp)
    jr t0
restore_12:
    lw s11,12(sp)
    addi sp,sp,16
restore_11:
    lw s10,0(sp)
    lw s9,4(sp)
    lw s8,8(sp)
    lw s7,12(sp)
    addi sp,sp,16
restore_7:
    lw s6,0(sp)
    lw s5,4(sp)
    lw s4,8(sp)
    lw s3,12(sp)
    addi sp,sp,16
restore_3:
    lw s2,0(sp)
    lw s1,4(sp)
    lw s0,8(sp)
    lw ra,12(sp)
    addi sp,sp,16
    ret
    nop
