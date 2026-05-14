void kmain(void) {
    const char *str = "my first kernel";
    // 显存起始地址：文本模式 80x25，每个字符 2 字节（字符+属性）
    char *vidptr = (char*)0xb8000;
    unsigned int i = 0;          // 当前写到的位置
    unsigned int j = 0;          // 当前读到字符串的位置
    unsigned int screensize = 80 * 25 * 2;   // 总显存大小


    // 清屏：填充空格 + 属性 0x07（黑底灰字）
    while (j < screensize) {
        vidptr[j] = ' ';
        vidptr[j+1] = 0x07;
        j = j + 2;
    }

    j = 0;

    // 输出字符串
    while (str[j] != '\0') {
        vidptr[i] = str[j];      // 字符
        vidptr[i+1] = 0x07;      // 属性
        ++j;
        i = i + 2;
    }

    // 函数返回后，汇编中的 hlt 会执行，CPU 停在这里
    return;
}
