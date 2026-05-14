; 使用 32 位保护模式
bits 32
section .text

; 多引导头 (Multiboot) – 让 GRUB 能识别并加载这个内核
align 4
dd 0x1BADB002              ; magic number
dd 0x00                    ; flags
dd - (0x1BADB002 + 0x00)   ; 校验和，使得 magic + flags + checksum = 0

global start               ; 链接器入口点
extern kmain               ; kmain 定义在 kernel.c 中

start:
    cli                    ; 关闭中断,此时IDT还是空的，如果来中断会导致CPU崩溃
    mov esp, stack_space   ; 设置栈指针
    call kmain             ; 调用 C 语言内核主函数
    hlt                    ; CPU 停机

; .bss 段用于未初始化的静态变量
section .bss
resb 8192                  ; 预留 8KB 栈空间
stack_space:               ; 栈顶地址