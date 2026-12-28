/* Checks that VM_MAIN/vm_init pass argc in a0 and argv in a1. */

#include "vm.h"

void __vm_main(void) {
    /* argc == 3: executable name plus the two test arguments. */
    ADDI(VM_T0, VM_ZERO, 3);
    BNE(VM_A0, VM_T0, __vm_fail);

    /* argv is an array of pointers; argv[0] must be non-zero. */
    LD(VM_T1, VM_A1, 0);
    BEQ(VM_T1, VM_ZERO, __vm_fail);

    /* argv[2] == "two" */
    LD(VM_T2, VM_A1, 16);
    LBU(VM_T3, VM_T2, 0);
    ADDI(VM_T0, VM_ZERO, 't');
    BNE(VM_T3, VM_T0, __vm_fail);

    LI(VM_A0, 0);
    RET();

    LABEL(__vm_fail);
    LI(VM_A0, 1);
    RET();
}

VM_MAIN(__vm_main)
