bits 32
section .text

; ========== 多引导头 ==========
align 4
dd 0x1BADB002              ; magic
dd 0x00                    ; flags
dd - (0x1BADB002 + 0x00)   ; checksum

; ========== 导出符号供 C 调用 ==========
global start
global keyboard_handler    ; 中断处理函数
global read_port           ; I/O 端口读取
global write_port          ; I/O 端口写入
global load_idt            ; 加载 IDT

; ========== 导入 C 函数 ==========
extern kmain
extern keyboard_handler_main

; ========== I/O 端口操作 ==========
; unsigned char read_port(unsigned short port)
read_port:
    mov edx, [esp + 4]    ; 第一个参数（端口号）放入 edx
    in al, dx             ; 从端口 dx 读取一个字节到 al
    ret                   ; 返回值在 al（自动扩展为 eax）

; void write_port(unsigned short port, unsigned char data)
write_port:
    mov edx, [esp + 4]    ; 端口号
    mov al, [esp + 4 + 4] ; 写入一个字节的数据（跳过返回地址和第一个参数）
    out dx, al            ; 写入端口
    ret

; ========== IDT 加载 ==========
; void load_idt(unsigned long *idt_ptr)
load_idt:
    mov edx, [esp + 4]    ; 获取IDT描述符指针，idt_ptr 指针
    lidt [edx]            ; Load IDT - 将IDT地址加载到CPU寄存器
    sti                   ; 开中断（允许 CPU 响应外部中断）
    ret

; ========== 键盘中断处理程序 ==========
keyboard_handler:
    call keyboard_handler_main  ; 调用 C 层处理逻辑
    iretd                        ; 中断返回（恢复寄存器并开中断）

; ========== 内核入口 ==========
start:
    cli                   ; 关中断,此时IDT还是空的，如果来中断会导致CPU崩溃
    mov esp, stack_space  ; 设置栈
    call kmain            ; 调用 C 主函数
    hlt                   ; 正常情况下不会执行到这里

; ========== BSS 段（栈空间）==========
section .bss
resb 8192                 ; 8KB 栈
stack_space:
