#include "vm.h"

#include <stdio.h>
#include <stdlib.h>

/*
 * The VM register file.  It is allocated dynamically by vm_init() using
 * malloc so that large test-mode NREGS values do not require a huge static
 * object.  The pointer is declared in vm.h and freed by vm_cleanup().
 */
uint64_t *r = 0;

static int vm_cleanup_registered = 0;

/*
 * The VM stack is independent of the native C stack.  A little extra storage
 * is reserved after the logical top of the stack so that ECALL() can safely
 * read [sp + 0], [sp + 8] and [sp + 16] even at the top of the stack.
 */
static unsigned char vm_stack_storage[VM_STACK_SIZE + 64];

void vm_cleanup(void) {
    if (r != 0) {
        free(r);
        r = 0;
    }
}

void vm_init(int argc, char **argv) {
    int i;
    uint64_t base;
    uint64_t lower;
    uint64_t top;

    vm_cleanup();
    r = (uint64_t *)malloc(sizeof(uint64_t) * (size_t)NREGS);
    if (r == 0) vm_trap("out of memory");

    if (vm_cleanup_registered == 0) {
        atexit(vm_cleanup);
        vm_cleanup_registered = 1;
    }

    for (i = 0; i < NREGS; ++i) r[i] = 0;

    base = (uint64_t)(uintptr_t)vm_stack_storage;
    lower = (base + 15ULL) & ~(uint64_t)15ULL;
    top = lower + (uint64_t)VM_STACK_SIZE;

    r[VM_SP] = top;
    r[VM_BP] = top;
    r[VM_A0] = (uint64_t)(uint32_t)argc;
    r[VM_A1] = (uint64_t)(uintptr_t)argv;
}

void vm_trap(const char *message) {
    if (message == 0) message = "trap";
    fprintf(stderr, "vm: trap: %s\n", message);
    exit(1);
}

long vm_open(const char *pathname, long flags, long mode) {
    return syscall(SYS_open, pathname, flags, mode);
}

long vm_read(long fd, void *buffer, unsigned long count) {
    return syscall(SYS_read, fd, buffer, count);
}

long vm_write(long fd, const void *buffer, unsigned long count) {
    return syscall(SYS_write, fd, buffer, count);
}

long vm_close(long fd) {
    return syscall(SYS_close, fd);
}

void *vm_malloc(unsigned long size) {
    return malloc((size_t)size);
}

void vm_free(void *pointer) {
    free(pointer);
}
