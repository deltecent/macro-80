/* Commands of LIB80. */
#include "macro80/lib80.h"

#include <string.h>

/* The stack of the original is above the symbols. */
enum { STACK = 300 };

void lib80_init(lib80_t *l, uint16_t top)
{
    memset(l, 0, sizeof *l);
    l->top = (uint16_t)(top - STACK);
    l->sym_end = l->top;
    l->out_name[0] = ' ';
}

/* ---- Console ---- */

void lib80_con(lib80_t *l, uint8_t c)
{
    (void)l;
    putchar(c & 0x7F);
}

void lib80_newline(lib80_t *l)
{
    l->column = 0;
    putchar('\n');
}

void lib80_puts(lib80_t *l, const char *s)
{
    for (; *s; s++) {
        if (*s == '\n')
            lib80_newline(l);
        else
            lib80_con(l, (uint8_t)*s);
    }
}

/* [0CAA] */
_Noreturn void lib80_fail(lib80_t *l, const char *msg)
{
    lib80_con(l, '?');
    lib80_puts(l, msg);
    lib80_newline(l);
    longjmp(l->stop, 1);
}

static _Noreturn void command_error(lib80_t *l)
{
    lib80_fail(l, "Command error");
}

/* ---- Scanner ---- */

/* [05E3] Next character: no blanks, upper case, switches done. A CR is not
 * passed. */
static uint8_t scan(lib80_t *l, uint16_t *p)
{
    for (;;) {
        uint8_t c = l->mem[(*p)++] & 0x7F;
        if (c == ' ' || c == '\n')
            continue;
        if (c >= 0x60)
            c = (uint8_t)(c - 0x20);
        if (c == '\r') {
            (*p)--;
            return c;
        }
        if (c != '/') {
            l->got_char = c;
            return c;
        }
        switch (scan(l, p)) {
        case 'U': l->opts |= LIB_UNDEF; break;
        case 'L': l->opts |= LIB_LIST; break;
        case 'C': l->opts |= LIB_CREATE; break;
        case 'E': l->opts |= LIB_EXIT; break;
        case 'R': l->opts |= LIB_RENAME; break;
        case 'O': l->octal = 1; break;
        case 'H': l->octal = 0; break;
        default: command_error(l);
        }
    }
}

/* [0238] Pass a word: letters, digits and $. Returns its length. */
static uint8_t word(lib80_t *l, uint16_t *p, uint16_t *start, uint8_t *end)
{
    uint8_t n = 0;
    *start = *p;
    for (;; n++) {
        uint8_t c = scan(l, p);
        if (c != '$' && !(c >= '0' && c <= '9') && !(c >= 'A' && c <= 'Z')) {
            *end = c;
            return n;
        }
    }
}

static void copy_word(lib80_t *l, uint16_t to, uint16_t from, int n)
{
    while (n--)
        l->mem[to++] = scan(l, &from);
}

/* [025E] A module, as NAME, NAME+1 or NAME-1. Adds it to the entry at l->list
 * and returns the end of the entry. */
static uint16_t module(lib80_t *l, uint16_t *p, uint8_t *end)
{
    uint16_t start, at = l->list;
    uint8_t n = word(l, p, &start, end), offset = 0;
    l->mem[at] = *end == '-' ? LIB_MINUS : 0;
    l->mem[(uint16_t)(at + 1)] = n;
    if (*end == '-' || *end == '+') {
        uint8_t c;
        while ((c = scan(l, p)) >= '0' && c <= '9')
            offset = (uint8_t)(offset * 10 + c - '0');
        *end = l->mem[(uint16_t)(*p - 1)];
    }
    l->mem[(uint16_t)(at + 2)] = offset;
    copy_word(l, (uint16_t)(at + 3), start, n);
    return (uint16_t)(at + 3 + n);
}

/* [02BB] What stands between < and >. Returns the character after it. */
int lib80_scan_modules(lib80_t *l, uint16_t *p)
{
    uint8_t c;
    do {
        uint16_t entry = l->list, end = module(l, p, &c);
        if (c == '.') {
            if (scan(l, p) != '.')
                command_error(l);
            l->mem[entry] |= LIB_FIRST;
            lib80_need(l, end);
            entry = l->list;
            end = module(l, p, &c);
            l->mem[entry] |= LIB_LAST;
        } else if (!l->mem[(uint16_t)(entry + 1)] &&
                   !l->mem[(uint16_t)(entry + 2)]) {
            command_error(l);
        }
        if (c != ',' && c != '>')
            command_error(l);
        lib80_need(l, end);
    } while (c != '>');
    return scan(l, p);
}

