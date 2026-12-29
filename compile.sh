#!/bin/sh

CHIBICC=./build/third_party/chibicc/chibicc
VM_INC=./vm/include
RUNTIME=./vm/src/vm_runtime.c
BUILD_DIR=./build/asd

mkdir -p $BUILD_DIR

./build/compiler -o $BUILD_DIR/program.c $1

NREGS=$(awk '/^#define NREGS /{print $3; exit}' $BUILD_DIR/program.c)

"$CHIBICC" -c -o $BUILD_DIR/program.o -I"$VM_INC" -DNREGS="$NREGS" $BUILD_DIR/program.c
"$CHIBICC" -c -o $BUILD_DIR/vm_runtime.o -I"$VM_INC" -DNREGS="$NREGS" "$RUNTIME"

cc -o $2 $BUILD_DIR/program.o $BUILD_DIR/vm_runtime.o