/*
 * Hand-written translation unit in the shape of the C code that the compiler
 * will generate from LIR: functions are `void f(void)`, all operations are
 * VM pseudo-assembler macros, and the entry point is installed with VM_MAIN.
 */

#include "vm.h"

VM_ALIGNAS(8) unsigned char __vm__global_data[32] = {
    0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80,
    0x90, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0, 0xf0, 0x00
};

unsigned char __vm__str_0[6] = { 'v', 'm', '-', 'o', 'k', '\n' };

void __vm_helper(void);
void __vm_indirect_target(void);
void __vm_sum(void);
void __vm_main(void);

/* Sum 1..a0 recursively.  Uses the VM stack explicitly to keep the saved
 * argument across the recursive call. */
void __vm_sum(void) {
    ADDI(VM_SP, VM_SP, -16);
    SD(VM_RA, VM_SP, 0);
    SD(VM_A0, VM_SP, 8);
    BEQ(VM_A0, VM_ZERO, __vm_sum_done);
    ADDI(VM_A0, VM_A0, -1);
    CALL(__vm_sum);
    LD(VM_T0, VM_SP, 8);
    ADD(VM_A0, VM_A0, VM_T0);
    LABEL(__vm_sum_done);
    LD(VM_RA, VM_SP, 0);
    ADDI(VM_SP, VM_SP, 16);
    RET();
}

void __vm_helper(void) {
    ADDI(VM_A0, VM_A0, 10);
    RET();
}

void __vm_indirect_target(void) {
    LI(VM_A0, 0x1234);
    RET();
}

