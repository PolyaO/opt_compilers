/* Division by zero must trap and terminate with a non-zero status. */

#include "vm.h"

void __vm_main(void) {
    ADDI(VM_T0, VM_ZERO, 1);
    DIV(VM_A0, VM_T0, VM_ZERO);
    RET();
}

VM_MAIN(__vm_main)
