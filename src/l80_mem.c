/* Memory areas and addresses. Numbers in brackets are addresses in L80.COM. */
#include "macro80/l80.h"

/* The current module's position in area 0 or 1. */
uint16_t *l80_cur(l80_t *l, int area)
{
    return &l->seg[area == AREA_DATA ? SEG_DATA : SEG_PROG];
}

/* Target address of the end of an area. */
uint16_t l80_org_top(const l80_t *l, int area)
{
    return (uint16_t)(l->org[area] - l->start[area] + l->end[area]);
}

uint16_t l80_amount(const l80_t *l, int area)
{
    return (uint16_t)(l->end[area] - l->start[area]);
}

void l80_clear(l80_t *l, uint16_t from, uint16_t to)
{
    while (from != to)
        l->mem[from++] = 0;
}

/* Copy so that overlapping parts survive; return the end of the copy. */
uint16_t l80_move(l80_t *l, uint16_t to, uint16_t from, uint16_t n)
{
    if (to >= from)
        for (uint16_t i = n; i-- > 0;)
            l->mem[(uint16_t)(to + i)] = l->mem[(uint16_t)(from + i)];
    else
        for (uint16_t i = 0; i < n; i++)
            l->mem[(uint16_t)(to + i)] = l->mem[(uint16_t)(from + i)];
    return (uint16_t)(to + n);
}

static uint16_t free_total(const l80_t *l)
{
    unsigned n = 0;
    for (int i = 0; i < 3; i++)
        n += (unsigned)l->start[i + 1] - l->end[i];
    return (uint16_t)n;
}

/* [1C86] */
void l80_note_free(l80_t *l)
{
    uint16_t n = free_total(l);
    if (n < l->free_bytes)
        l->free_bytes = n;
}

/* [1D73] Area 1 moves, and the pointers into it with it. */
static void shift_program(l80_t *l, uint16_t to)
{
    uint16_t by = (uint16_t)(to - l->start[AREA_PROG]);
    l->moved = (uint16_t)(l->moved + by);
    l->seg[SEG_PROG] = (uint16_t)(l->seg[SEG_PROG] + by);
    uint16_t common = (uint16_t)(l->seg[SEG_COMMON] + by);
    if (common >= to)
        l->seg[SEG_COMMON] = common;
}

/* [1B7E] Share out the free memory so that an area gets "more" extra bytes
 * than the gap beside it holds. */
static void make_room(l80_t *l, int area, uint16_t more)
{
    uint16_t size[4], gap[3], total = free_total(l), need;

    need = area < AREA_FIX
               ? (uint16_t)(l->start[area + 1] - l->end[area] + more)
               : (uint16_t)(l->start[area] - l->end[area - 1] + more);
    /* The original looks at the high byte only, so it wants 256 bytes over. */
    if (total < need || total - need < 256)
        l80_fail(l, "?Out of memory");
    total = (uint16_t)(total - need);
    for (int i = 0; i < 4; i++)
        size[i] = (uint16_t)(l->end[i] - l->start[i]);
    size[area] = (uint16_t)(size[area] + need);
    gap[0] = total / 2;
    total = (uint16_t)(total - gap[0]);
    gap[1] = total / 2;
    gap[2] = (uint16_t)(total - gap[1]);

    int todo[2] = {1, 1};
    while (todo[0] || todo[1]) {
        uint16_t pos = l->start[0];
        int progress = 0;
        for (int i = 0; i < 2; i++) {
            uint16_t to = (uint16_t)(pos + size[i] + gap[i]);
            uint16_t end = (uint16_t)(to + size[i + 1]);
            pos = to;
            if (!todo[i] || end >= l->start[i + 2])
                continue;
            uint16_t from = l->start[i + 1];
            uint16_t n = (uint16_t)(l->end[i + 1] - from);
            if (i == 0) {
                shift_program(l, to);
            } else {
                n++;            /* this area holds start+1 to end */
                if (l->growing_fix)
                    to = (uint16_t)(to + 5);
            }
            l->start[i + 1] = pos;
            l->end[i + 1] = end;
            l80_move(l, to, from, n);
            todo[i] = 0;
            progress = 1;
        }
        if (!progress)
            l80_fail(l, "?Out of memory");
    }
    l->mem[l->start[AREA_FIX]] = 0;
    l->start[AREA_SYM] = (uint16_t)(l->end[AREA_SYM] - size[AREA_SYM]);
    l->end[AREA_DATA] = (uint16_t)(l->start[AREA_DATA] + size[AREA_DATA]);
}

/* [1B0B] Move the free side of an area to "want", and make room if needed.
 * Returns where that side is now. */
uint16_t l80_grow(l80_t *l, int area, uint16_t want)
{
    uint16_t *side = area < AREA_FIX ? &l->end[area] : &l->start[area];
    uint16_t limit, more;
    int fits;

    if (area < AREA_FIX) {
        l->loaded = (uint8_t)(2 * area + 1);
        limit = l->start[area + 1];
        more = (uint16_t)(want - limit);
        fits = want < limit && want >= l->start[area];
    } else {
        limit = l->end[area - 1];
        more = (uint16_t)(limit - want);
        fits = limit < want;
    }
    if (fits)
        *side = want;
    else
        make_room(l, area, more);
    return *side;
}

/* [1E21] Buffer address, in segment l->mode, to target address. Returns the
 * carry, which means the address was not checked any further. */
int l80_to_target(const l80_t *l, uint16_t *addr)
{
    int area = l->mode == SEG_PROG;
    if (l->mode == SEG_ABS)
        return 1;
    if (l->mode == SEG_COMMON)
        area = l->end[AREA_DATA] < *addr;
    if (area == AREA_PROG && l->pending)
        return 1;
    unsigned sum = l->org[area] + (unsigned)(uint16_t)(*addr - l->start[area]);
    *addr = (uint16_t)sum;
    return sum > 0xFFFF;
}

