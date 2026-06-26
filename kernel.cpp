__asm("jmp kmain");
#define VIDEO_BUF_PTR (0xb8000)
#define COLOR_OF_SYMBOLS (0x7ddf)
#define IDT_TYPE_INTR (0x0E)
#define IDT_TYPE_TRAP (0x0F)
#define LSHIFT_PRESS   0x2A  // Левый Shift нажат
#define LSHIFT_RELEASE 0xAA  // Левый Shift отпущен (0x2A + 0x80)
#define PIC1_PORT 0x20
#define CURSOR_PORT (0x3D4)
#define VIDEO_WIDTH (80) // Ширина текстового экрана
#define INT_MAX 2147483647
#define INT_MIN (-2147483647 - 1)
#define LLONG_MAX 9223372036854775807LL
#define LLONG_MIN (-9223372036854775807LL - 1LL)


// Селектор секции кода, установленный загрузчиком ОС
#define GDT_CS (0x8)
void clean_terminal();
void shutdown_command();
void info_command(int strnum);
void out_sym(char* ptr);
char color;
int cursor_pos = 0;
int count_of_input = 0;
int begin_of_input = 0;
char* expr_ptr;
int expr_error;
// Структура описывает данные об обработчике прерывания
struct idt_entry
{
    unsigned short base_lo; // Младшие биты адреса обработчика
    unsigned short segm_sel; // Селектор сегмента кода
    unsigned char always0; // Этот байт всегда 0
    unsigned char flags; // Флаги тип. Флаги: P, DPL, Типы - это константы - IDT_TYPE...
    unsigned short base_hi; // Старшие биты адреса обработчика
} __attribute__((packed)); // Выравнивание запрещено
// Структура, адрес которой передается как аргумент команды lidt
struct idt_ptr
{
    unsigned short limit;
    unsigned int base;
} __attribute__((packed)); // Выравнивание запрещено
struct idt_entry g_idt[256]; // Реальная таблица IDT
struct idt_ptr g_idtp; // Описатель таблицы для команды lidt
// Чтение одного байта из порта
void skip_spaces() {
    while (*expr_ptr == ' ') expr_ptr++;
}
int check_add_overflow(int a, int b, int* res) {
    long long tmp = (long long)a + b;
    if (tmp > INT_MAX || tmp < INT_MIN) return 1;
    *res = (int)tmp;
    return 0;
}

int check_mul_overflow(int a, int b, int* res) {
    long long tmp = (long long)a * b;
    if (tmp > INT_MAX || tmp < INT_MIN) return 1;
    *res = (int)tmp;
    return 0;
}
long long parse_number() {        //функция для считывания введенного числа
    skip_spaces();
    if (*expr_ptr < '0' || *expr_ptr > '9') {
        expr_error = 1;
        return 0;
    }
    long long result = 0;
    while (*expr_ptr >= '0' && *expr_ptr <= '9') {
        if (result > LLONG_MAX / 10 ||
            (result == LLONG_MAX / 10 && (*expr_ptr - '0') > LLONG_MAX % 10))
        {
            expr_error = 2;
            return 0;
        }
        result = result * 10 + (*expr_ptr - '0');
        expr_ptr++;
    }
    return result;
}
int parse_factor() {   //функция для считывания числа с учетом знака
    skip_spaces();
    int sign = 1;
    while (*expr_ptr == '+' || *expr_ptr == '-') {
        if (*expr_ptr == '-') sign = -sign;
        expr_ptr++;
    }
    long long result = parse_number();
    if (expr_error) return 0;
    if (sign == -1) {
        result = -result;
    }
    if (result < INT_MIN || result > INT_MAX) {
        expr_error = 2;
        return 0;
    }
    return (int)result;
}
int parse_term() {
    int left = parse_factor();
    while (!expr_error) {
        skip_spaces();
        if (*expr_ptr == '*' || *expr_ptr == '/') {
            char op = *expr_ptr++;
            int right = parse_factor();
            if (expr_error) return 0;
            int tmp;
            if (op == '*') {
                if (check_mul_overflow(left, right, &tmp)) {
                    expr_error = 2;
                    return 0;
                }
                left = tmp;
            }
            else {
                if (right == 0) {
                    expr_error = 3;
                    return 0;
                }
                left = left / right;
            }
        }
        else break;
    }
    return left;
}
int parse_expr() {
    int left = parse_term();
    while (!expr_error) {
        skip_spaces();
        if (*expr_ptr == '+' || *expr_ptr == '-') {
            char op = *expr_ptr++;
            int right = parse_term();
            if (expr_error) return 0;
            int tmp;
            if (op == '+') {
                if (check_add_overflow(left, right, &tmp)) {
                    expr_error = 2;
                    return 0;
                }
                left = tmp;
            }
            else {
                if (check_add_overflow(left, -right, &tmp)) {
                    expr_error = 2;
                    return 0;
                }
                left = tmp;
            }
        }
        else break;
    }
    return left;
}
int expr_eval(char* str, int* result) {
    expr_ptr = str;
    expr_error = 0;
    *result = parse_expr();
    skip_spaces();
    if (*expr_ptr != '\0' && !expr_error) {
        expr_error = 1;
    }
    return expr_error;
}
static inline unsigned char inb(unsigned short port) {
    unsigned char data;
    // asm volatile: ассемблерная вставка
    // "inb %w1, %b0" : инструкция inb (читает порт)
    // "=a" (data) : результат кладется в регистр AL, затем в data
    // "Nd" (port) : port загружается в регистр DX (или константа)
    asm volatile ("inb %w1, %b0" : "=a" (data) : "Nd" (port));
    return data;
}

