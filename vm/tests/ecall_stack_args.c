/*
 * Checks ECALL with more than three syscall arguments.  Arguments 4..6 are
 * passed in [sp + 0], [sp + 8] and [sp + 16] as required by the ABI.
 */

#include "vm.h"

void __vm_main(void) {
    /* Reserve the outgoing stack argument area (sp stays 16-byte aligned). */
    ADDI(VM_SP, VM_SP, -32);

    /* mmap(NULL, 4096, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS,
     *      -1, 0) */
    LI(VM_T0, 0x22);
    SD(VM_T0, VM_SP, 0);
    LI(VM_T0, -1);
    SD(VM_T0, VM_SP, 8);
    SD(VM_ZERO, VM_SP, 16);

    LI(VM_A0, SYS_mmap);
    LI(VM_A1, 0);
    LI(VM_A2, 4096);
    LI(VM_A3, 3);
    ADDI(VM_T1, VM_ZERO, 0x7a);
    ECALL();
    BLT(VM_A0, VM_ZERO, __vm_fail);

    /* The result must be usable memory and other VM registers must survive
     * the ecall. */
    ADDI(VM_T2, VM_ZERO, 0x55);
    SB(VM_T2, VM_A0, 0);
    LBU(VM_T3, VM_A0, 0);
    BNE(VM_T3, VM_T2, __vm_fail);
    ADDI(VM_T2, VM_ZERO, 0x7a);
    BNE(VM_T1, VM_T2, __vm_fail);

    /* munmap(addr, 4096) */
    ADD(VM_A1, VM_A0, VM_ZERO);
    LI(VM_A0, SYS_munmap);
    LI(VM_A2, 4096);
    ECALL();
    BNE(VM_A0, VM_ZERO, __vm_fail);

    ADDI(VM_SP, VM_SP, 32);
    LI(VM_A0, 0);
    RET();

    LABEL(__vm_fail);
    ADDI(VM_SP, VM_SP, 32);
    LI(VM_A0, 1);
    RET();
}

VM_MAIN(__vm_main)
