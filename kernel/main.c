#include <stddef.h>
#include <stdint.h>

#define MB2_MAGIC 0x36d76289u
#define COM1 0x3F8u
#define VGA ((volatile uint16_t *)0xB8000)
#define WIDTH 80u
#define HEIGHT 25u
#define CMD_SIZE 128u

static size_t row, col;

static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}
static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}
static void update_cursor(void) {
    uint16_t position = (uint16_t)(row * WIDTH + col);
    outb(0x3D4, 0x0F);
    outb(0x3D5, (uint8_t)(position & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (uint8_t)(position >> 8));
}
static void enable_cursor(void) {
    outb(0x3D4, 0x0A);
    uint8_t start = inb(0x3D5);
    outb(0x3D4, 0x0A);
    outb(0x3D5, (uint8_t)(start & (uint8_t)~0x20u));
}
static void serial_init(void) {
    outb(COM1 + 1, 0); outb(COM1 + 3, 0x80);
    outb(COM1, 3); outb(COM1 + 1, 0);
    outb(COM1 + 3, 3); outb(COM1 + 2, 0xC7); outb(COM1 + 4, 0x0B);
}
static void serial_putc(char c) {
    while ((inb(COM1 + 5) & 0x20u) == 0) __asm__ volatile ("pause");
    outb(COM1, (uint8_t)c);
}
static void scroll(void) {
    for (size_t y = 1; y < HEIGHT; ++y)
        for (size_t x = 0; x < WIDTH; ++x)
            VGA[(y - 1) * WIDTH + x] = VGA[y * WIDTH + x];
    for (size_t x = 0; x < WIDTH; ++x)
        VGA[(HEIGHT - 1) * WIDTH + x] = (uint16_t)(' ' | 0x0F00);
    row = HEIGHT - 1;
}
static void putc_console(char c) {
    if (c == '\r') return;
    if (c == '\n') {
        serial_putc('\r'); serial_putc('\n');
        col = 0;
        if (++row >= HEIGHT) scroll();
        update_cursor();
        return;
    }
    if (c == '\b') {
        serial_putc('\b'); serial_putc(' '); serial_putc('\b');
        if (col) --col;
        else if (row) { --row; col = WIDTH - 1; }
        else return;
        VGA[row * WIDTH + col] = (uint16_t)(' ' | 0x0F00);
        update_cursor();
        return;
    }
    serial_putc(c);
    VGA[row * WIDTH + col] = (uint16_t)((uint8_t)c | 0x0F00);
    if (++col >= WIDTH) { col = 0; if (++row >= HEIGHT) scroll(); }
    update_cursor();
}
static void write(const char *s) { while (*s) putc_console(*s++); }
static void clear_screen(void) {
    for (size_t i = 0; i < WIDTH * HEIGHT; ++i) VGA[i] = (uint16_t)(' ' | 0x0F00);
    row = col = 0;
    update_cursor();
}
static int space(char c) { return c == ' ' || c == '\t'; }
static const char *skip_space(const char *s) { while (space(*s)) ++s; return s; }

static int parse_int(const char **s, int64_t *out) {
    const char *p = *s;
    int negative = 0, digits = 0;
    uint64_t n = 0;
    if (*p == '-') { negative = 1; ++p; }
    else if (*p == '+') ++p;
    while (*p >= '0' && *p <= '9') {
        n = n * 10u + (uint64_t)(*p - '0');
        ++p; digits = 1;
    }
    if (!digits || n > (uint64_t)INT64_MAX + (uint64_t)negative) return 0;
    *out = negative ? (n == (uint64_t)INT64_MAX + 1u ? INT64_MIN : -(int64_t)n) : (int64_t)n;
    *s = p;
    return 1;
}
static void print_int(int64_t value) {
    char digits[24]; size_t count = 0; uint64_t n;
    if (value < 0) { putc_console('-'); n = (uint64_t)(-(value + 1)) + 1u; }
    else n = (uint64_t)value;
    do { digits[count++] = (char)('0' + n % 10u); n /= 10u; } while (n);
    while (count) putc_console(digits[--count]);
}
static int calculate(const char *s) {
    int64_t a, b; const char *p = skip_space(s);
    if (!parse_int(&p, &a)) { write("Usage: calculate 12 + 30\n"); return 1; }
    p = skip_space(p); char op = *p++;
    if (op != '+' && op != '-' && op != '*' && op != '/') {
        write("Use +, -, * or /.\n"); return 1;
    }
    p = skip_space(p);
    if (!parse_int(&p, &b) || *skip_space(p)) {
        write("Usage: calculate 12 + 30\n"); return 1;
    }
    if (op == '/' && b == 0) { write("Error: division by zero.\n"); return 1; }
    __int128 result;
    if (op == '+') result = (__int128)a + b;
    else if (op == '-') result = (__int128)a - b;
    else if (op == '*') result = (__int128)a * b;
    else result = (a == INT64_MIN && b == -1) ? (__int128)INT64_MAX + 1 : a / b;
    if (result > INT64_MAX || result < INT64_MIN) { write("Error: result overflow.\n"); return 1; }
    write("= "); print_int((int64_t)result); putc_console('\n');
    return 0;
}
#define VAR_COUNT 8u
#define VAR_NAME_SIZE 16u
#define VAR_VALUE_SIZE 64u

typedef struct {
    char name[VAR_NAME_SIZE];
    char value[VAR_VALUE_SIZE];
    int used;
} shell_var;

static shell_var variables[VAR_COUNT];

static int is_name_start(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
static int is_name_char(char c) {
    return is_name_start(c) || (c >= '0' && c <= '9');
}
static int name_equal(const char *a, const char *b, size_t length) {
    size_t i = 0;
    while (i < length && a[i] && a[i] == b[i]) ++i;
    return i == length && b[i] == '\0';
}
static const char *get_variable(const char *name, size_t length) {
    for (size_t i = 0; i < VAR_COUNT; ++i)
        if (variables[i].used && name_equal(variables[i].name, name, length))
            return variables[i].value;
    return "";
}
static int set_variable(const char *name, size_t name_length, const char *value, size_t value_length) {
    if (!name_length || name_length >= VAR_NAME_SIZE || value_length >= VAR_VALUE_SIZE) {
        write("Variable name or value is too long.\n");
        return 1;
    }
    size_t slot = VAR_COUNT;
    for (size_t i = 0; i < VAR_COUNT; ++i) {
        if (variables[i].used && name_equal(variables[i].name, name, name_length)) {
            slot = i;
            break;
        }
        if (!variables[i].used && slot == VAR_COUNT) slot = i;
    }
    if (slot == VAR_COUNT) {
        write("Variable table is full.\n");
        return 1;
    }
    for (size_t i = 0; i < name_length; ++i) variables[slot].name[i] = name[i];
    variables[slot].name[name_length] = '\0';
    for (size_t i = 0; i < value_length; ++i) variables[slot].value[i] = value[i];
    variables[slot].value[value_length] = '\0';
    variables[slot].used = 1;
    return 0;
}
static void echo_text(const char *s) {
    char quote = 0;
    while (*s) {
        if ((*s == '"' || *s == '\'') && (!quote || quote == *s)) {
            quote = quote ? 0 : *s;
            ++s;
            continue;
        }
        if (*s == '$' && quote != '\'') {
            ++s;
            if (*s == '{') ++s;
            const char *name = s;
            if (is_name_start(*s)) {
                while (is_name_char(*s)) ++s;
                size_t length = (size_t)(s - name);
                write(get_variable(name, length));
            }
            if (*s == '}' && s > name) ++s;
            else if (*s == '{') ++s;
            continue;
        }
        putc_console(*s++);
    }
    putc_console('\n');
}
static int execute_command(char *cmd) {
    char *p = (char *)skip_space(cmd);
    size_t length = 0;
    if (!*p) return 0;

    if (is_name_start(*p)) {
        char *name = p;
        while (is_name_char(*p)) ++p;
        length = (size_t)(p - name);
        if (*p == '=') {
            ++p;
            char *value = p;
            size_t value_length = 0;
            if (*p == '"' || *p == '\'') {
                char quote = *p++;
                value = p;
                while (*p && *p != quote) ++p;
                if (*p != quote || *skip_space(p + (*p != '\0'))) {
                    write("Invalid variable assignment.\n");
                    return 1;
                }
                value_length = (size_t)(p - value);
            } else {
                while (*p && !space(*p)) ++p;
                value_length = (size_t)(p - value);
                if (*skip_space(p)) {
                    write("Invalid variable assignment.\n");
                    return 1;
                }
            }
            return set_variable(name, length, value, value_length);
        }
    }

    p = (char *)skip_space(cmd);
    if (p[0]=='e' && p[1]=='c' && p[2]=='h' && p[3]=='o' && (!p[4] || space(p[4]))) {
        echo_text((const char *)skip_space(p + 4));
    } else if (p[0]=='c' && p[1]=='a' && p[2]=='l' && p[3]=='c' && p[4]=='u' &&
               p[5]=='l' && p[6]=='a' && p[7]=='t' && p[8]=='e' && (!p[9] || space(p[9]))) {
        return calculate(p + 9);
    } else if (p[0]=='h' && p[1]=='e' && p[2]=='l' && p[3]=='p' && !p[4]) {
        write("Commands: help, clear, echo, calculate, NAME=VALUE\n");
        write("Example: myname=\"carson\" && echo \"hi $myname\"\n");
    } else if (p[0]=='c' && p[1]=='l' && p[2]=='e' && p[3]=='a' && p[4]=='r' && !p[5]) {
        clear_screen();
    } else {
        write("Unknown command. Type 'help'.\n");
        return 1;
    }
    return 0;
}
static int execute_line(char *line) {
    char *segment = line;
    char quote = 0;
    for (char *p = line; ; ++p) {
        if ((*p == '"' || *p == '\'') && (!quote || quote == *p)) {
            quote = quote ? 0 : *p;
        }
        if ((!*p || (!quote && p[0] == '&' && p[1] == '&'))) {
            char end = *p;
            *p = '\0';
            if (execute_command(segment)) return 1;
            if (!end) break;
            p[1] = '\0';
            segment = p + 2;
            ++p;
        }
        if (!*p) break;
    }
    return 0;
}

static const char normal[128] = {
 [0x02]='1',[0x03]='2',[0x04]='3',[0x05]='4',[0x06]='5',[0x07]='6',[0x08]='7',[0x09]='8',[0x0A]='9',[0x0B]='0',
 [0x0C]='-',[0x0D]='=',[0x0E]='\b',[0x10]='q',[0x11]='w',[0x12]='e',[0x13]='r',[0x14]='t',[0x15]='y',[0x16]='u',[0x17]='i',[0x18]='o',[0x19]='p',
 [0x1A]='[',[0x1B]=']',[0x1C]='\n',[0x1E]='a',[0x1F]='s',[0x20]='d',[0x21]='f',[0x22]='g',[0x23]='h',[0x24]='j',[0x25]='k',[0x26]='l',
 [0x27]=';',[0x28]='\'',[0x29]='`',[0x2B]='\\',[0x2C]='z',[0x2D]='x',[0x2E]='c',[0x2F]='v',[0x30]='b',[0x31]='n',[0x32]='m',
 [0x33]=',',[0x34]='.',[0x35]='/',[0x39]=' '
};
static const char shifted[128] = {
 [0x02]='!',[0x03]='@',[0x04]='#',[0x05]='$',[0x06]='%',[0x07]='^',[0x08]='&',[0x09]='*',[0x0A]='(',[0x0B]=')',
 [0x0C]='_',[0x0D]='+',[0x0E]='\b',[0x10]='Q',[0x11]='W',[0x12]='E',[0x13]='R',[0x14]='T',[0x15]='Y',[0x16]='U',[0x17]='I',[0x18]='O',[0x19]='P',
 [0x1A]='{',[0x1B]='}',[0x1C]='\n',[0x1E]='A',[0x1F]='S',[0x20]='D',[0x21]='F',[0x22]='G',[0x23]='H',[0x24]='J',[0x25]='K',[0x26]='L',
 [0x27]=':',[0x28]='"',[0x29]='~',[0x2B]='|',[0x2C]='Z',[0x2D]='X',[0x2E]='C',[0x2F]='V',[0x30]='B',[0x31]='N',[0x32]='M',
 [0x33]='<',[0x34]='>',[0x35]='?',[0x39]=' '
};
static uint8_t read_scancode(void) {
    while ((inb(0x64) & 1u) == 0) __asm__ volatile ("pause");
    return inb(0x60);
}
static void shell(void) {
    char command[CMD_SIZE]; size_t length = 0; int shift = 0;
    write("Type 'help' for commands.\n");
    for (;;) {
        write(":> ");
        for (;;) {
            uint8_t scan = read_scancode();
            if (scan == 0x2A || scan == 0x36) { shift = 1; continue; }
            if (scan == 0xAA || scan == 0xB6) { shift = 0; continue; }
            if (scan & 0x80u) continue;
            char c = shift ? shifted[scan] : normal[scan];
            if (!c) continue;
            if (c == '\b') {
                if (length) { --length; putc_console('\b'); }
                continue;
            }
            if (c == '\n') {
                putc_console('\n'); command[length] = '\0';
                execute_line(command); length = 0; break;
            }
            if (length < CMD_SIZE - 1) { command[length++] = c; putc_console(c); }
        }
    }
}
void kernel_main(uint32_t boot_magic, uint32_t multiboot_info_address) {
    serial_init(); enable_cursor(); clear_screen();
    write("TestOS x86_64\n------------------------------\n");
    if (boot_magic == MB2_MAGIC) write("Multiboot2 handoff received.\n");
    else write("WARNING: unexpected boot protocol magic.\n");
    write("Long mode initialized.\nIdentity-mapped first 1 GiB.\nKernel initialized.\n");
    write("Welcome to TestOS :>\n\n");
    (void)multiboot_info_address;
    shell();
}
