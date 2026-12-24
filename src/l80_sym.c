/* The symbol table, the map and the SYM file.
 *
 * An entry goes down in memory: flag, value (low byte first), name and, for a
 * COMMON, its size. A symbol is known by the address of its flag. */
#include "macro80/l80.h"

#include <string.h>

/* [185B] Find the item's name with this type, or add it. "after" gets the
 * address below the name. Returns 1 if the name is new. */
int l80_symbol(l80_t *l, uint8_t type, uint16_t *sym, uint16_t *after)
{
    const uint8_t types = (uint8_t)~(SYM_PUBLIC | SYM_LEN);
    uint8_t n = l->item[0];
    uint16_t s;

    for (s = l->end[AREA_SYM]; s != l->start[AREA_SYM];
         s = l80_next_symbol(l, s)) {
        if (((l->mem[s] ^ type) & types) || (l->mem[s] & SYM_LEN) != n)
            continue;
        int i = 0;
        while (i < n && l->item[1 + i] == l->mem[(uint16_t)(s - 3 - i)])
            i++;
        if (i == n) {
            *sym = s;
            if (after)
                *after = (uint16_t)(s - 3 - n);
            return 0;
        }
    }
    /* A library request asks for 80H bytes more than it takes. */
    uint8_t size = (uint8_t)(n + 3 + (uint8_t)(type << 2 | type >> 6));
    l80_grow(l, AREA_SYM, (uint16_t)(s - size));
    if (l->item[1] == '#')
        l->special = 1;
    l->mem[s] = n | type;
    l80_set_value(l, s, 0);
    uint16_t at = (uint16_t)(s - 3);
    for (int i = 0; i < n; i++)
        l->mem[at--] = l->item[1 + i];
    *sym = s;
    if (after)
        *after = at;
    if (type & SYM_COMMON)
        l80_put_down(l, &at, 0);
    l->start[AREA_SYM] = at;
    return 1;
}

uint16_t l80_value(const l80_t *l, uint16_t sym)
{
    return (uint16_t)(l->mem[(uint16_t)(sym - 1)] |
                      l->mem[(uint16_t)(sym - 2)] << 8);
}

void l80_set_value(l80_t *l, uint16_t sym, uint16_t value)
{
    l->mem[(uint16_t)(sym - 1)] = (uint8_t)value;
    l->mem[(uint16_t)(sym - 2)] = (uint8_t)(value >> 8);
}

/* With little memory the areas can run into each other. The original then
 * goes on with a damaged table and does not stop. */
uint16_t l80_next_symbol(l80_t *l, uint16_t sym)
{
    uint8_t f = l->mem[sym];
    sym = (uint16_t)(sym - 3 - (f & SYM_LEN) - (f & SYM_COMMON ? 2 : 0));
    if (sym < l->start[AREA_SYM])
        l80_fail(l, "?Out of memory");
    return sym;
}

/* [0EB6] Drop the public names that start with #. The original forgets here
 * that a COMMON has two bytes more. */
void l80_drop_special(l80_t *l)
{
    uint16_t s = l->end[AREA_SYM];
    while (s > l->start[AREA_SYM]) {
        uint16_t next = (uint16_t)(s - 3 - (l->mem[s] & SYM_LEN));
        if (!(l->mem[s] & SYM_PUBLIC) || l->mem[(uint16_t)(s - 3)] != '#') {
            s = next;
            continue;
        }
        uint16_t to = s;
        for (uint16_t from = next; from != l->start[AREA_SYM]; from--)
            l->mem[to--] = l->mem[from];
        l->start[AREA_SYM] = to;
    }
}

void l80_print_name(l80_t *l, uint16_t sym)
{
    int n = l->mem[sym] & SYM_LEN;
    for (int i = 0; i < n; i++)
        l80_con(l, l->mem[(uint16_t)(sym - 3 - i)]);
}

/* [0B20] A name of 6 characters; a new one stays in the table. */
int l80_find_public(l80_t *l, const char *name, uint16_t *value)
{
    uint16_t s;
    l->item[0] = 6;
    memcpy(l->item + 1, name, 6);
    if (l80_symbol(l, 0, &s, NULL) || !(l->mem[s] & SYM_PUBLIC))
        return 0;
    *value = l80_value(l, s);
    return 1;
}

/* ---- Map ---- */

static int before(const l80_t *l, uint16_t a, uint16_t b)
{
    int na = l->mem[a] & SYM_LEN, nb = l->mem[b] & SYM_LEN;
    for (int i = 3; i < 3 + na && i < 3 + nb; i++) {
        uint8_t x = l->mem[(uint16_t)(a - i)], y = l->mem[(uint16_t)(b - i)];
        if (x != y)
            return x < y;
    }
    return na < nb;
}