/* All modules of a file: a range without names. */
void lib80_all_modules(lib80_t *l)
{
    static const uint8_t all[6] = { LIB_FIRST, 0, 0, LIB_LAST, 0, 0 };
    memcpy(l->mem + l->list, all, sizeof all);
    lib80_need(l, (uint16_t)(l->list + sizeof all));
}

/* [0336] A file name. Returns the character after it. */
static uint8_t file(lib80_t *l, uint16_t *p)
{
    uint16_t start, name = (uint16_t)(l->list + 3);
    uint8_t c, drive = 0, n = word(l, p, &start, &c);
    if (c == ':') {                     /* shown, but not used */
        c = scan(l, &start);
        if (c < '@')
            command_error(l);
        drive = (uint8_t)(c - '@');
        n = word(l, p, &start, &c);
    }
    l->mem[l->list] = LIB_FILE;
    l->mem[(uint16_t)(l->list + 1)] = 11;
    l->mem[(uint16_t)(l->list + 2)] = drive;
    if (n)
        l->have_file = n;
    memset(l->mem + name, ' ', 11);
    copy_word(l, name, start, n > 8 ? 8 : n);
    if (c == '.') {
        n = word(l, p, &start, &c);
        copy_word(l, (uint16_t)(name + 8), start, n > 3 ? 3 : n);
    }
    l->list = (uint16_t)(name + 11);
    return c;
}

/* ---- Commands ---- */

/* [014D] The list starts with the library, here without a name. */
void lib80_no_library(lib80_t *l)
{
    l->mem[LIB_HEAP] = LIB_FILE;
    l->mem[LIB_HEAP + 1] = 11;
    memset(l->mem + LIB_HEAP + 3, ' ', 11);
    l->list = LIB_HEAP + 14;
}

/* [01BA] The library goes on, unless there is a new name. */
static void set_output(lib80_t *l)
{
    const char *name = (const char *)l->mem + LIB_HEAP + 3;
    if (*name == ' ') {
        if (l->out_name[0] > ' ')
            return;
        name = "FORLIB  REL";
    }
    memcpy(l->out_name, name, 11);
    memcpy(l->final_ext, l->out_name + 8, 3);
    memcpy(l->out_name + 8, "LIB", 3);
}

/* [017B] The list of the command is complete. */
void lib80_begin(lib80_t *l)
{
    l->next_module = 1;
    l->sym_end = l->top;
    l->heap = l->heap_end = l->list;
    l->in_name[0] = 0;
    l->list = LIB_HEAP;
}

/* [01F7] Do the command, except /E and /R. */
void lib80_run(lib80_t *l)
{
    uint16_t entry;
    lib80_item_t it;
    lib80_entry(l, &entry);             /* the library */
    if (!l->have_file)
        return;
    if (l->opts & LIB_UNDEF)
        lib80_undefined(l);
    else if (l->opts & LIB_LIST)
        lib80_list(l);
    else
        while (lib80_next(l, &it) != LIB_ITEM_LINK || it.code != 15)
            lib80_put_item(l, &it);
}

/* Do one line. Returns 0 to end, 1 to go on, -1 after an error. */
int lib80_run_line(lib80_t *l, const char *text)
{
    enum { LIST = LIB_UNDEF | LIB_LIST };
    uint16_t p = LIB_LINE;
    size_t n = strlen(text);

    if (setjmp(l->stop))
        return -1;
    l->opts = 0;
    l->listing = 0;
    if (n > LIB_RECORD)
        n = LIB_RECORD;
    memcpy(l->mem + LIB_LINE, text, n);
    l->mem[LIB_LINE + n] = '\r';
    if (n == 0)
        return 1;

    l->list = LIB_HEAP;
    if (file(l, &p) != '=') {
        lib80_no_library(l);
        p = LIB_LINE;
    }
    l->have_file = 0;
    int c;
    do {
        c = file(l, &p);
        if (c == '<')
            c = lib80_scan_modules(l, &p);
        else
            lib80_all_modules(l);
    } while (c == ',');
    if (c != '\r')
        command_error(l);
    lib80_begin(l);
    if ((l->opts & LIST) == LIST)
        command_error(l);
    if (!(l->opts & LIST) && l->got_char) {
        set_output(l);
        if (l->opts & LIB_CREATE)
            lib80_create(l);
        if (!l->out_open)
            lib80_create(l);
    }
    lib80_run(l);
    if (l->opts & (LIB_EXIT | LIB_RENAME))
        lib80_finish(l);
    return !(l->opts & LIB_EXIT);
}
