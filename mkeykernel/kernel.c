#include "keyboard_map.h"

/* 屏幕参数 */
#define LINES 25
#define COLUMNS_IN_LINE 80
#define BYTES_FOR_EACH_ELEMENT 2  // 每个字符占2字节（字符+属性）
#define SCREENSIZE BYTES_FOR_EACH_ELEMENT * COLUMNS_IN_LINE * LINES // 总显存大小


/* 键盘硬件端口 */
#define KEYBOARD_DATA_PORT 0x60    /* 数据端口 */
#define KEYBOARD_STATUS_PORT 0x64  /* 状态端口 */

/* IDT 相关 */
#define IDT_SIZE 256               /* IDT 最多 256 个中断 */
#define INTERRUPT_GATE 0x8e        /* 中断门类型（存在 + 32位 + 特权级0） */
#define KERNEL_CODE_SEGMENT_OFFSET 0x08  /* 内核代码段选择子 */

/* 特殊按键 */
#define ENTER_KEY_CODE 0x1C        /* 回车键扫描码 */

/* 外部函数声明 */
extern unsigned char keyboard_map[128];
extern void keyboard_handler(void);
extern char read_port(unsigned short port);
extern void write_port(unsigned short port, unsigned char data);
extern void load_idt(unsigned long *idt_ptr);

/* 全局变量 */
unsigned int current_loc = 0;      /* 当前光标位置（显存索引） */
char *vidptr = (char*)0xb8000;      /* 显存基址 */

/* IDT 条目结构 */
struct IDT_entry {
    unsigned short int offset_lowerbits;  /* 中断处理函数地址低16位 */
    unsigned short int selector;          /* 代码段选择子 */
    unsigned char zero;                   /* 保留，必须为0 */
    unsigned char type_attr;              /* 类型和属性（中断门/陷阱门等） */
    unsigned short int offset_higherbits; /* 中断处理函数地址高16位 */
};

struct IDT_entry IDT[IDT_SIZE];  /* IDT 表 */

/* ========== 屏幕输出函数 ========== */

/* 清除整个屏幕 */
void clear_screen(void) {
    unsigned int i = 0;
    while (i < SCREENSIZE) {
        vidptr[i++] = ' ';      /* 空格字符 */
        vidptr[i++] = 0x07;     /* 属性：黑底灰字 */
    }
}

/* 打印字符串（不自动换行） */
void kprint(const char *str) {
    unsigned int i = 0;
    while (str[i] != '\0') {
        vidptr[current_loc++] = str[i++];  /* 字符 */
        vidptr[current_loc++] = 0x07;      /* 属性 */
    }
}

/* 换行：移动到下一行开头 */
void kprint_newline(void) {
    unsigned int line_size = BYTES_FOR_EACH_ELEMENT * COLUMNS_IN_LINE;
    /* 当前行起始位置 = 当前位置 - (当前位置 % 行大小) */
    /* 下一行起始位置 = 当前行起始位置 + 行大小 */
    current_loc = current_loc + (line_size - current_loc % (line_size));
}

/* ========== 中断和键盘初始化 ========== */

