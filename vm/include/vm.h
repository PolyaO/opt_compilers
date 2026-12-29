#ifndef VM_H
#define VM_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdint.h>
#include <sys/syscall.h>
#include <unistd.h>

/*
 * Number of registers in the VM register file.
 *
 * Physical registers always occupy ids 0..15.  In the test mode without
 * register allocation virtual registers are passed to the instruction macros
 * by their LIR RegisterId (>= 16) and index r[] directly, so NREGS must be
 * strictly greater than the maximum used register id.
 */
#ifndef NREGS
#define NREGS 16
#endif

#if NREGS < 16
#error "NREGS must be at least 16"
#endif

#define VM_REG_LIST(X) \
    X(VM_ZERO, 0)      \
    X(VM_RA, 1)        \
    X(VM_SP, 2)        \
    X(VM_BP, 3)        \
    X(VM_A0, 4)        \
    X(VM_A1, 5)        \
    X(VM_A2, 6)        \
    X(VM_A3, 7)        \
    X(VM_T0, 8)        \
    X(VM_T1, 9)        \
    X(VM_T2, 10)       \
    X(VM_T3, 11)       \
    X(VM_S0, 12)       \
    X(VM_S1, 13)       \
    X(VM_S2, 14)       \
    X(VM_S3, 15)

#define VM_DEFINE_REG_ENUM(name, id) name = id,
enum vm_register_id { VM_REG_LIST(VM_DEFINE_REG_ENUM) };
#undef VM_DEFINE_REG_ENUM

extern uint64_t *r;

/* VM stack size.  Must be at least 1 MiB and a multiple of 16 bytes. */
#ifndef VM_STACK_SIZE
#define VM_STACK_SIZE (1024 * 1024)
#endif

#if VM_STACK_SIZE < 1048576
#error "VM_STACK_SIZE must be at least 1048576 bytes"
#endif

#if (VM_STACK_SIZE % 16) != 0
#error "VM_STACK_SIZE must be a multiple of 16"
#endif

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define VM_ALIGNAS(n) _Alignas(n)
#else
#define VM_ALIGNAS(n)
#endif

/* Runtime entry points. */
void vm_init(int argc, char **argv);
void vm_cleanup(void);
void vm_trap(const char *message);

/* System call / libc wrappers (see vm_runtime.c). */
long vm_open(const char *pathname, long flags, long mode);
long vm_read(long fd, void *buffer, unsigned long count);
long vm_write(long fd, const void *buffer, unsigned long count);
long vm_close(long fd);
void *vm_malloc(unsigned long size);
void vm_free(void *pointer);

/* ------------------------------------------------------------------------- */
/* Register access                                                           */
/* ------------------------------------------------------------------------- */

#define VM_GET(reg) ((reg) == VM_ZERO ? 0ULL : r[(reg)])
#define VM_SET(reg, value)                                  \
    do {                                                    \
        if ((reg) != VM_ZERO) r[(reg)] = (uint64_t)(value); \
    } while (0)

/* ------------------------------------------------------------------------- */
/* Small helpers used by instruction macros                                  */
/* ------------------------------------------------------------------------- */

static inline uint64_t vm_load_le(uint64_t address, uint32_t count) {
    const unsigned char *pointer = (const unsigned char *)(uintptr_t)address;
    uint64_t value = 0;
    uint32_t i;
    for (i = 0; i < count; ++i) value |= ((uint64_t)pointer[i]) << (8u * i);
    return value;
}

static inline void
vm_store_le(uint64_t address, uint64_t value, uint32_t count) {
    unsigned char *pointer = (unsigned char *)(uintptr_t)address;
    uint32_t i;
    for (i = 0; i < count; ++i) pointer[i] = (unsigned char)(value >> (8u * i));
}

static inline uint64_t vm_sra64(uint64_t value, uint64_t amount) {
    uint64_t shift = amount & 63u;
    if (shift == 0) return value;
    if ((value >> 63) != 0)
        return (value >> shift) | (~(uint64_t)0 << (64u - shift));
    return value >> shift;
}

static inline uint64_t vm_lui64(uint64_t imm32) {
    uint64_t value = imm32 & 0xffffffffULL;
    if ((value & 0x80000000ULL) != 0) value |= 0xffffffff00000000ULL;
    return value << 32;
}

/* ------------------------------------------------------------------------- */
/* Load constant and address                                                 */
/* ------------------------------------------------------------------------- */

#define LUI(rd, imm32) \
    do { VM_SET(rd, vm_lui64((uint64_t)(imm32))); } while (0)

#define LI(rd, imm64) \
    do { VM_SET(rd, (uint64_t)(imm64)); } while (0)

#define LA(rd, symbol) \
    do { VM_SET(rd, (uint64_t)(uintptr_t)&(symbol)); } while (0)

