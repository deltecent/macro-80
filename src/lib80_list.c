/* The listings: /L and /U. */
#include "macro80/lib80.h"

#include <stdlib.h>
#include <string.h>

/* Damaged files can join the symbols in a ring. */
enum { TOO_LONG = 65536 };

/* ---- Output ---- */

/* [05BB] Go to the next of eight columns. */
static void tab(lib80_t *l)
{
    if (l->column == 7) {
        lib80_newline(l);
        return;
    }
    l->column++;
    lib80_con(l, '\t');
}

static void blank_columns(lib80_t *l)
{
    for (int i = 0; i < 3; i++)
        tab(l);
}

static void blank_line(lib80_t *l)
{
    lib80_newline(l);
    lib80_newline(l);
}

static void number(lib80_t *l, uint16_t v)
{
    char s[8];
    snprintf(s, sizeof s, l->octal ? "%06o" : "%04X", v);
    lib80_puts(l, s);
}

static void decimal(lib80_t *l, uint16_t v)
{
    char s[8];
    snprintf(s, sizeof s, "%u", v);
    lib80_puts(l, s);
}

/* [05CD] A name goes down in memory. */
static void name(lib80_t *l, uint16_t at, uint8_t n)
{
    while (n--)
        lib80_con(l, l->mem[at--]);
    tab(l);
}

/* A title, once for each part of the listing. */
static void title(lib80_t *l, const char *text)
{
    if (l->headed)
        return;
    l->headed = 1;
    lib80_newline(l);
    lib80_puts(l, text);
}

/* ---- Symbols ---- */

static uint16_t down(const lib80_t *l, uint16_t a)
{
    return (uint16_t)(l->mem[a] << 8 | l->mem[(uint16_t)(a - 1)]);
}

static uint16_t next_symbol(const lib80_t *l, uint16_t sym)
{
    return (uint16_t)(sym - (l->mem[sym] & LSYM_LEN) - 9);
}

/* [08FC] Print the name of a symbol. Only the first symbol of a name has the
 * text. Returns the value and sets the segment. */
static uint16_t symbol_name(lib80_t *l, uint16_t sym)
{
    uint16_t value = down(l, (uint16_t)(sym - 3));
    uint8_t flags = l->mem[sym];
    int end;
    long n = 0;
    l->segment = l->mem[(uint16_t)(sym - 2)] & 3;
    do {
        end = flags & LSYM_END;
        sym = down(l, (uint16_t)(sym - 7));
        flags = l->mem[sym];
    } while (!end && ++n < TOO_LONG);
    name(l, (uint16_t)(sym - 9), flags & LSYM_LEN);
    return value;
}

/* [0A26] Print the name of the module that a symbol belongs to. Returns the
 * value of that name. */
static uint16_t module_name(lib80_t *l, uint16_t sym)
{
    if (l->column == 0)
        blank_columns(l);
    return symbol_name(l, down(l, (uint16_t)(sym - 5)));
}

static void address(lib80_t *l, uint16_t value)
{
    number(l, value);
    lib80_con(l, (uint8_t)" '\"!"[l->segment]);
    tab(l);
}

/* ---- /U ---- */

/* [065A] */
void lib80_undefined(lib80_t *l)
{
    lib80_item_t it;
    uint16_t sym;
    for (;;) {
        if (lib80_next(l, &it) != LIB_ITEM_LINK)
            continue;
        if (it.code == 15)
            break;
        if (it.code != 6 && it.code != 7)
            continue;
        lib80_symbol(l, 0, &sym);
        uint8_t f = l->mem[sym] & (uint8_t)~(LSYM_DEFINED | LSYM_EXTERNAL);
        l->mem[sym] = f | (it.code == 6 ? LSYM_EXTERNAL : LSYM_DEFINED);
        l->mem[(uint16_t)(sym - 3)] = (uint8_t)(it.value >> 8);
        l->mem[(uint16_t)(sym - 4)] = (uint8_t)it.value;
    }
    l->headed = 0;
    for (sym = l->top; sym != l->sym_end;
         sym = (uint16_t)(sym - (l->mem[sym] & LSYM_LEN) - 5)) {
        if (!(l->mem[sym] & LSYM_EXTERNAL))
            continue;
        if (!l->headed) {
            title(l, "\nUnsatisfied external request(s):");
            lib80_newline(l);
        }
        name(l, (uint16_t)(sym - 5), l->mem[sym] & LSYM_LEN);
        l->undefined++;
    }
    lib80_newline(l);
}

/* ---- /L ---- */

static void file_name(lib80_t *l)
{
    if (l->paths && l->in_name[0] == '@') {
        const char *path = l->paths[atoi(l->in_name + 1)];
        const char *slash = strrchr(path, '/');
        lib80_puts(l, slash ? slash + 1 : path);
        return;
    }
    if (l->in_drive) {
        lib80_con(l, (uint8_t)(l->in_drive + '@'));
        lib80_con(l, ':');
    }
    lib80_puts(l, l->in_name);
}