// Запись одного байта в порт
static inline void outb(unsigned short port, unsigned char data) {
    // "outb %b0, %w1" : инструкция outb (пишет в порт)
    // : "a" (data), "Nd" (port) : data в AL, port в DX
    asm volatile ("outb %b0, %w1" : : "a" (data), "Nd" (port));
}
//запись двух байт в порт
static inline void outw(unsigned short port, unsigned short data) {
    asm volatile ("outw %w0, %w1" : : "a" (data), "Nd" (port));
}
void cursor_moveto(unsigned int strnum, unsigned int pos)
{
    unsigned short new_pos = (strnum * VIDEO_WIDTH) + pos;
    if (new_pos < 2000) {
        outb(CURSOR_PORT, 0x0F);
        outb(CURSOR_PORT + 1, (unsigned char)(new_pos & 0xFF));
        outb(CURSOR_PORT, 0x0E);
        outb(CURSOR_PORT + 1, (unsigned char)((new_pos >> 8) & 0xFF));
    }
    else {
        clean_terminal();
    }
}
void out_str(int color, char* ptr, unsigned int strnum)
{
  unsigned char* video_buf = (unsigned char*) VIDEO_BUF_PTR;
  video_buf += 80*2 * strnum;
  while (*ptr)
  {
    video_buf[0] = (unsigned char) *ptr; // Символ (код)
    video_buf[1] = color; // Цвет символа и фона
    video_buf += 2;
    cursor_pos++;
    ptr++;
  }
  int x = cursor_pos % 80;
  cursor_pos += (80 - x);
  int y = cursor_pos / 80;
  cursor_moveto(y, 0);
}
void out_sym(char* ptr)
{
    unsigned char* video_buf = (unsigned char*)(VIDEO_BUF_PTR + 2 * cursor_pos);
    video_buf[0] = (unsigned char)*ptr; // Символ (код)
    video_buf[1] = color; // Цвет символа и фона
    cursor_pos++;
    int x = cursor_pos % 80;
    int y = cursor_pos / 80;
    cursor_moveto(y, x);
}
void clean_terminal()
{
    unsigned char* video_buf = (unsigned char*)VIDEO_BUF_PTR;
    for (int i = 0; i < 2 * 80 * 25; i += 2) {
        video_buf[i] = ' ';
        video_buf[i + 1] = color;
    }
    cursor_moveto(0, 0);
    cursor_pos = 0;
}
void backspace()
{
    if (count_of_input > 0) {
        cursor_pos--;
        char a = ' ';
        out_sym(&a);
        cursor_pos--;
        int x = cursor_pos % 80;
        int y = cursor_pos / 80;
        count_of_input--;
        cursor_moveto(y, x);
    }
}
// Функция сравнения строк (возвращает 0 если строки равны)
int strcmp(char* str1, char* str2)
{
    int i = 0;
    while (str1[i] != '\0' && str2[i] != '\0') {
        if (str1[i] != str2[i]) {
            return str1[i] - str2[i];
        }
        i++;
    }
    return str1[i] - str2[i];
}
int strncmp(char* s1, char* s2, int n)
{
    for (int i = 0; i < n; i++)
    {
        if (s1[i] != s2[i])
            return (unsigned char)s1[i] - (unsigned char)s2[i];
        if (s1[i] == '\0')
            return 0;
    }
    return 0;
}
void enter()
{
    char input_buffer[41];
    unsigned char* video_buf = (unsigned char*)VIDEO_BUF_PTR;

    for (int i = 0; i < count_of_input; i++) {
        int pos = begin_of_input + i;
        if (pos < 2000) { 
            input_buffer[i] = (char)video_buf[pos * 2];
        }
    }
    input_buffer[count_of_input] = '\0';

    cursor_pos = ((cursor_pos / 80) + 1) * 80;
    int x = cursor_pos % 80;
    int y = cursor_pos / 80;
    cursor_moveto(y, x);
    if (strcmp(input_buffer, "info") == 0) {
        info_command(y);
    }
    else if (strcmp(input_buffer, "shutdown") == 0) {
        shutdown_command();
    }
    else if (strncmp("expr ", input_buffer, 5) == 0) {
        int result;
        int err = expr_eval(input_buffer + 5, &result);
        if (err == 0) {
            char buf[40] = "Result: ";
            int i = 8;
            int num = result;
            if (num == 0) {
                buf[i++] = '0';
            }
            else {
                if (num < 0) {
                    buf[i++] = '-';
                    num = -num;
                }
                char tmp[12];
                int j = 0;
                while (num > 0) {
                    tmp[j++] = '0' + (num % 10);
                    num /= 10;
                }
                while (j--)
                    buf[i++] = tmp[j];
            }
            buf[i] = '\0';
            out_str(color, buf, y);
        }
        else if (err == 1) {
            out_str(color, "Error: expression is incorrect", y);
        }
        else if (err == 2) {
            out_str(color, "Error: integer overflow", y);
        }
        else if (err == 3) {
            out_str(color, "Error: division by 0", y);
        }
    }
    else {
        // Если команда не распознана, выводим сообщение
        char* unknown_msg = "Unknown command";
        out_str(color, unknown_msg, y);
    }
    begin_of_input = cursor_pos;
    count_of_input = 0;

    x = cursor_pos % 80;
    y = cursor_pos / 80;
    cursor_moveto(y, x);
}
void default_intr_handler()
{
    asm("pusha");
    // ... (реализация обработки)
    asm("popa; leave; iret");
}
char scancode_to_ascii[128] = {
    0,   27,  '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0,   'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
    0,   '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0,
    '*', 0,   ' '
};