/* ------------------------------------------------------------------------- */
/* Arithmetic, logic, comparisons and shifts                                 */
/* ------------------------------------------------------------------------- */

#define ADD(rd, rs1, rs2)             \
    do {                              \
        uint64_t vm_v1 = VM_GET(rs1); \
        uint64_t vm_v2 = VM_GET(rs2); \
        VM_SET(rd, vm_v1 + vm_v2);    \
    } while (0)

#define SUB(rd, rs1, rs2)             \
    do {                              \
        uint64_t vm_v1 = VM_GET(rs1); \
        uint64_t vm_v2 = VM_GET(rs2); \
        VM_SET(rd, vm_v1 - vm_v2);    \
    } while (0)

#define AND(rd, rs1, rs2)             \
    do {                              \
        uint64_t vm_v1 = VM_GET(rs1); \
        uint64_t vm_v2 = VM_GET(rs2); \
        VM_SET(rd, vm_v1 & vm_v2);    \
    } while (0)

#define OR(rd, rs1, rs2)              \
    do {                              \
        uint64_t vm_v1 = VM_GET(rs1); \
        uint64_t vm_v2 = VM_GET(rs2); \
        VM_SET(rd, vm_v1 | vm_v2);    \
    } while (0)

#define XOR(rd, rs1, rs2)             \
    do {                              \
        uint64_t vm_v1 = VM_GET(rs1); \
        uint64_t vm_v2 = VM_GET(rs2); \
        VM_SET(rd, vm_v1 ^ vm_v2);    \
    } while (0)

#define SLL(rd, rs1, rs2)                   \
    do {                                    \
        uint64_t vm_v1 = VM_GET(rs1);       \
        uint64_t vm_v2 = VM_GET(rs2) & 63u; \
        VM_SET(rd, vm_v1 << vm_v2);         \
    } while (0)

#define SRL(rd, rs1, rs2)                   \
    do {                                    \
        uint64_t vm_v1 = VM_GET(rs1);       \
        uint64_t vm_v2 = VM_GET(rs2) & 63u; \
        VM_SET(rd, vm_v1 >> vm_v2);         \
    } while (0)

#define SRA(rd, rs1, rs2)                   \
    do {                                    \
        uint64_t vm_v1 = VM_GET(rs1);       \
        uint64_t vm_v2 = VM_GET(rs2);       \
        VM_SET(rd, vm_sra64(vm_v1, vm_v2)); \
    } while (0)

#define SLT(rd, rs1, rs2)                      \
    do {                                       \
        int64_t vm_v1 = (int64_t)VM_GET(rs1);  \
        int64_t vm_v2 = (int64_t)VM_GET(rs2);  \
        VM_SET(rd, (uint64_t)(vm_v1 < vm_v2)); \
    } while (0)

#define SLTU(rd, rs1, rs2)                     \
    do {                                       \
        uint64_t vm_v1 = VM_GET(rs1);          \
        uint64_t vm_v2 = VM_GET(rs2);          \
        VM_SET(rd, (uint64_t)(vm_v1 < vm_v2)); \
    } while (0)

#define ADDI(rd, rs1, imm)                          \
    do {                                            \
        uint64_t vm_v1 = VM_GET(rs1);               \
        uint64_t vm_imm = (uint64_t)(int64_t)(imm); \
        VM_SET(rd, vm_v1 + vm_imm);                 \
    } while (0)

#define ANDI(rd, rs1, imm)                          \
    do {                                            \
        uint64_t vm_v1 = VM_GET(rs1);               \
        uint64_t vm_imm = (uint64_t)(int64_t)(imm); \
        VM_SET(rd, vm_v1 & vm_imm);                 \
    } while (0)

#define ORI(rd, rs1, imm)                           \
    do {                                            \
        uint64_t vm_v1 = VM_GET(rs1);               \
        uint64_t vm_imm = (uint64_t)(int64_t)(imm); \
        VM_SET(rd, vm_v1 | vm_imm);                 \
    } while (0)

#define XORI(rd, rs1, imm)                          \
    do {                                            \
        uint64_t vm_v1 = VM_GET(rs1);               \
        uint64_t vm_imm = (uint64_t)(int64_t)(imm); \
        VM_SET(rd, vm_v1 ^ vm_imm);                 \
    } while (0)

#define SLTI(rd, rs1, imm)                      \
    do {                                        \
        int64_t vm_v1 = (int64_t)VM_GET(rs1);   \
        int64_t vm_imm = (int64_t)(imm);        \
        VM_SET(rd, (uint64_t)(vm_v1 < vm_imm)); \
    } while (0)

#define SLTIU(rd, rs1, imm)                         \
    do {                                            \
        uint64_t vm_v1 = VM_GET(rs1);               \
        uint64_t vm_imm = (uint64_t)(int64_t)(imm); \
        VM_SET(rd, (uint64_t)(vm_v1 < vm_imm));     \
    } while (0)

#define SLLI(rd, rs1, imm)                         \
    do {                                           \
        uint64_t vm_v1 = VM_GET(rs1);              \
        uint64_t vm_imm = ((uint64_t)(imm)) & 63u; \
        VM_SET(rd, vm_v1 << vm_imm);               \
    } while (0)

#define SRLI(rd, rs1, imm)                         \
    do {                                           \
        uint64_t vm_v1 = VM_GET(rs1);              \
        uint64_t vm_imm = ((uint64_t)(imm)) & 63u; \
        VM_SET(rd, vm_v1 >> vm_imm);               \
    } while (0)

#define SRAI(rd, rs1, imm)                   \
    do {                                     \
        uint64_t vm_v1 = VM_GET(rs1);        \
        uint64_t vm_imm = (uint64_t)(imm);   \
        VM_SET(rd, vm_sra64(vm_v1, vm_imm)); \
    } while (0)

#define MUL(rd, rs1, rs2)             \
    do {                              \
        uint64_t vm_v1 = VM_GET(rs1); \
        uint64_t vm_v2 = VM_GET(rs2); \
        VM_SET(rd, vm_v1 * vm_v2);    \
    } while (0)

#define DIV(rd, rs1, rs2)                               \
    do {                                                \
        int64_t vm_v1 = (int64_t)VM_GET(rs1);           \
        int64_t vm_v2 = (int64_t)VM_GET(rs2);           \
        if (vm_v2 == 0) {                               \
            vm_trap("division by zero");                \
        } else if (vm_v1 == INT64_MIN && vm_v2 == -1) { \
            VM_SET(rd, (uint64_t)INT64_MIN);            \
        } else {                                        \
            VM_SET(rd, (uint64_t)(vm_v1 / vm_v2));      \
        }                                               \
    } while (0)

#define DIVU(rd, rs1, rs2)               \
    do {                                 \
        uint64_t vm_v1 = VM_GET(rs1);    \
        uint64_t vm_v2 = VM_GET(rs2);    \
        if (vm_v2 == 0) {                \
            vm_trap("division by zero"); \
        } else {                         \
            VM_SET(rd, vm_v1 / vm_v2);   \
        }                                \
    } while (0)

#define REM(rd, rs1, rs2)                               \
    do {                                                \
        int64_t vm_v1 = (int64_t)VM_GET(rs1);           \
        int64_t vm_v2 = (int64_t)VM_GET(rs2);           \
        if (vm_v2 == 0) {                               \
            vm_trap("division by zero");                \
        } else if (vm_v1 == INT64_MIN && vm_v2 == -1) { \
            VM_SET(rd, 0);                              \
        } else {                                        \
            VM_SET(rd, (uint64_t)(vm_v1 % vm_v2));      \
        }                                               \
    } while (0)

#define REMU(rd, rs1, rs2)               \
    do {                                 \
        uint64_t vm_v1 = VM_GET(rs1);    \
        uint64_t vm_v2 = VM_GET(rs2);    \
        if (vm_v2 == 0) {                \
            vm_trap("division by zero"); \
        } else {                         \
            VM_SET(rd, vm_v1 % vm_v2);   \
        }                                \
    } while (0)

/* ------------------------------------------------------------------------- */
/* Memory                                                                    */
/* ------------------------------------------------------------------------- */

#define LB(rd, rs1, imm)                                           \
    do {                                                           \
        uint64_t vm_addr = VM_GET(rs1) + (uint64_t)(int64_t)(imm); \
        uint64_t vm_value = vm_load_le(vm_addr, 1);                \
        VM_SET(rd, (uint64_t)(int64_t)(int8_t)vm_value);           \
    } while (0)

#define LBU(rd, rs1, imm)                                          \
    do {                                                           \
        uint64_t vm_addr = VM_GET(rs1) + (uint64_t)(int64_t)(imm); \
        uint64_t vm_value = vm_load_le(vm_addr, 1);                \
        VM_SET(rd, vm_value);                                      \
    } while (0)

#define LH(rd, rs1, imm)                                           \
    do {                                                           \
        uint64_t vm_addr = VM_GET(rs1) + (uint64_t)(int64_t)(imm); \
        uint64_t vm_value = vm_load_le(vm_addr, 2);                \
        VM_SET(rd, (uint64_t)(int64_t)(int16_t)vm_value);          \
    } while (0)

#define LHU(rd, rs1, imm)                                          \
    do {                                                           \
        uint64_t vm_addr = VM_GET(rs1) + (uint64_t)(int64_t)(imm); \
        uint64_t vm_value = vm_load_le(vm_addr, 2);                \
        VM_SET(rd, vm_value);                                      \
    } while (0)

