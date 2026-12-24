/* Fixups, the end of the link and expressions.
 *
 * A fixup takes 5 bytes, going down: a flag, then two words with the high
 * byte first. Bits 0 to 2 of the flag are the type. Bit 7 says that the first
 * word is final, bit 6 that the second one is; else the address of the
 * program is still to be added. */
#include "macro80/l80.h"

#include <string.h>

typedef struct {
    uint8_t  flag;
    uint16_t a, b;
    uint16_t next;
} fix_t;

/* [1D57] Make room for a fixup and return the address of its flag. */
uint16_t l80_new_fix(l80_t *l)
{
    l->growing_fix = 1;
    uint16_t at = l80_grow(l, AREA_FIX, (uint16_t)(l->start[AREA_FIX] - 5));
    l->growing_fix = 0;
    return (uint16_t)(at + 5);
}

void l80_put_down(l80_t *l, uint16_t *at, uint16_t value)
{
    l->mem[(*at)--] = (uint8_t)(value >> 8);
    l->mem[(*at)--] = (uint8_t)value;
}

/* [1A4F] */
static fix_t read_fix(const l80_t *l, uint16_t at)
{
    fix_t f;
    f.flag = l->mem[at--];
    uint8_t b[4];
    for (int i = 0; i < 4; i++)
        b[i] = l->mem[at--];
    f.a = (uint16_t)(b[0] << 8 | b[1]);
    f.b = (uint16_t)(b[2] << 8 | b[3]);
    f.next = at;
    if (!(f.flag & 0x80))
        f.a = (uint16_t)(f.a + l->org[1]);
    if (!(f.flag & 0x40))
        f.b = (uint16_t)(f.b + l->org[1]);
    return f;
}

static uint16_t word(const l80_t *l, uint16_t at)
{
    return (uint16_t)(l->mem[at] | l->mem[(uint16_t)(at + 1)] << 8);
}

static void set_word(l80_t *l, uint16_t at, uint16_t v)
{
#ifdef L80_TRACE
    /* A broken chain: here the original writes over itself or CP/M. */
    if (at < l->base || at >= l->start[AREA_FIX])
        fprintf(stderr, "stray write %04X\n", (unsigned)at);
#endif
    l->mem[at] = (uint8_t)v;
    l->mem[(uint16_t)(at + 1)] = (uint8_t)(v >> 8);
}

/* A chain in a damaged file can be a ring. */
static void count_link(l80_t *l, unsigned *n)
{
    if (++*n > 0x10000)
        l80_fail(l, "?Loading Error");
}

/* [19C7] Put the value into each word of a chain of target addresses. */
void l80_fill_chain(l80_t *l, uint16_t head, uint16_t value)
{
    unsigned n = 0;
    do {
        uint16_t at = l80_to_buffer(l, head);
        head = word(l, at);
        set_word(l, at, value);
        count_link(l, &n);
    } while (head);
}

/* [19F1] Put a chain in front of the one that an undefined symbol has. */
void l80_join_chain(l80_t *l, uint16_t sym, uint16_t head)
{
    uint16_t old = l80_value(l, sym), at;
    unsigned n = 0;
    l80_set_value(l, sym, head);
    do {
        at = l80_to_buffer(l, head);
        head = word(l, at);
        count_link(l, &n);
    } while (head);
    set_word(l, at, old);
}

/* ---- Once the program part has its address ---- */

/* [1A6E] The original prints the last digit of the place twice. */
static void bad_fixup(l80_t *l, const fix_t *f, uint16_t entry, uint16_t at)
{
    uint16_t seg = l->seg[SEG_PROG];
    l80_warn(l, "%%Bad fixup offset entry, will be ignored\r\n"
                "Value\tLoc\tEntry A\tEntry rel.\r\n");
    l80_number(l, f->b);
    l80_con(l, '\t');
    if (seg < at)
        seg = l->seg[SEG_DATA];
    l80_con(l, l80_number(l, (uint16_t)(at - seg)));
    l80_con(l, '\t');
    l80_number(l, entry);
    l80_con(l, '\t');
    l80_number(l, (uint16_t)(l->end[AREA_FIX] - entry));
    l80_newline(l);
}

/* [1A0A] */
static void define(l80_t *l, const fix_t *f)
{
    uint8_t old = l->mem[f->b];
    uint16_t head = l80_value(l, f->b);
    l->mem[f->b] = old | SYM_PUBLIC;
    l80_set_value(l, f->b, f->a);
    if (!(old & SYM_PUBLIC) && head)
        l80_fill_chain(l, head, f->a);
}

static void save_segment(l80_t *l);

