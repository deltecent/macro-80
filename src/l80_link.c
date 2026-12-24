/* Loading modules: the items of a REL file. */
#include "macro80/l80.h"

#include <string.h>

/* [0E9F] Bring l->loc up to date after its area may have moved. Returns
 * whether it is in the program. */
static int locate(l80_t *l)
{
    int in_program = 0;
    if (l->cur_seg == SEG_COMMON) {
        uint16_t to = (uint16_t)(l->loc + l->moved);
        in_program = to == l->start[AREA_PROG];
        if (l->start[AREA_PROG] < to)
            l->loc = to;
    } else if (l->cur_seg == SEG_PROG) {
        l->loc = (uint16_t)(l->loc + l->moved);
        in_program = 1;
    }
    l->moved = 0;
    return in_program;
}

/* [0F69] */
static void store_byte(l80_t *l, uint8_t c)
{
    int area = l->cur_seg == SEG_PROG;
    uint16_t next = (uint16_t)(l->loc + 1);
    if (!l->sized[area] && l->end[area] < next)
        l80_grow(l, area, next);
    locate(l);
    l->mem[l->loc++] = c;
}

/* [0FC0] A relocatable word. The program part has no address before its size
 * is known, so then the word waits as FFFF with a fixup. */
static void store_word(l80_t *l, uint16_t value)
{
    if (l->mode == SEG_PROG && l->pending) {
        uint16_t at = l80_new_fix(l), where;
        int final = 1;
        if (locate(l)) {
            where = (uint16_t)(l->loc - l->seg[SEG_PROG]);
            final = l->loc < l->seg[SEG_PROG];
        } else {
            where = (uint16_t)(l->org[0] + l->loc - l->start[0]);
        }
        l->mem[at--] = final ? 0x80 : 0;
        l80_put_down(l, &at, where);
        l80_put_down(l, &at, value);
        value = 0xFFFF;
    }
    l->loc++;
    l80_to_target(l, &value);
    store_byte(l, (uint8_t)(value >> 8));
    l->mem[(uint16_t)(l->loc - 2)] = (uint8_t)value;
}

static void check_overflow(l80_t *l)
{
    if (l->overflow)
        l80_fail(l, "?Out of memory");
}

/* Bit for a fixup: the current place waits for the size of the program. */
static int place_waits(const l80_t *l)
{
    return l->pending && l->cur_seg == SEG_PROG;
}

/* The current place as it goes into a fixup. */
static uint16_t place(l80_t *l)
{
    uint16_t v = l->loc;
    if (l->cur_seg == SEG_PROG)
        v = (uint16_t)(v + l->moved);
    l->mode = l->cur_seg;
    l80_to_target(l, &v);
    if (place_waits(l))
        v = (uint16_t)(v - l->seg[SEG_PROG]);
    return v;
}

/* ---- Link items ---- */

/* [1814] 1: select a common block */
static void select_common(l80_t *l)
{
    uint16_t s;
    if (l80_symbol(l, SYM_COMMON, &s, NULL))
        l80_fail(l, "?Loading Error");
    l->seg[SEG_COMMON] = l80_to_buffer(l, l80_value(l, s));
}

/* [2846] 2: module name */
static void module_name(l80_t *l)
{
    l->overlay = l->overlaid = 0;
    memset(l->module, ' ', 7);
    memcpy(l->module, l->item + 1, l->item[0]);
}

/* [113F] 5: size of a common block */
static void common_size(l80_t *l, uint16_t size)
{
    uint16_t s, at;
    if (!l80_symbol(l, SYM_COMMON, &s, &at)) {
        uint16_t old = (uint16_t)(l->mem[at] |
                                  l->mem[(uint16_t)(at - 1)] << 8);
        if (size > old) {
            l80_warn(l, "%2nd COMMON Larger /");
            l80_print_name(l, s);
            l80_con(l, '/');
            l80_newline(l);
        }
        return;
    }
    l->mem[s] |= SYM_PUBLIC;
    l->mem[at] = (uint8_t)size;
    l->mem[(uint16_t)(at - 1)] = (uint8_t)(size >> 8);
    uint16_t addr = l->seg[SEG_DATA];
    l->mode = SEG_COMMON;
    l80_to_target(l, &addr);
    l80_set_value(l, s, addr);
    l->seg[SEG_DATA] = (uint16_t)(l->seg[SEG_DATA] + size);
    if (l->seg[SEG_DATA] >= l->end[AREA_DATA])
        l80_grow(l, AREA_DATA, l->seg[SEG_DATA]);
}

