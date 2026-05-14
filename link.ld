OUTPUT_FORMAT(elf32-i386)   # 生成 32 位 ELF 可执行文件
ENTRY(start)                # 入口点是 start（定义在 kernel.asm）

SECTIONS
{
    . = 0x100000;           # 内核加载到 1MB 物理地址
    .text : { *(.text) }    # 代码段
    .data : { *(.data) }    # 数据段
    .bss  : { *(.bss)  }    # BSS 段（未初始化数据）
}