/* [080C] */
static void list_module(lib80_t *l, uint16_t from)
{
    blank_line(l);
    lib80_puts(l, "Module ");
    l->column = 1;
    module_name(l, lib80_module(l));    /* the original forgets a number */
    lib80_puts(l, " of ");
    file_name(l);
    blank_line(l);
    lib80_puts(l, "Length of Program\t");
    decimal(l, l->prog_size);
    lib80_newline(l);
    lib80_puts(l, "Length of Data area\t");
    decimal(l, l->data_size);
    blank_line(l);

    l->headed = 0;
    for (uint16_t s = from; s != l->sym_end; s = next_symbol(l, s)) {
        if ((l->mem[s] & (LSYM_COMMON | LSYM_MODULE)) != LSYM_COMMON)
            continue;
        title(l, "Common block(s):\n\n");
        decimal(l, symbol_name(l, s));
        tab(l);
    }
    static const char *const titles[2] = {
        "\nEntry point(s):\n\n", "\nExternal reference(s):\n\n"
    };
    for (int i = 0; i < 2; i++) {
        l->headed = 0;
        for (uint16_t s = from; s != l->sym_end; s = next_symbol(l, s)) {
            if (l->mem[s] >= LSYM_MODULE ||
                !(l->mem[s] & (i ? LSYM_EXTERNAL : LSYM_DEFINED)))
                continue;
            title(l, titles[i]);
            address(l, symbol_name(l, s));
        }
    }
}

/* [0A6D] Next symbol of the same name; 0 after the last one. */
static int chain(lib80_t *l, uint16_t *sym)
{
    if (l->mem[*sym] & LSYM_END)
        return 0;
    *sym = down(l, (uint16_t)(*sym - 7));
    return 1;
}

/* [09CD] Print the modules that use the name. Returns the address of the next
 * definition if there is one, else 0. */
static uint16_t list_users(lib80_t *l, uint16_t first, uint16_t def)
{
    uint16_t s = first, stop = def;
    int more = 1;
    for (long n = 0; n < TOO_LONG; n++) {
        if (l->mem[s] & LSYM_EXTERNAL) {
            stop = module_name(l, s);
        } else if (s == stop) {
            more = !(l->mem[s] & LSYM_END);
            break;
        }
        if (!chain(l, &s)) {
            more = 0;
            break;
        }
    }
    lib80_newline(l);
    return more && (l->mem[s] & LSYM_DEFINED) ? s : 0;
}

/* [09A5] One name of the cross reference. */
static void list_symbol(lib80_t *l, uint16_t first)
{
    uint16_t from = first, s = first;
    int known = 0, look = 1;
    for (long n = 0; n < TOO_LONG; n++) {
        while (look && !(l->mem[s] & LSYM_DEFINED))
            look = chain(l, &s);
        if (look) {
            known = 1;
            address(l, symbol_name(l, s));
            module_name(l, s);
        } else if (known) {
            blank_columns(l);
        } else {
            symbol_name(l, s);
            tab(l);
            tab(l);
        }
        uint16_t next = list_users(l, from, s);
        if (!next)
            return;
        from = s = next;
        look = chain(l, &s);
    }
}

/* [0736] */
void lib80_list(lib80_t *l)
{
    lib80_item_t it;
    uint16_t sym, from = l->sym_end;
    l->listing = 1;
    l->data_size = 0;
    for (;;) {
        if (lib80_next(l, &it) != LIB_ITEM_LINK)
            continue;
        if (it.code == 15)
            break;
        switch (it.code) {
        case 10:
            l->data_size = it.value;
            break;
        case 13:
            l->prog_size = it.value;
            break;
        case 5:
        case 6:
        case 7:
            lib80_symbol(l, it.code == 5 ? LSYM_COMMON : 0, &sym);
            l->mem[sym] |= it.code == 6 ? LSYM_EXTERNAL : LSYM_DEFINED;
            l->mem[(uint16_t)(sym - 1)] = l->number;
            l->mem[(uint16_t)(sym - 2)] = l->segment;
            l->mem[(uint16_t)(sym - 3)] = (uint8_t)(it.value >> 8);
            l->mem[(uint16_t)(sym - 4)] = (uint8_t)it.value;
            break;
        case 14:
            list_module(l, from);
            from = l->sym_end;
            l->data_size = 0;
            break;
        default:
            break;
        }
    }
    blank_line(l);
    lib80_puts(l, "Symbol\tValue\tDefined\tReferenced");
    blank_line(l);
    for (uint16_t s = l->top; s != l->sym_end; s = next_symbol(l, s))
        if (l->mem[s] < LSYM_MODULE && l->mem[s] & LSYM_LEN)
            list_symbol(l, s);
    blank_line(l);
}