// Символы с Shift
char scancode_to_ascii_shift[128] = {
    0,   27,  '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
    '\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n',
    0,   'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~',
    0,   '|', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0,
    '*', 0,   ' '
};
bool shift_pressed = 0;
char input_sym;
void keyb_handler()
{
    asm("pushal");
    // Обработка поступивших данных
    if (inb(0x64) & 0x01)
    {
        unsigned char scan_code;
        unsigned char state;
        scan_code = inb(0x60); // Считывание символа с PS/2 клавиатуры
        if (scan_code == LSHIFT_PRESS) {
            shift_pressed = 1;
        }
        else if (scan_code == LSHIFT_RELEASE) {
            shift_pressed = 0;
        }
        if (scan_code < 128)// Скан-коды выше 128 - это отпускание клавиши
        {
            if (scan_code == 14)backspace();
            else if (scan_code == 28)enter();
            else {
                if (shift_pressed)
                    input_sym = scancode_to_ascii_shift[scan_code];
                else
                    input_sym = scancode_to_ascii[scan_code];

                if (input_sym != 0 && count_of_input <= 40) {  // Если символ существует
                    out_sym(&input_sym);
                    count_of_input++;
                }
            }
        }
    }

    // Отправка контроллеру 8259 нотификации о том, что прерывание обработано
    outb(PIC1_PORT, 0x20);
    asm("popal; leave; iretl");
}
typedef void (*intr_handler)();
void intr_reg_handler(int num, unsigned short segm_sel, unsigned short
    flags, intr_handler hndlr)
{
    unsigned int hndlr_addr = (unsigned int)hndlr;
    g_idt[num].base_lo = (unsigned short)(hndlr_addr & 0xFFFF);
    g_idt[num].segm_sel = segm_sel;
    g_idt[num].always0 = 0;
    g_idt[num].flags = flags;
    g_idt[num].base_hi = (unsigned short)(hndlr_addr >> 16);
}
// Функция инициализации системы прерываний: заполнение массива с адресами обработчиков
void intr_init()
{
    int i;
    int idt_count = sizeof(g_idt) / sizeof(g_idt[0]);
    for (i = 0; i < idt_count; i++)
        intr_reg_handler(i, GDT_CS, 0x80 | IDT_TYPE_INTR,
            default_intr_handler); // segm_sel=0x8, P=1, DPL=0, Type=Intr
}
void intr_start()
{
    int idt_count = sizeof(g_idt) / sizeof(g_idt[0]);
    g_idtp.base = (unsigned int)(&g_idt[0]);
    g_idtp.limit = (sizeof(struct idt_entry) * idt_count) - 1;
    asm("lidt %0" : : "m" (g_idtp));
}
void intr_enable()
{
    asm("sti");
}
void intr_disable()
{
    asm("cli");
}
void cursor_enable()
{
    // Включаем курсор (форма - нижнее подчеркивание)
    outb(CURSOR_PORT, 0x0A);     // Регистр внешнего вида курсора(старшие биты)
    outb(CURSOR_PORT + 1, 0x0E);

    outb(CURSOR_PORT, 0x0B);     // Регистр внешнего вида курсора(младшие биты)
    outb(CURSOR_PORT + 1, 0x0F); // Заканчивается на 15-й строке
}
void info_command(int strnum)
{
    char* buf;

    if (color == 0x1)
        buf = "Chosen color: blue";
    else if (color == 0x2)
        buf = "Chosen color: green";
    else if (color == 0x4)
        buf = "Chosen color: red";
    else if (color == 0x8)
        buf = "Chosen color: gray";
    else if (color == 0xE)
        buf = "Chosen color: yellow";
    else if (color == 0xF)
        buf = "Chosen color: white";
    else
        buf = "Chosen color: ?";
    out_str(color, "CalcOS v1.0", strnum++);
    out_str(color, "Author: it's me", strnum++);
    out_str(color, "Assembler: NASM", strnum++);
    out_str(color, "Compiler: GCC", strnum++);
    out_str(color, buf, strnum);
}

