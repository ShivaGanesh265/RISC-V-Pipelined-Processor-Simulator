.data
input_data:
    .word 3             
    .word 0             
    .word 0x3F800000    
    .word 10            
    .word 1             
    .word 0x3FC90FDB    
    .word 8             
    .word 3             
    .word 0x40000000    
    .word 20            

output_data:
    .word 0, 0, 0, 0, 0 

.text

main:
    la x30, input_data
    fsub.s f0, f0, f0
    lw x29, 0(x30)
    la x31, output_data
    addi x30, x30, 4

MainLoop:
    beq x29, x0, Last
    lw x6, 0(x30)
    flw f10, 4(x30)
    lw x11, 8(x30)
    slti x5, x11, 1
    bne x5, x0, Error
    addi x30, x30, 12

Switch:
    slti x5, x6, 0
    bne x5, x0, Error
    addi x5, x0, 0
    beq x6, x5, exp
    addi x5, x5, 1
    beq x6, x5, sinx
    addi x5, x5, 1
    beq x6, x5, cosx
    addi x5, x5, 1
    beq x6, x5, lnx
    addi x5, x5, 1
    beq x6, x5, inverse
    slti x5, x6, 5
    beq x5, x0, Error
    jal x0, Error

exp:
    fadd.s f20, f0, f0
    addi x4, x11, 0
    fadd.s f5, f10, f0
    addi x10, x0, 1
    fcvt.s.w f1, x10
    fadd.s f6, f1, f0
    fadd.s f8, f1, f0
    addi x12, x0, 0
    addi x7, x0, 1

expL:
    beq x12, x4, StoreResult
    fdiv.s f7, f6, f8
    fadd.s f20, f20, f7
    fmul.s f6, f6, f5
    fcvt.s.w f9, x7
    fmul.s f8, f8, f9
    addi x7, x7, 1
    addi x12, x12, 1
    beq x0, x0, expL

sinx:
    addi x10, x0, 1
    addi x4, x11, 0
    fcvt.s.w f1, x10
    fadd.s f5, f10, f0
    fadd.s f11, f1, f0
    fsub.s f13, f0, f1
    addi x12, x0, 0
    fadd.s f20, f0, f0
    fadd.s f6, f5, f0
    fadd.s f8, f1, f0
    fmul.s f12, f5, f5
    addi x7, x0, 2

sinL:
    beq x12, x4, StoreResult
    fmul.s f7, f6, f11
    fdiv.s f7, f7, f8
    fadd.s f20, f20, f7
    fmul.s f6, f6, f12
    fmul.s f11, f11, f13
    fcvt.s.w f9, x7
    fmul.s f8, f8, f9
    addi x7, x7, 1
    fcvt.s.w f9, x7
    fmul.s f8, f8, f9
    addi x7, x7, 1
    addi x12, x12, 1
    beq x0, x0, sinL

cosx:
    addi x10, x0, 1
    addi x4, x11, 0
    fcvt.s.w f1, x10
    fadd.s f5, f10, f0
    fadd.s f20, f0, f0
    fsub.s f13, f0, f1
    addi x12, x0, 0
    fadd.s f11, f1, f0
    fadd.s f6, f1, f0
    fadd.s f8, f1, f0
    fmul.s f12, f5, f5
    addi x7, x0, 1

cosL:
    beq x12, x4, StoreResult
    fmul.s f7, f6, f11
    fdiv.s f7, f7, f8
    fadd.s f20, f20, f7
    fmul.s f6, f6, f12
    fmul.s f11, f11, f13
    fcvt.s.w f9, x7
    fmul.s f8, f8, f9
    addi x7, x7, 1
    fcvt.s.w f9, x7
    fmul.s f8, f8, f9
    addi x7, x7, 1
    addi x12, x12, 1
    beq x0, x0, cosL

lnx:
    fadd.s f9, f0, f0
    fle.s x5, f10, f9
    bne x5, x0, Error
    addi x4, x11, 0
    fadd.s f5, f10, f0
    addi x10, x0, 1
    fcvt.s.w f1, x10
    fadd.s f20, f0, f0
    fsub.s f5, f5, f1
    fadd.s f11, f1, f0
    fsub.s f13, f0, f1
    addi x12, x0, 1
    fadd.s f6, f5, f0

lnL:
    slt x5, x4, x12
    bne x5, x0, StoreResult
    fcvt.s.w f8, x12
    fmul.s f7, f6, f11
    fdiv.s f7, f7, f8
    fadd.s f20, f20, f7
    fmul.s f6, f6, f5
    fmul.s f11, f11, f13
    addi x12, x12, 1
    beq x0, x0, lnL

inverse:
    fadd.s f9, f0, f0
    feq.s x5, f10, f9
    bne x5, x0, Error
    addi x4, x11, 0
    fadd.s f5, f10, f0
    addi x12, x0, 0
    fadd.s f20, f0, f0
    addi x10, x0, 1
    fcvt.s.w f1, x10
    fadd.s f11, f1, f0
    fsub.s f13, f0, f1
    fsub.s f5, f5, f1
    fadd.s f6, f1, f0

invL:
    beq x12, x4, StoreResult
    fmul.s f7, f6, f11
    fadd.s f20, f20, f7
    fmul.s f6, f6, f5
    fmul.s f11, f11, f13
    addi x12, x12, 1
    beq x0, x0, invL

StoreResult:
    fsw f20, 0(x31)
    addi x31, x31, 4
    addi x29, x29, -1
    jal x0, MainLoop

Error:
    fdiv.s f20, f0, f0
    jal x0, StoreResult

Last:
    nop