static const char *const area_name[2] = {"Data", "Program"};

static void print_area(l80_t *l, int area)
{
    l80_puts(l, area_name[area]);
    l80_puts(l, " area");
}

static void overlaying(l80_t *l, int area)
{
    l80_warn(l, "%Overlaying ");
    print_area(l, area);
    l80_newline(l);
}

/* [06E5] Find the area that holds a target address, or -1. With an area in
 * "self", check instead that it can start there. */
int l80_overlap(l80_t *l, int self, uint16_t addr)
{
    for (int k = 0; k < 2; k++) {
        uint16_t top = l80_org_top(l, k);
        if (l->org[k] >= (uint16_t)(addr + 1) || l->org[k] == top)
            continue;
        if (top >= addr) {
            if (self < 0)
                return k;
            if (self != k)
                overlaying(l, k);
        } else if (self >= 0 && self != k &&
                   top >= (uint16_t)(l->org[self] + 1)) {
            l80_puts(l, "?Intersecting ");
            print_area(l, k);
            l80_fail(l, "");
        }
    }
    return -1;
}

/* [1E5E] Target address to buffer address. */
uint16_t l80_to_buffer(l80_t *l, uint16_t addr)
{
    int k = l80_overlap(l, -1, addr);
    return k < 0 ? addr : (uint16_t)(addr + l->start[k] - l->org[k]);
}

/* [1E86] To target address, with a check that the address is not inside the
 * other area. kind: 0 start address, 1 external, 2 public. */
void l80_check_addr(l80_t *l, int kind, uint16_t *addr)
{
    static const char *const what[] = {" Start = ", " External ",
                                       " Public = "};
    if (l80_to_target(l, addr))
        return;
    int other = l->mode >= SEG_DATA;
    if (other && l->pending)
        return;
    uint16_t top = l80_org_top(l, other);
    if (l->org[other] >= *addr || *addr >= top)
        return;
    l80_puts(l, "?Intersecting ");
    print_area(l, other);
    l80_con(l, ',');
    l80_puts(l, what[kind]);
    if (kind) {
        for (int i = 1; i <= l->item[0]; i++)
            l80_con(l, l->item[i]);
        l80_con(l, '(');
    }
    l80_number(l, top);
    if (kind)
        l80_con(l, ')');
    l80_fail(l, "");
}

/* [0621] Start area 1 where it has to go in the end if that fits, or else in
 * the middle of the free memory. */
void l80_divide(l80_t *l)
{
    uint16_t end = l->end[AREA_DATA], fix = l->start[AREA_FIX];
    uint16_t gap = (uint16_t)(l->org[1] - l->org[0]);

    l->pending = 1;
    uint16_t at = (uint16_t)(end + gap);
    if (l->org[1] < l->org[0] || !l->split || fix < at) {
        unsigned room = (uint16_t)(fix - end) | (fix < end ? 0x10000u : 0);
        at = (uint16_t)(end + room / 2);
    }
    at++;
    l->start[AREA_PROG] = l->end[AREA_PROG] = l->seg[SEG_PROG] = at;
}

/* [0565] Move the start of an area to a target address. aseg: for ASEG code,
 * which leaves the addresses of the relocatable segments alone. */
void l80_set_org(l80_t *l, int area, uint16_t addr, int aseg)
{
    if (!aseg && !l->split)
        area = AREA_DATA;
    l80_overlap(l, area, addr);
    if (!aseg && l80_amount(l, area) == 0) {
        l->org[area] = l->mod[area] = addr;
        return;
    }
    if (addr < l->org[area]) {
        /* Below the present start: move everything up. */
        uint16_t by = (uint16_t)(l->org[area] - addr);
        uint16_t end = l->end[area];
        l80_grow(l, area, (uint16_t)(end + by));
        uint16_t from = l->start[area], to = (uint16_t)(from + by);
        l80_move(l, to, from, (uint16_t)(end - from));
        l80_clear(l, from, to);
        if (!aseg) {
            *l80_cur(l, area) = l->start[area];
            l->org[area] = l->mod[area] = addr;
        }
        return;
    }
    uint16_t off = (uint16_t)(addr - l->org[area]);
    int inside = l80_org_top(l, area) >= (uint16_t)(addr + 1);
    if (inside)
        overlaying(l, area);
    uint16_t at = (uint16_t)(l->start[area] + off);
    if (!aseg) {
        l->mod[area] = addr;
        *l80_cur(l, area) = at;
    }
    if (!inside) {
        uint16_t end = l->end[area];
        l80_clear(l, end, l80_grow(l, area, at));
    }
}

/* [04B1] /P and /D. The first /D takes the program out of area 0. */
void l80_origin(l80_t *l, int prog, uint16_t addr)
{
    if (prog || l->split) {
        l80_set_org(l, prog, addr, 0);
        return;
    }
    l80_overlap(l, AREA_DATA, addr);
    l->org[1] = l->mod[1] = l->org[0];
    l->org[0] = l->mod[0] = addr;
    uint16_t from = l->start[0], n = l80_amount(l, AREA_DATA);
    l->end[0] = l->seg[SEG_DATA] = from;
    l80_divide(l);
    l80_grow(l, AREA_PROG, (uint16_t)(l->start[1] + n));
    from = l->start[0];
    l->seg[SEG_PROG] = l80_move(l, l->start[1], from, n);
    l->pending = 0;
    l->split = 1;
    l80_clear(l, from, l->start[1]);
}
