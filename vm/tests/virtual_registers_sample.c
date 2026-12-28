/*
 * Generated-style program in the test mode without register allocation:
 * virtual register ids (>= 16) are passed directly to the macros and index
 * r[id] without any extra offset.  This translation unit must be compiled
 * with NREGS > 21 (see vm/CMakeLists.txt).
 */

#include "vm.h"

VM_ALIGNAS(8) unsigned char __vm__scratch[16];

void __vm_main(void) {
    ADDI(16, VM_ZERO, 10); /* v0 */
    ADDI(17, VM_ZERO, 20); /* v1 */
    ADD(18, 16, 17);       /* v2 = 30 */
    LI(19, 30);            /* v3 */
    BNE(18, 19, __vm_fail);

    LA(20, __vm__scratch); /* v4 */
    SD(18, 20, 0);
    LD(21, 20, 0);         /* v5 */
    BNE(21, 19, __vm_fail);

    /* Also check that the physical register ids still work together with
     * virtual ones. */
    ADD(VM_A0, 18, 21);
    LI(16, 60);
    BNE(VM_A0, 16, __vm_fail);

    LI(VM_A0, 0);
    RET();

    LABEL(__vm_fail);
    LI(VM_A0, 1);
    RET();
}

VM_MAIN(__vm_main)