void shutdown_command() {
    outw(0x604, 0x2000);  // ACPI shutdown для QEMU
}
extern "C" int kmain()
{
  color = *(char*)0x7ddf;
  cursor_enable();
  clean_terminal();
  char* hello = "Welcome to CalcOS!";
  // Вывод строки
  out_str(color, hello, 0);
  //out_str(color, hello, 1);
  //out_str(color, hello, 2);
  //out_str(color, hello, 3);
  //out_str(color, hello, 4);
  //out_str(color, hello, 5);
  //out_str(color, hello, 6);
  //out_str(color, hello, 7);
  //out_str(color, hello, 8);
  //out_str(color, hello, 9);
  //out_str(color, hello, 10);
  //out_str(color, hello, 11);
  //out_str(color, hello, 12);
  //out_str(color, hello, 13);
  //out_str(color, hello, 14);
  //out_str(color, hello, 15);
  //out_str(color, hello, 16);
  //out_str(color, hello, 17);
  //out_str(color, hello, 18);
  //out_str(color, hello, 19);
  //out_str(color, hello, 20);
  //out_str(color, hello, 21);
  //out_str(color, hello, 22);
  //out_str(color, hello, 23);
  begin_of_input = cursor_pos;
  intr_init();
  intr_reg_handler(0x09, GDT_CS, 0x80 | IDT_TYPE_INTR, keyb_handler);//регистрация прерывания клавиатуры
  outb(PIC1_PORT + 1, 0xFF ^ 0x02);
  intr_start();
  intr_enable();
  // Бесконечный цикл
  while(1)
  {
    asm("hlt");
  }
  return 0;
}
