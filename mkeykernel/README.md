# 编译汇编
nasm -f elf32 kernel.asm -o kasm.o

# 编译 C 文件
gcc -m32 -c kernel.c -o kc.o

# 链接
ld -m elf_i386 -T link.ld -o kernel kasm.o kc.o

# QEMU 测试
qemu-system-i386 -kernel kernel

# Resource
https://arjunsreedharan.org/post/99370248137/kernels-201-lets-write-a-kernel-with-keyboard