/* [162D] 6: chain of places that use an external */
static void chain_external(l80_t *l, uint16_t head)
{
    uint16_t s;
    check_overflow(l);
    l80_check_addr(l, 1, &head);
    int is_new = l80_symbol(l, 0, &s, NULL);
    if (is_new)
        l->undefined++;
    if (!head)
        return;
    if (!l->pending) {
        if (is_new) {
            l80_set_value(l, s, head);
            return;
        }
        if (l->mem[s] & SYM_PUBLIC) {
            l80_fill_chain(l, head, l80_value(l, s));
            return;
        }
        if (!l->overlaid || l->mode == SEG_PROG) {
            l80_join_chain(l, s, head);
            return;
        }
    }
    uint16_t at = l80_new_fix(l);
    l->mem[at--] = l->mode == SEG_PROG ? 0x42 : 0xC2;
    l80_put_down(l, &at, head);
    l80_put_down(l, &at, (uint16_t)(s - 1));
}

/* [15B6] 7: define an entry point */
static void define_entry(l80_t *l, uint16_t value)
{
    uint16_t s;
    check_overflow(l);
    l80_check_addr(l, 2, &value);
    int is_new = l80_symbol(l, 0, &s, NULL);
    if (l->mem[s] & SYM_PUBLIC) {
        l80_warn(l, "%Mult. Def. Global ");
        l80_print_name(l, s);
        l80_newline(l);
        return;
    }
    if (!is_new)
        l->undefined--;
    if (l->pending) {
        uint16_t at = l80_new_fix(l);
        l->mem[at--] = l->mode == SEG_PROG ? 0x43 : 0xC3;
        l80_put_down(l, &at, value);
        l80_put_down(l, &at, s);
        return;
    }
    uint16_t head = l80_value(l, s);
    l->mem[s] |= SYM_PUBLIC;
    l80_set_value(l, s, value);
    if (head)
        l80_fill_chain(l, head, value);
}

/* [120D] 8 and 9: the last external has this offset, minus or plus */
static void external_offset(l80_t *l, int minus, uint16_t offset)
{
    uint8_t flag = 0xC0;
    uint16_t at = l80_new_fix(l);
    if (l->pending)
        flag = (uint8_t)((l->cur_seg == SEG_PROG ? 0 : 0x80) +
                         (l->mode == SEG_PROG ? 0 : 0x40));
    l->mem[at--] = (uint8_t)(flag + 4 + minus);
    l80_to_target(l, &offset);
    l80_put_down(l, &at, place(l));
    l80_put_down(l, &at, offset);
}

/* [11EA] 10: size of the data */
static void data_size(l80_t *l, uint16_t size)
{
    l->mod_size[0] = size;
    uint16_t end = (uint16_t)(l->seg[SEG_DATA] + size);
    l->sized[0] = (uint8_t)(end >> 8);
    if (end >= l->end[AREA_DATA])
        l80_grow(l, AREA_DATA, end);
    l80_place(l);
}

/* [17BE] 13: size of the program */
static void program_size(l80_t *l, uint16_t size)
{
    if (!l->pending)
        size = (uint16_t)(size - l->seg[SEG_PROG]);
    l80_place(l);
    l->mod_size[1] = size;
    uint16_t end = (uint16_t)(l->seg[SEG_PROG] + size);
    l->sized[1] = 0xFF;
    if (end >= l->end[AREA_PROG])
        l80_grow(l, AREA_PROG, end);
}

/* [1804] 11: location counter */
static void set_location(l80_t *l, uint16_t value)
{
    check_overflow(l);
    if (l->mode != SEG_ABS) {
        l->cur_seg = l->mode;
        l->loc = value;
        if (place_waits(l))
            l->loc = (uint16_t)(l->seg[SEG_PROG] + value);
        return;
    }
    l80_set_org(l, AREA_PROG, value, 1);
    uint16_t off = (uint16_t)(value - l->org[1]);
    if (value < l->org[1]) {
        l->seg[SEG_PROG] = (uint16_t)(l->seg[SEG_PROG] + l->org[1] - value);
        l->org[1] = value;
        off = 0;
    }
    l->loc = (uint16_t)(l->start[AREA_PROG] + off);
    l->moved = 0;
    l->sized[1] = 0;
    l->cur_seg = SEG_PROG;
}