static void end_map_line(l80_t *l)
{
    if (l->map_col)
        l80_newline(l);
    l->map_col = 0;
}

static void print_symbol(l80_t *l, uint16_t s)
{
    uint8_t f = l->mem[s];
    l80_con(l, f & SYM_COMMON ? '/' : f & 0x60 ? ' ' : '-');
    l80_print_name(l, s);
    if (f & SYM_COMMON)
        l80_con(l, '/');
    l80_con(l, '\t');
    if (f & SYM_LIBRARY)
        l80_puts(l, "RQUEST");
    else
        l80_number(l, l80_value(l, s));
    if (f & SYM_COMMON) {
        uint16_t at = (uint16_t)(s - 3 - (f & SYM_LEN));
        l80_puts(l, "\t<");
        l80_decimal(l, (uint16_t)(l->mem[at] |
                                  l->mem[(uint16_t)(at - 1)] << 8));
        l80_con(l, '>');
    }
    l80_con(l, '\t');
    l->map_col = (uint8_t)((l->map_col + 1) % 3);
    if (!l->map_col)
        l80_newline(l);
}

/* [0C70] The symbols of one kind in order of name, three on a line. The
 * original loses the kind when it prints the size of a common block, so only
 * the first one is listed. */
static void print_kind(l80_t *l, uint8_t kind)
{
    l->map_col = 0;
    for (;;) {
        uint16_t least = 0;
        for (uint16_t s = l->end[AREA_SYM]; s != l->start[AREA_SYM];
             s = l80_next_symbol(l, s))
            if ((l->mem[s] & (0xE0 | SYM_PRINTED)) == kind &&
                (!least || before(l, s, least)))
                least = s;
        if (!least)
            break;
        print_symbol(l, least);
        l->mem[least] |= SYM_PRINTED;
        if (kind & SYM_COMMON)
            break;
    }
    end_map_line(l);
}

static void print_area(l80_t *l, int area)
{
    l80_puts(l, area ? "Program" : "Data");
    l80_con(l, '\t');
    l80_number(l, l->org[area]);
    l80_con(l, '\t');
    l80_number(l, l80_org_top(l, area));
    l80_puts(l, "\t<");
    l80_decimal(l, l80_amount(l, area));
    l80_con(l, '>');
    l80_newline(l);
}

/* [0BD0] Totals and undefined names; the defined ones too unless brief.
 * Returns the switches that are still to be done: none after printing. */
uint8_t l80_report(l80_t *l, int brief)
{
    l->undef_flag = (uint8_t)(l->undefined | l->undefined >> 8);
    if (!(l->opts & (OPT_GO | OPT_EXIT))) {
        print_area(l, AREA_DATA);
        if (l->split)
            print_area(l, AREA_PROG);
        l80_newline(l);
    } else if (brief) {
        return l->opts;
    }
    if (!brief) {
        print_kind(l, SYM_COMMON | SYM_PUBLIC);
        print_kind(l, SYM_PUBLIC);
        l80_newline(l);
    }
    print_kind(l, SYM_LIBRARY | SYM_PUBLIC);
    print_kind(l, SYM_COMMON);
    print_kind(l, 0);
    for (uint16_t s = l->end[AREA_SYM]; s != l->start[AREA_SYM];
         s = l80_next_symbol(l, s))
        l->mem[s] &= (uint8_t)~SYM_PRINTED;
    if (l->undefined & 0xFF) {
        l80_decimal(l, l->undefined & 0xFF);
        l80_puts(l, " Undefined Global(s)");
        l80_newline(l);
    }
    l80_decimal(l, l->free_bytes);
    l80_puts(l, " Bytes Free");
    l80_newline(l);
    return 0;
}

/* [0D8A] The SYM file: public names in table order, four on a line. */
void l80_write_symbols(l80_t *l)
{
    int col = 0;
    memcpy(l->out_name + 8, "SYM", 3);
    l80_create(l);
    for (uint16_t s = l->end[AREA_SYM]; s != l->start[AREA_SYM];
         s = l80_next_symbol(l, s)) {
        int n = l->mem[s] & SYM_LEN;
        if (!(l->mem[s] & SYM_PUBLIC))
            continue;
        l80_put_hex(l, l80_value(l, s));
        l80_put(l, ' ');
        for (int i = 0; i < n; i++)
            l80_put(l, l->mem[(uint16_t)(s - 3 - i)]);
        l80_put(l, '\t');
        if (++col == 4) {
            l80_put_line(l);
            col = 0;
        }
    }
    if (col)
        l80_put_line(l);
    l80_put_line(l);
    l80_put(l, 0x1A);
    l80_close(l);
}