void idt_init(void) {
    unsigned long keyboard_address;
    unsigned long idt_address;
    unsigned long idt_ptr[2];  /* 第一个元素：limit，第二个：base */

    /* 1. 设置键盘中断（IRQ1 → 中断向量0x21）的 IDT 条目 */
    keyboard_address = (unsigned long)keyboard_handler;  /* 汇编函数地址 */
    IDT[0x21].offset_lowerbits = keyboard_address & 0xffff;
    IDT[0x21].selector = KERNEL_CODE_SEGMENT_OFFSET;
    IDT[0x21].zero = 0;
    IDT[0x21].type_attr = INTERRUPT_GATE;
    IDT[0x21].offset_higherbits = (keyboard_address & 0xffff0000) >> 16;

	
    /* 2. 初始化 PIC（8259A 可编程中断控制器） */
    /* 
     * ICW1: 初始化命令字1（边沿触发、级联、需要 ICW4）
	 * 命令端口 0x20/0xA0，数据端口 0x21/0xA1
     * PIC1 端口 0x20, PIC2 端口 0xA0
	 * ICW2: 中断向量偏移（重映射 IRQ0-7 到 0x20-0x27，IRQ8-15 到 0x28-0x2F）
	 * ICW3: 级联设置（主 PIC 的 IRQ2 连接从 PIC）
	 * ICW4: 环境信息（8086 模式，非缓冲，自动结束）
	 *        Ports
	 *	   PIC1	  PIC2
	 * Command 0x20	 0xA0
	 * Data	   0x21	 0xA1
	 */

    write_port(0x20, 0x11); // ICW1: 初始化主PIC
    write_port(0xA0, 0x11); // ICW1: 初始化从PIC

	/* ICW2 - remap offset address of IDT */
	/*
	* In x86 protected mode, we have to remap the PICs beyond 0x20 because
	* Intel have designated the first 32 interrupts as "reserved" for cpu exceptions
	*/

    /* ICW2: 重映射 IRQ 偏移量
     * IRQ0-7 → 中断向量 0x20-0x27
     * IRQ8-15 → 中断向量 0x28-0x2F
     * 因为 Intel 保留了前 0x00-0x1F 作为 CPU 异常
     */
    write_port(0x21, 0x20); // 主片 IRQ0 → 0x20 (32) 中断向量从0x20开始
    write_port(0xA1, 0x28); // 从片 IRQ8 → 0x28 (40) 中断向量从0x28开始

    /* ICW3: 级联设置
     */
    write_port(0x21, 0x00); // 主片没有连接其他设备，位掩码 0000 0000
    write_port(0xA1, 0x00); // 从片没有连接其他设备，位掩码 0000 0000

    /* ICW4: 环境信息 */
    write_port(0x21, 0x01); // 8086模式，非自动EOI，非缓冲
    write_port(0xA1, 0x01); // 8086模式，非自动EOI，非缓冲

    /* 3. 屏蔽所有中断（后面只开启键盘） */
    write_port(0x21, 0xff);
    write_port(0xA1, 0xff);

    /* 4. 填充 IDT 描述符并加载 */
    idt_address = (unsigned long)IDT;
   	idt_ptr[0] = (sizeof (struct IDT_entry) * IDT_SIZE) + ((idt_address & 0xffff) << 16);
    idt_ptr[1] = idt_address >> 16;

    load_idt(idt_ptr);
}

/* 键盘初始化：仅开启 IRQ1 启用键盘中断*/
void kb_init(void) {
    /* 0xFD = 11111101：只清除 IRQ1 的屏蔽位 */
    write_port(0x21, 0xFD);
}

/* ========== 键盘中断处理主函数 ========== */
void keyboard_handler_main(void) {
    unsigned char status;
    char keycode;

    /* 发送 EOI（中断结束信号）给 PIC, 可以立即响应其他中断 */
    write_port(0x20, 0x20);  /* 写 0x20 到主 PIC 的 EOI 端口 */

    status = read_port(KEYBOARD_STATUS_PORT);
    /* 检查状态寄存器最低位：1 表示输出缓冲区非空 */
    if (status & 0x01) {
        keycode = read_port(KEYBOARD_DATA_PORT);
        if (keycode < 0)
            return;

        /* 回车换行 */
        if (keycode == ENTER_KEY_CODE) {
            kprint_newline();
            return;
        }

        /* 将扫描码通过映射表转换为 ASCII 并显示 */
        vidptr[current_loc++] = keyboard_map[(unsigned char)keycode];
        vidptr[current_loc++] = 0x07;
    }
}

/* ========== 内核主函数 ========== */
void kmain(void) {
    const char *str = "my first kernel with keyboard support";
    clear_screen();
    kprint(str);
    kprint_newline();

    idt_init();   /* 初始化 IDT 和 PIC */
    kb_init();    /* 开启键盘中断 */

    /* 死循环，等待中断发生 */
    while(1);
}