/* [10CA] 12: fill a chain with the current place */
static void chain_address(l80_t *l, uint16_t head)
{
    check_overflow(l);
    if (l->pending) {
        uint8_t flag = 0x01;
        uint16_t at = l80_new_fix(l);
        if (l->mode != SEG_PROG) {
            l80_to_target(l, &head);
            flag = 0x81;
        }
        if (l->cur_seg != SEG_PROG)
            flag |= 0x40;
        l->mem[at--] = flag;
        l80_put_down(l, &at, head);
        l80_put_down(l, &at, place(l));
        return;
    }
    if (!head)
        return;
    uint16_t value = l->loc;
    l->mode = l->cur_seg;
    l80_to_target(l, &value);
    /* The head is a buffer address here; the links are target addresses. */
    uint16_t next = (uint16_t)(l->mem[head] |
                               l->mem[(uint16_t)(head + 1)] << 8);
    l->mem[head] = (uint8_t)value;
    l->mem[(uint16_t)(head + 1)] = (uint8_t)(value >> 8);
    if (next)
        l80_fill_chain(l, next, value);
}

/* ---- Special items ---- */

static void expression_step(l80_t *l)
{
    uint8_t op = l->item[2];
    if (op > 11)
        l80_fail(l, "?Loading Error");
    uint16_t at = l80_new_fix(l);
    if (op != 1 && op != 2) {
        l->mem[at--] = 0xC7;
        l->mem[at] = op;
        return;
    }
    l->mem[at--] = place_waits(l) ? 0x87 : 0xC7;
    l->mem[at--] = op;
    at--;
    l80_put_down(l, &at, place(l));
}

static void expression_symbol(l80_t *l)
{
    uint16_t s, at;
    int n = l->item[0]--;
    for (int i = 1; i <= n; i++)
        l->item[i] = l->item[i + 1];
    if (l80_symbol(l, 0, &s, NULL))
        l->undefined++;
    at = l80_new_fix(l);
    l->mem[at--] = 0xC7;
    l->mem[at--] = 0x80;
    at--;
    l80_put_down(l, &at, (uint16_t)(s - 1));
}

static void expression_value(l80_t *l)
{
    uint16_t value = (uint16_t)(l->item[3] | l->item[4] << 8), at;
    l->mode = l->item[2] & 3;
    l80_relocate(l, l->mode, &value);
    l80_to_target(l, &value);
    at = l80_new_fix(l);
    l->mem[at--] = l->pending && l->mode != SEG_ABS ? 0x87 : 0xC7;
    l->mem[at--] = 0;
    at--;
    l80_put_down(l, &at, value);
}

/* Collect up to n characters, up to and including a blank. */
static void header_word(l80_t *l, uint8_t c, int n)
{
    uint8_t *p = l->hdr;
    for (;;) {
        *p++ = c;
        if (c <= ' ')
            break;
        c = l80_get(l);
        if (--n == 0)
            break;
    }
    *p = 0;
}

static uint8_t header_skip(l80_t *l)
{
    uint8_t c;
    do
        c = l80_get(l);
    while (c <= ' ');
    return c;
}

/* [134E] H: a common runtime. Its header file gives the address where the
 * program starts and a name for $COMNM. */
static void runtime_header(l80_t *l)
{
    char name[sizeof l->in_name];
    char *path = l->in_path;
    const uint8_t *p = l->item + 2;

    if (l->hdr_seen)
        return;
    l->hdr_open = 1;
    l->item[8] = '.';
    l->item[9] = 0;
    memcpy(name, l->in_name, sizeof name);
    if (l80_scan_file(l, &p) < 0)
        l80_fail(l, "?Loading Error");
    l->in_path = NULL;
    l80_open(l);
    uint8_t c = header_skip(l);
    l->hdr_seen = c;
    if (c == '+') {
        l->hdr_exec = c;
        c = l80_get(l);
    }
    header_word(l, c, 6);
    p = l->hdr;
    l->org[0] = l->mod[0] = l80_scan_number(l, &p);
    if (l->split)
        l80_fail(l, "?/D illegal with common runtime");
    if (l->loaded)
        l80_fail(l, "?No code can be loaded before program with"
                    "common runtime");
    header_word(l, header_skip(l), 32);
    l->hdr[strlen((char *)l->hdr) - 1] = 0;
    l->hdr_open = 0;
    memcpy(l->in_name, name, sizeof name);
    l->in_path = path;
    l80_open(l);                /* the module starts again */
}

/* [1275] 4 */
static void special_item(l80_t *l)
{
    switch (l->item[1]) {
    case '5': l80_overlay_item(l); break;
    case 'A': expression_step(l); break;
    case 'B': expression_symbol(l); break;
    case 'C': expression_value(l); break;
    case 'H': runtime_header(l); break;
    default:  l80_fail(l, "?Loading Error");
    }
}

/* ---- End of a module ---- */

static void set_module_top(l80_t *l)
{
    l->mod[0] = l->mod[1] = l80_org_top(l, AREA_DATA);
}

/* [1529] The program starts below the end of the data: put the data into the
 * program part. */