#define LW(rd, rs1, imm)                                           \
    do {                                                           \
        uint64_t vm_addr = VM_GET(rs1) + (uint64_t)(int64_t)(imm); \
        uint64_t vm_value = vm_load_le(vm_addr, 4);                \
        VM_SET(rd, (uint64_t)(int64_t)(int32_t)vm_value);          \
    } while (0)

#define LWU(rd, rs1, imm)                                          \
    do {                                                           \
        uint64_t vm_addr = VM_GET(rs1) + (uint64_t)(int64_t)(imm); \
        uint64_t vm_value = vm_load_le(vm_addr, 4);                \
        VM_SET(rd, vm_value);                                      \
    } while (0)

#define LD(rd, rs1, imm)                                           \
    do {                                                           \
        uint64_t vm_addr = VM_GET(rs1) + (uint64_t)(int64_t)(imm); \
        uint64_t vm_value = vm_load_le(vm_addr, 8);                \
        VM_SET(rd, vm_value);                                      \
    } while (0)

#define SB(rs2, rs1, imm)                                          \
    do {                                                           \
        uint64_t vm_addr = VM_GET(rs1) + (uint64_t)(int64_t)(imm); \
        uint64_t vm_value = VM_GET(rs2);                           \
        vm_store_le(vm_addr, vm_value, 1);                         \
    } while (0)

#define SH(rs2, rs1, imm)                                          \
    do {                                                           \
        uint64_t vm_addr = VM_GET(rs1) + (uint64_t)(int64_t)(imm); \
        uint64_t vm_value = VM_GET(rs2);                           \
        vm_store_le(vm_addr, vm_value, 2);                         \
    } while (0)

#define SW(rs2, rs1, imm)                                          \
    do {                                                           \
        uint64_t vm_addr = VM_GET(rs1) + (uint64_t)(int64_t)(imm); \
        uint64_t vm_value = VM_GET(rs2);                           \
        vm_store_le(vm_addr, vm_value, 4);                         \
    } while (0)

#define SD(rs2, rs1, imm)                                          \
    do {                                                           \
        uint64_t vm_addr = VM_GET(rs1) + (uint64_t)(int64_t)(imm); \
        uint64_t vm_value = VM_GET(rs2);                           \
        vm_store_le(vm_addr, vm_value, 8);                         \
    } while (0)

/* ------------------------------------------------------------------------- */
/* Control flow, calls and labels                                            */
/* ------------------------------------------------------------------------- */

#define LABEL(name) \
    name:
#define J(label) \
    do { goto label; } while (0)

#define BEQ(rs1, rs2, label)                        \
    do {                                            \
        if (VM_GET(rs1) == VM_GET(rs2)) goto label; \
    } while (0)

#define BNE(rs1, rs2, label)                        \
    do {                                            \
        if (VM_GET(rs1) != VM_GET(rs2)) goto label; \
    } while (0)

#define BLT(rs1, rs2, label)                                         \
    do {                                                             \
        if ((int64_t)VM_GET(rs1) < (int64_t)VM_GET(rs2)) goto label; \
    } while (0)

#define BLTU(rs1, rs2, label)                      \
    do {                                           \
        if (VM_GET(rs1) < VM_GET(rs2)) goto label; \
    } while (0)

#define CALL(symbol) \
    do { symbol(); } while (0)

#define CALLR(rs)                                                        \
    do {                                                                 \
        void (*vm_target)(void) = (void (*)(void))(uintptr_t)VM_GET(rs); \
        vm_target();                                                     \
    } while (0)

#define RET() \
    do { return; } while (0)

#define ECALL()                              \
    do {                                     \
        long vm_result;                      \
        uint64_t vm_sp = VM_GET(VM_SP);      \
        vm_result = syscall(                 \
            (long)VM_GET(VM_A0),             \
            (long)VM_GET(VM_A1),             \
            (long)VM_GET(VM_A2),             \
            (long)VM_GET(VM_A3),             \
            (long)vm_load_le(vm_sp + 0u, 8), \
            (long)vm_load_le(vm_sp + 8u, 8), \
            (long)vm_load_le(vm_sp + 16u, 8) \
        );                                   \
        VM_SET(VM_A0, (uint64_t)vm_result);  \
    } while (0)

/* ------------------------------------------------------------------------- */
/* Entry point wrapper                                                       */
/* ------------------------------------------------------------------------- */

#define VM_MAIN(entry)                         \
    int main(int argc, char **argv) {          \
        int vm_exit_code;                      \
        vm_init(argc, argv);                   \
        entry();                               \
        vm_exit_code = (int)(int32_t)r[VM_A0]; \
        vm_cleanup();                          \
        return vm_exit_code;                   \
    }

#endif /* VM_H */