static void run_fix(l80_t *l, const fix_t *f, uint16_t entry)
{
    uint16_t at;
    switch (f->flag & 7) {
    case 0:
        at = l80_to_buffer(l, f->a);
        if (word(l, at) == 0xFFFF)
            set_word(l, at, f->b);
        else
            bad_fixup(l, f, entry, at);
        break;
    case 1:
        l80_fill_chain(l, f->a, f->b);
        break;
    case 2:
        at = (uint16_t)(f->b + 1);
        if (l->mem[at] & SYM_PUBLIC)
            l80_fill_chain(l, f->a, l80_value(l, at));
        else if (f->a)
            l80_join_chain(l, at, f->a);
        break;
    case 3:
        define(l, f);
        break;
    case 6:                     /* another overlay segment */
        save_segment(l);
        l->overlay = (uint8_t)(f->a >> 8);
        if (l->overlay)
            l->end[0] = l80_load_overlay(l, l->seg[SEG_DATA], l->overlay);
        break;
    default:                    /* these stay to the end of the link */
        l->mem[l->kept--] = (f->flag & 7) | 0xC0;
        l80_put_down(l, &l->kept, f->a);
        l80_put_down(l, &l->kept, f->b);
    }
}

/* [191A] The size of the data or program is known: put the program behind the
 * data and do the fixups. */
void l80_place(l80_t *l)
{
    if (!l->overlaid && !l->pending)
        return;
    l80_note_free(l);
    if (l->pending) {
        uint16_t to = l->end[0], from = l->seg[SEG_PROG];
        uint16_t by = (uint16_t)(to - l->start[1]);
        l->pending = 0;
        l->moved = (uint16_t)(l->moved + by);
        l->seg[SEG_PROG] = (uint16_t)(from + by);
        l->start[1] = to;
        l->end[1] = l80_move(l, to, from, (uint16_t)(l->end[1] - from));
        l->org[1] = l->mod[1] = l80_org_top(l, AREA_DATA);
    }
    l->kept = l->end[AREA_FIX];
    if (l->overlaid)            /* entry points first, for all segments */
        for (uint16_t at = l->kept; at != l->start[AREA_FIX];) {
            fix_t f = read_fix(l, at);
            if ((f.flag & 7) == 3)
                define(l, &f);
            at = f.next;
        }
    for (uint16_t at = l->kept; at != l->start[AREA_FIX];) {
        fix_t f = read_fix(l, at);
        run_fix(l, &f, at);
        at = f.next;
    }
    l->start[AREA_FIX] = l->kept;
    if (l->overlaid) {
        save_segment(l);
        l->end[0] = l->seg[SEG_DATA];
    }
}

/* ---- COBOL overlay segments ---- */

/* [281E] Write the segment that is in memory to its file. */
static void save_segment(l80_t *l)
{
    if (!l->overlay)
        return;
    l->overlaid = l->overlay;
    uint16_t n = l80_amount(l, AREA_DATA), at = l->seg[SEG_DATA];
    l->mem[at] = (uint8_t)(n >> 8);
    l->mem[(uint16_t)(at + 1)] = (uint8_t)n;
    l80_save_overlay(l, at, n, l->overlay);
}

/* [27D8] Special item 5: the next segment starts. */
void l80_overlay_item(l80_t *l)
{
    save_segment(l);
    l->overlay = l->item[2];
    l->end[0] = l->seg[SEG_DATA];
    l->sized[0] = 0;
    uint16_t at = l80_new_fix(l);
    l->mem[at--] = 0xC6;
    l->mem[at] = l->overlay;
}

/* ---- End of the link ---- */

/* [0B4F] Take the start address from the name in /E:NAME or /G:NAME. */
void l80_start_address(l80_t *l)
{
    uint16_t s;
    if (!l->start_name[0])
        return;
    memcpy(l->item, l->start_name, 7);
    if (!l80_symbol(l, 0, &s, NULL) && (l->mem[s] & SYM_PUBLIC)) {
        l->exec = l80_value(l, s);
        return;
    }
    l80_puts(l, "?Start symbol - ");
    l80_print_name(l, s);
    l->start_name[0] = 0;
    l80_fail(l, " - undefined");
}

/* [084B] Search the libraries that modules asked for. */
static void requested_libraries(l80_t *l)
{
    if (!l->undef_flag)
        return;
    for (uint16_t s = l->end[AREA_SYM]; s != l->start[AREA_SYM];
         s = l80_next_symbol(l, s)) {
        if ((l->mem[s] & 0xE0) == (SYM_LIBRARY | SYM_PUBLIC)) {
            int n = l->mem[s] & SYM_LEN;
            l->mem[s] ^= SYM_PUBLIC;
            memcpy(l->in_name, "        REL", 12);
            for (int i = 0; i < n; i++)
                l->in_name[i] = (char)(l->mem[(uint16_t)(s - 3 - i)] & 0x7F);
            l->in_path = NULL;
            l80_open(l);
            l->searched = 1;
            l80_search(l);
            l->undef_flag = l->undefined != 0;
        }
        if (!l->undef_flag)
            break;
    }
}