static void data_into_program(l80_t *l)
{
    uint16_t top = l80_org_top(l, AREA_DATA), top1 = l80_org_top(l, AREA_PROG);
    if (top1 >= top)
        top = top1;
    if ((uint16_t)(top - l->org[1]) < l80_amount(l, AREA_PROG))
        l80_grow(l, AREA_PROG,
                 (uint16_t)(l->end[1] - l80_amount(l, AREA_PROG)));
    l80_move(l, (uint16_t)(l->start[1] + l->org[0] - l->org[1]), l->start[0],
             l80_amount(l, AREA_DATA));
    l->org[0] = l->org[1];
    uint16_t from = l->start[1], n = l80_amount(l, AREA_PROG);
    l->start[1] = l->start[0];
    l->end[0] = l->end[1] = l->seg[SEG_DATA] =
        l80_move(l, l->start[0], from, n);
    set_module_top(l);
}

/* [1490] 14. Without /D the program part now joins the data. */
static void end_module(l80_t *l, uint16_t start)
{
    l80_note_free(l);
    if (start) {
        l80_check_addr(l, 0, &start);
        l->exec = start;
    }
    check_overflow(l);
    for (int k = 0; k < 2; k++) {
        l->mod[k] = (uint16_t)(l->mod[k] + l->mod_size[k]);
        *l80_cur(l, k) = (uint16_t)(*l80_cur(l, k) + l->mod_size[k]);
    }
    if (l->split)
        return;
    if (l->end[0] == l->start[0])
        l->org[0] = l->org[1];
    uint16_t top = l80_org_top(l, AREA_DATA);
    if (l->org[1] < top) {
        data_into_program(l);
        return;
    }
    uint16_t to = (uint16_t)(l->end[0] + l->org[1] - top);
    l80_grow(l, AREA_DATA, to);
    uint16_t from = l->start[1], n = l80_amount(l, AREA_PROG);
    l->start[1] = to;
    l->end[0] = l->end[1] = l->seg[SEG_DATA] = l80_move(l, to, from, n);
    set_module_top(l);
}

static void begin_module(l80_t *l)
{
    if (l->special)
        l80_drop_special(l);
    l->hdr_open = l->pending = l->special = l->growing_fix = 0;
    if (!l->split)
        l80_divide(l);
    l->moved = 0;
    l->mod_size[0] = l->mod_size[1] = 0;
    l->sized[0] = l->sized[1] = 0;
    l->undef_flag = 0;
    l->cur_seg = SEG_PROG;
    if (l->split)
        l80_clear(l, l->end[0], l->start[1]);
    l80_clear(l, l->end[1], l->start[AREA_FIX]);
    l->loc = l->seg[SEG_PROG];
}

/* [0EFC] Load one module. The end of the file jumps to l->file_end. */
void l80_load_module(l80_t *l)
{
    uint16_t v = 0, s;
    uint8_t c = 0;

    begin_module(l);
    for (;;) {
        int kind = l80_read_item(l, &c, &v);
        if (kind == ITEM_BYTE) {
            store_byte(l, c);
            continue;
        }
        if (kind == ITEM_ADDR) {
            store_word(l, v);
            continue;
        }
        switch (c) {
        case 0:  break;         /* entry name, for a library search */
        case 1:  select_common(l); break;
        case 2:  module_name(l); break;
        case 3:
            l80_symbol(l, SYM_LIBRARY, &s, NULL);
            l->mem[s] |= SYM_PUBLIC;
            break;
        case 4:  special_item(l); break;
        case 5:  common_size(l, v); break;
        case 6:  chain_external(l, v); break;
        case 7:  define_entry(l, v); break;
        case 8:
        case 9:  external_offset(l, c == 8, v); break;
        case 10: data_size(l, v); break;
        case 11: set_location(l, v); break;
        case 12: chain_address(l, v); break;
        case 13: program_size(l, v); break;
        case 14: end_module(l, v); return;
        default: longjmp(l->file_end, 1);
        }
        locate(l);
    }
}

void l80_load_all(l80_t *l)
{
    for (;;)
        l80_load_module(l);
}

/* [02E3] Load the modules that define a name that is still undefined. */
void l80_search(l80_t *l)
{
    uint8_t c = 0;
    uint16_t v = 0, s;
    while (l->undefined) {
        do {
            while (l80_read_item(l, &c, &v) != ITEM_LINK)
                ;
            if (c == 15)
                return;
            if (c != 0)
                continue;
            if (l80_symbol(l, 0, &s, NULL))
                l->start[AREA_SYM] = s;         /* take it out again */
            else if (!(l->mem[s] & SYM_PUBLIC))
                break;
        } while (1);
        l80_load_module(l);
    }
}
