/*
 * Checks the runtime wrappers over syscalls and libc.
 */

#include "vm.h"

#include <fcntl.h>
#include <stdlib.h>

int main(void) {
    const char *path = "/tmp/vm_runtime_wrappers_test.tmp";
    unsigned char out[4] = { 'a', 'b', 'c', 'd' };
    unsigned char in[4] = { 0, 0, 0, 0 };
    unsigned char *heap;
    long fd;
    long count;

    fd = vm_open(path, O_CREAT | O_TRUNC | O_RDWR, 0644);
    if (fd < 0) return 1;

    count = vm_write(fd, out, 4);
    if (count != 4) return 2;
    if (vm_close(fd) != 0) return 3;

    fd = vm_open(path, O_RDONLY, 0);
    if (fd < 0) return 4;
    count = vm_read(fd, in, 4);
    if (count != 4) return 5;
    if (vm_close(fd) != 0) return 6;

    if (in[0] != 'a' || in[1] != 'b' || in[2] != 'c' || in[3] != 'd')
        return 7;

    /* Opening a non-existent file must return a negative error. */
    if (vm_open("/tmp/vm_runtime_wrappers_missing_file", O_RDONLY, 0) >= 0)
        return 8;

    heap = (unsigned char *)vm_malloc(64);
    if (heap == 0) return 9;
    heap[0] = 0x5a;
    if (heap[0] != 0x5a) return 10;
    vm_free(heap);

    unlink(path);
    return 0;
}