void __vm_main(void) {
    /* ---- arithmetic and logic -------------------------------------- */
    ADDI(VM_T0, VM_ZERO, 5);
    ADDI(VM_T1, VM_ZERO, 7);
    ADD(VM_T2, VM_T0, VM_T1);
    ADDI(VM_T3, VM_ZERO, 12);
    BNE(VM_T2, VM_T3, __vm_fail);

    SUB(VM_T2, VM_T0, VM_T1);
    LI(VM_T3, -2);
    BNE(VM_T2, VM_T3, __vm_fail);

    LI(VM_T0, 0xffffffffffffffffULL);
    ADDI(VM_T0, VM_T0, 1); /* wrap around to zero */
    BNE(VM_T0, VM_ZERO, __vm_fail);

    LI(VM_T0, 0x0123456789abcdefULL);
    LI(VM_T1, 0x1111111111111111ULL);
    AND(VM_T2, VM_T0, VM_T1);
    LI(VM_T3, 0x0101010101010101ULL);
    BNE(VM_T2, VM_T3, __vm_fail);

    OR(VM_T2, VM_T0, VM_T1);
    LI(VM_T3, 0x1133557799bbddffULL);
    BNE(VM_T2, VM_T3, __vm_fail);

    XOR(VM_T2, VM_T0, VM_T0);
    BNE(VM_T2, VM_ZERO, __vm_fail);

    ANDI(VM_T2, VM_T0, 0xff);
    LI(VM_T3, 0xef);
    BNE(VM_T2, VM_T3, __vm_fail);

    ORI(VM_T2, VM_ZERO, 0x123);
    LI(VM_T3, 0x123);
    BNE(VM_T2, VM_T3, __vm_fail);

    XORI(VM_T2, VM_ZERO, -1);
    LI(VM_T3, 0xffffffffffffffffULL);
    BNE(VM_T2, VM_T3, __vm_fail);

    MUL(VM_T2, VM_T0, VM_T1);
    LI(VM_T3, 0xffec94f918f48bdfULL);
    BNE(VM_T2, VM_T3, __vm_fail);

    /* ---- shifts use low 6 bits of the shift count ------------------- */
    LI(VM_T0, 1);
    ADDI(VM_T1, VM_ZERO, 65);
    SLL(VM_T2, VM_T0, VM_T1);
    ADDI(VM_T3, VM_ZERO, 2);
    BNE(VM_T2, VM_T3, __vm_fail);

    LI(VM_T0, 0x8000000000000000ULL);
    ADDI(VM_T1, VM_ZERO, 63);
    SRLI(VM_T2, VM_T0, 63);
    ADDI(VM_T3, VM_ZERO, 1);
    BNE(VM_T2, VM_T3, __vm_fail);

    SRAI(VM_T2, VM_T0, 63);
    LI(VM_T3, -1);
    BNE(VM_T2, VM_T3, __vm_fail);

    LI(VM_T0, 0x8000000000000000ULL);
    ADDI(VM_T1, VM_ZERO, 1);
    SRA(VM_T2, VM_T0, VM_T1);
    LI(VM_T3, 0xc000000000000000ULL);
    BNE(VM_T2, VM_T3, __vm_fail);

    /* SLLI/SRLI mask immediate shift counts too. */
    LI(VM_T0, 1);
    SLLI(VM_T2, VM_T0, 65);
    ADDI(VM_T3, VM_ZERO, 2);
    BNE(VM_T2, VM_T3, __vm_fail);

    /* ---- signed/unsigned comparisons -------------------------------- */
    LI(VM_T0, -1);
    ADDI(VM_T1, VM_ZERO, 1);
    SLT(VM_T2, VM_T0, VM_T1);
    ADDI(VM_T3, VM_ZERO, 1);
    BNE(VM_T2, VM_T3, __vm_fail);

    SLTU(VM_T2, VM_T0, VM_T1);
    BNE(VM_T2, VM_ZERO, __vm_fail);

    SLTI(VM_T2, VM_T0, 0);
    BNE(VM_T2, VM_T3, __vm_fail);

    /* -1 as unsigned is larger than 1 */
    SLTIU(VM_T2, VM_T0, 1);
    BNE(VM_T2, VM_ZERO, __vm_fail);

    /* LUI: sign-extend imm32 and shift left by 32 */
    LUI(VM_T0, 0x80000000);
    LI(VM_T1, 0x8000000000000000ULL);
    BNE(VM_T0, VM_T1, __vm_fail);

    LUI(VM_T0, 0x12345678);
    LI(VM_T1, 0x1234567800000000ULL);
    BNE(VM_T0, VM_T1, __vm_fail);

    /* write to zero is ignored */
    ADDI(VM_T0, VM_ZERO, 42);
    ADD(VM_ZERO, VM_T0, VM_T0);
    BNE(VM_ZERO, VM_ZERO, __vm_fail);
    ADD(VM_T1, VM_ZERO, VM_ZERO);
    BNE(VM_T1, VM_ZERO, __vm_fail);

    /* ---- division and remainder ------------------------------------- */
    LI(VM_T0, -7);
    ADDI(VM_T1, VM_ZERO, 3);
    DIV(VM_T2, VM_T0, VM_T1);
    LI(VM_T3, -2);
    BNE(VM_T2, VM_T3, __vm_fail);
    REM(VM_T2, VM_T0, VM_T1);
    LI(VM_T3, -1);
    BNE(VM_T2, VM_T3, __vm_fail);

    DIVU(VM_T2, VM_T0, VM_T1); /* huge unsigned / 3 */
    REMU(VM_T3, VM_T0, VM_T1);
    LI(VM_T0, 3);
    MUL(VM_T0, VM_T2, VM_T0);
    ADD(VM_T0, VM_T0, VM_T3);
    LI(VM_T1, -7);
    BNE(VM_T0, VM_T1, __vm_fail);

    /* INT64_MIN / -1 == INT64_MIN, remainder == 0 */
    LI(VM_T0, 0x8000000000000000ULL);
    LI(VM_T1, -1);
    DIV(VM_T2, VM_T0, VM_T1);
    BNE(VM_T2, VM_T0, __vm_fail);
    REM(VM_T2, VM_T0, VM_T1);
    BNE(VM_T2, VM_ZERO, __vm_fail);

    /* ---- memory: widths, sign extension, unaligned access ----------- */
    LA(VM_T0, __vm__global_data);
    LI(VM_T1, 0x1122334455667788ULL);
    SD(VM_T1, VM_T0, 0);
    LD(VM_T2, VM_T0, 0);
    BNE(VM_T2, VM_T1, __vm_fail);

    /* Unaligned store/load at +1 */
    SD(VM_T1, VM_T0, 1);
    LD(VM_T2, VM_T0, 1);
    BNE(VM_T2, VM_T1, __vm_fail);

    LI(VM_T1, 0xffffffffffffff80ULL);
    SB(VM_T1, VM_T0, 16);
    LBU(VM_T2, VM_T0, 16);
    LI(VM_T3, 0x80);
    BNE(VM_T2, VM_T3, __vm_fail);
    LB(VM_T2, VM_T0, 16);
    LI(VM_T3, -128);
    BNE(VM_T2, VM_T3, __vm_fail);

    LI(VM_T1, 0x8001);
    SH(VM_T1, VM_T0, 18);
    LHU(VM_T2, VM_T0, 18);
    BNE(VM_T2, VM_T1, __vm_fail);
    LH(VM_T2, VM_T0, 18);
    LI(VM_T3, -32767);
    BNE(VM_T2, VM_T3, __vm_fail);

    LI(VM_T1, 0x80000001ULL);
    SW(VM_T1, VM_T0, 20);
    LWU(VM_T2, VM_T0, 20);
    BNE(VM_T2, VM_T1, __vm_fail);
    LW(VM_T2, VM_T0, 20);
    LI(VM_T3, 0xffffffff80000001ULL);
    BNE(VM_T2, VM_T3, __vm_fail);

    /* ---- branches --------------------------------------------------- */
    ADDI(VM_T0, VM_ZERO, 1);
    ADDI(VM_T1, VM_ZERO, 2);
    BEQ(VM_T0, VM_T1, __vm_fail);
    BNE(VM_T0, VM_T1, __vm_branch_ok);
    J(__vm_fail);
    LABEL(__vm_branch_ok);
    BLT(VM_T1, VM_T0, __vm_fail);
    BLT(VM_T0, VM_T1, __vm_branch_ok2);
    J(__vm_fail);
    LABEL(__vm_branch_ok2);
    LI(VM_T0, -1);
    BLTU(VM_T0, VM_T1, __vm_fail);
    BLTU(VM_T1, VM_T0, __vm_branch_ok3);
    J(__vm_fail);
    LABEL(__vm_branch_ok3);

    /* ---- direct and indirect calls ---------------------------------- */
    ADDI(VM_A0, VM_ZERO, 32);
    CALL(__vm_helper);
    LI(VM_T0, 42);
    BNE(VM_A0, VM_T0, __vm_fail);

    LA(VM_T0, __vm_indirect_target);
    CALLR(VM_T0);
    LI(VM_T1, 0x1234);
    BNE(VM_A0, VM_T1, __vm_fail);

    /* ---- recursion -------------------------------------------------- */
    ADDI(VM_A0, VM_ZERO, 10);
    CALL(__vm_sum);
    LI(VM_T0, 55);
    BNE(VM_A0, VM_T0, __vm_fail);

    /* ---- ecall: write(1, "vm-ok\n", 6) ------------------------------ */
    ADDI(VM_T0, VM_ZERO, 0x77);
    LI(VM_A0, SYS_write);
    ADDI(VM_A1, VM_ZERO, 1);
    LA(VM_A2, __vm__str_0);
    ADDI(VM_A3, VM_ZERO, 6);
    ECALL();
    ADDI(VM_T1, VM_ZERO, 6);
    BNE(VM_A0, VM_T1, __vm_fail);
    /* ECALL must not modify other VM registers. */
    ADDI(VM_T1, VM_ZERO, 0x77);
    BNE(VM_T0, VM_T1, __vm_fail);

    /* success */
    LI(VM_A0, 0);
    J(__vm_finish);

    LABEL(__vm_fail);
    LI(VM_A0, 1);

    LABEL(__vm_finish);
    RET();
}

VM_MAIN(__vm_main)