/* [08D8] $$PROG, $COMNM and $MEMRY get their values if they are defined. */
static void special_symbols(l80_t *l, uint16_t top)
{
    uint16_t v;
    if (l80_find_public(l, "$$PROG", &v))
        set_word(l, l80_to_buffer(l, v), l->org[0]);
    if (l80_find_public(l, "$COMNM", &v)) {
        uint16_t at = l80_to_buffer(l, v);
        const uint8_t *p = l->hdr;
        do
            l->mem[at++] = *p;
        while (*p++);
    }
    if (l80_find_public(l, "$MEMRY", &v)) {
        uint16_t at = l80_to_buffer(l, v);
        if (at < l->start[AREA_FIX] && at >= l->base)
            set_word(l, at, top);
    }
}

static int pop(l80_t *l, uint16_t *v)
{
    if (--l->npolish & 0x80)
        return 0;
    *v = l->polish[l->npolish];
    return 1;
}

/* [0985] One step of an expression. Returns 0 if the stack does not fit. */
static int polish_step(l80_t *l, const fix_t *f)
{
    uint8_t op = (uint8_t)(f->a >> 8);
    uint16_t x = 0, y = 0;

    if ((op & 0x0F) >= 12) {
        l->npolish++;
        return 0;
    }
    switch (op & 0x0F) {
    case 0:
        x = f->b;
        if (op & 0x80)
            x = l80_value(l, (uint16_t)(f->b + 1));
        break;
    case 1:
    case 2: {
        uint16_t at = l80_to_buffer(l, f->b);
        if (!pop(l, &x) || l->npolish)
            return 0;
        l->mem[at] = (uint8_t)x;
        if (op == 2)
            l->mem[(uint16_t)(at + 1)] = (uint8_t)(x >> 8);
        return 1;
    }
    default:
        if (!pop(l, &x))
            return 0;
        if ((op & 0x0F) >= 7 && !pop(l, &y))
            return 0;
    }
    switch (op & 0x0F) {
    case 3:  x >>= 8; break;
    case 4:  x &= 0xFF; break;
    case 5:  x = (uint16_t)~x; break;
    case 6:  x = (uint16_t)-x; break;
    case 7:  x = (uint16_t)(y - x); break;
    case 8:  x = (uint16_t)(y + x); break;
    case 9:  x = (uint16_t)((unsigned)y * x); break;
    case 10: x = x ? y / x : 0; break;
    case 11: x = x ? y % x : 0; break;
    }
    l->polish[l->npolish++] = x;
    return 1;
}

/* [094D] */
static void kept_fixups(l80_t *l)
{
    l->npolish = 0;
    for (uint16_t at = l->end[AREA_FIX]; at != l->start[AREA_FIX];) {
        fix_t f = read_fix(l, at);
        at = f.next;
        if ((f.flag & 7) == 7) {
            if (!polish_step(l, &f))
                break;
            continue;
        }
        uint16_t p = l80_to_buffer(l, f.a);
        uint16_t by = f.flag == 0xC5 ? (uint16_t)-f.b : f.b;
        set_word(l, p, (uint16_t)(word(l, p) + by));
    }
}

/* [083A] Libraries, totals, the last fixups and the output files. */
void l80_finish(l80_t *l)
{
    if (!l->loaded)
        l80_fail(l, "?Nothing Loaded");
    requested_libraries(l);
    l80_newline(l);
    l->opts &= OPT_HEX | OPT_SYM;
    l80_report(l, 1);
    l80_con(l, '[');
    l80_number(l, l->exec);
    l80_con(l, '\t');
    uint16_t top = l80_org_top(l, AREA_DATA);
    special_symbols(l, top);
    l80_number(l, top);
    l80_con(l, '\t');
    kept_fixups(l);
    top = l80_org_top(l, AREA_DATA);
    if (l->split && l80_org_top(l, AREA_PROG) >= top)
        top = l80_org_top(l, AREA_PROG);
    l80_decimal(l, (uint8_t)((top >> 8) + ((top & 0xFF) != 0) - 1));
    l80_con(l, ']');
    l80_newline(l);
    if (l->npolish)
        l80_fail(l, "?Illegal Polish Exp");
    if (l->out_name[0] && l->out_name[0] != ' ')
        l80_write_program(l);
}
