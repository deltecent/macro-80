/* Modules and symbols.
 *
 * Modules read from the file stay in memory, linked from l->heap up: two bytes
 * with the address of the next one, then the contents. When memory is full the
 * first one is dropped, and the file is read again if it is needed later.
 *
 * Symbols go down from l->top. From the flag byte down: number of the module,
 * segment, value (high, low); for a listing also the symbol that names the
 * module (high, low) and the next symbol of the same name (high, low; the last
 * one has LSYM_END and leads to the first); then the name. */
#include "macro80/lib80.h"

#include <string.h>

/* ---- Memory ---- */

static uint16_t word_up(const lib80_t *l, uint16_t a)
{
    return (uint16_t)(l->mem[a] | l->mem[(uint16_t)(a + 1)] << 8);
}

static void set_word_up(lib80_t *l, uint16_t a, uint16_t v)
{
    l->mem[a] = (uint8_t)v;
    l->mem[(uint16_t)(a + 1)] = (uint8_t)(v >> 8);
}

static void out_of_memory(lib80_t *l)
{
    lib80_fail(l, "Out of memory");
}

/* [0BFC] The list of the command grows to end. */
void lib80_need(lib80_t *l, uint16_t end)
{
    l->list = end;
    if (l->top < end)
        out_of_memory(l);
}

/* [0C12] Set the end of the symbols, and drop a module if they come too near.
 */
void lib80_make_room(lib80_t *l, uint16_t sym_end)
{
    l->sym_end = sym_end;
    if ((uint16_t)(l->heap_end + 256) < sym_end)
        return;
    uint16_t next = word_up(l, l->heap);
    if (next == 0)
        out_of_memory(l);
    l->first_kept++;
    uint16_t n = (uint16_t)(l->heap_end - next);
    uint16_t down = (uint16_t)(next - l->heap);
    for (uint16_t i = 0; i != n; i++)
        l->mem[(uint16_t)(l->heap + i)] = l->mem[(uint16_t)(next + i)];
    l->heap_end = (uint16_t)(l->heap_end - down);
    l->in_mem = (uint16_t)(l->in_mem - down);
    for (uint16_t at = l->heap; (next = word_up(l, at)) != 0; at = next) {
        next = (uint16_t)(next - down);
        set_word_up(l, at, next);
        if (next == l->heap_end)
            break;
    }
    set_word_up(l, l->heap_end, 0);
}

/* ---- Symbols ---- */

static void set_down(lib80_t *l, uint16_t a, uint16_t v)
{
    l->mem[a] = (uint8_t)(v >> 8);
    l->mem[(uint16_t)(a - 1)] = (uint8_t)v;
}

static uint16_t get_down(const lib80_t *l, uint16_t a)
{
    return (uint16_t)(l->mem[a] << 8 | l->mem[(uint16_t)(a - 1)]);
}

static void set_place(lib80_t *l, uint16_t sym)
{
    l->mem[(uint16_t)(sym - 1)] = l->number;
    l->mem[(uint16_t)(sym - 2)] = l->segment;
}

/* From the flag byte to the first letter. */
static uint16_t name_offset(const lib80_t *l)
{
    return l->listing ? 9 : 5;
}

/* [04B4] */
static uint8_t put_decimal(lib80_t *l, uint16_t *at, uint8_t v)
{
    uint8_t n = v >= 10 ? put_decimal(l, at, v / 10) : 0;
    l->mem[(*at)--] = (uint8_t)('0' + v % 10);
    return (uint8_t)(n + 1);
}

/* [047E] The symbol that names this module. A module without a name gets its
 * number. */
uint16_t lib80_module(lib80_t *l)
{
    if (l->module == 0) {
        uint16_t sym = l->sym_end;
        l->module = sym;
        set_place(l, sym);
        uint16_t at = (uint16_t)(sym - name_offset(l));
        uint8_t n = put_decimal(l, &at, l->number);
        lib80_make_room(l, at);
        l->mem[sym] = (uint8_t)(LSYM_MODULE + n);
        if (l->listing) {
            /* The original leaves this out, and prints parts of itself. */
            l->mem[sym] |= LSYM_END;
            set_down(l, (uint16_t)(sym - 5), sym);
            set_down(l, (uint16_t)(sym - 7), sym);
        }
    }
    return l->module;
}

/* [04CC] */
static uint16_t insert(lib80_t *l, uint8_t kind)
{
    uint16_t module = kind & LSYM_MODULE ? 0 : lib80_module(l);
    uint16_t sym = l->sym_end;
    if (kind & LSYM_MODULE)
        module = l->module = sym;
    l->mem[sym] = (uint8_t)(kind + l->name[0]);
    set_place(l, sym);
    if (l->listing) {
        set_down(l, (uint16_t)(sym - 5), module);
        set_down(l, (uint16_t)(sym - 7), sym);
        l->mem[sym] = (uint8_t)(l->mem[sym] + LSYM_END);
    }
    uint16_t at = (uint16_t)(sym - name_offset(l));
    for (int i = 1; i <= l->name[0]; i++)
        l->mem[at--] = l->name[i];
    lib80_make_room(l, at);
    return sym;
}

/* [03FF] A listing has one symbol for each module that uses a name. */
static int find_in_module(lib80_t *l, uint8_t kind, uint16_t *sym)
{
    uint16_t first = *sym, at = first;
    uint16_t module = kind & LSYM_MODULE ? first : lib80_module(l);
    while (!l->find_only) {
        if (l->mem[(uint16_t)(at - 1)] == l->number &&
            get_down(l, (uint16_t)(at - 5)) == module)
            break;
        if (!(l->mem[at] & LSYM_END)) {
            at = get_down(l, (uint16_t)(at - 7));
            continue;
        }
        uint16_t new = l->sym_end;
        l->mem[at] &= (uint8_t)~LSYM_END;
        set_down(l, (uint16_t)(at - 7), new);
        l->mem[new] = (uint8_t)(kind + LSYM_END);
        if (kind & LSYM_MODULE)
            l->module = new;
        set_place(l, new);
        set_down(l, (uint16_t)(new - 3), 0);
        set_down(l, (uint16_t)(new - 5), module);
        set_down(l, (uint16_t)(new - 7), first);
        lib80_make_room(l, (uint16_t)(new - 9));
        *sym = new;
        return 0;
    }
    if (kind & LSYM_MODULE)
        l->module = at;
    *sym = at;
    return 1;
}

/* [03BF] Find or add the name of the item. Returns 1 if it was there. */
int lib80_symbol(lib80_t *l, uint8_t kind, uint16_t *sym)
{
    uint16_t off = name_offset(l);
    uint8_t n;
    for (uint16_t s = l->top; s != l->sym_end; s = (uint16_t)(s - off - n)) {
        n = l->mem[s] & LSYM_LEN;
        if ((l->mem[s] ^ kind) & (LSYM_COMMON | LSYM_MODULE) ||
            l->name[0] != n)
            continue;
        int i = 0;
        while (i < n && l->mem[(uint16_t)(s - off - i)] == l->name[i + 1])
            i++;
        if (i < n)
            continue;
        *sym = s;
        return l->listing ? find_in_module(l, kind, sym) : 1;
    }
    if (!l->find_only)
        *sym = insert(l, kind);
    return 0;
}

/* ---- Selecting modules ---- */

static _Noreturn void unknown_module(lib80_t *l)
{
    lib80_fail(l, "Module name/number not found in file");
}

/* [102C] Read the next module of the file into memory. Returns 0 at the end of
 * the file, else where the module is. As in the original, that is wrong if
 * lib80_module drops a module here: this needs a second module of the same
 * name, which gets a number, and full memory. */
static uint16_t read_module(lib80_t *l)
{
    lib80_item_t it;
    l->number = ++l->last_read;
    if (l->number == 0) {               /* the original loses its place */
        if (l->paths)
            lib80_fail(l, "More than 255 modules in file");
        fputs("lib80: more than 255 modules in a file; the result is wrong\n",
              stderr);
    }
    l->from_disk = l->number;
    if (l->first_kept == 0)
        l->first_kept = 1;
    l->module = 0;
    l->in_mem = l->heap_end;
    l->heap_end = (uint16_t)(l->heap_end + 2);
    l->at_end = 0;
    for (;;) {
        if (lib80_item(l, &it) != LIB_ITEM_LINK)
            continue;
        uint16_t sym;
        if (it.code == 2)
            lib80_symbol(l, LSYM_MODULE, &sym);
        else if (it.code >= 14)
            break;
    }
    set_word_up(l, l->in_mem, l->heap_end);
    l->from_disk = 0;
    set_word_up(l, l->heap_end, 0);
    if (it.code == 14) {
        uint16_t at = l->in_mem;
        lib80_module(l);
        return at;
    }
    l->total = --l->last_read;
    l->number = l->total;
    return 0;
}

/* [114A] Start again at the beginning of the file. The names of its modules no
 * longer count. */
static void reopen(lib80_t *l)
{
    lib80_open(l);
    l->new_file = l->first_kept = l->last_read = l->number = l->total = 0;
    l->heap_end = l->heap;
    set_word_up(l, l->heap, 0);
    for (uint16_t s = l->top; s != l->sym_end;
         s = (uint16_t)(s - name_offset(l) - (l->mem[s] & LSYM_LEN)))
        if (l->mem[s] & LSYM_MODULE)
            l->mem[s] |= LSYM_COMMON;
}

/* [0FE3] Go to a module by its number. */
static uint8_t go_to(lib80_t *l, uint8_t number)
{
    if (number == 0xFF)                 /* the original hangs */
        unknown_module(l);
    while (l->first_kept >= number + 1)
        reopen(l);
    uint8_t steps = (uint8_t)(number - l->first_kept);
    uint16_t at = l->heap;
    while (steps && word_up(l, at) >= 0x100) {
        at = word_up(l, at);
        steps--;
    }
    while (steps || word_up(l, at) < 0x100) {
        uint8_t n = (uint8_t)(number - l->last_read);
        do {
            at = read_module(l);
            if (!at)
                unknown_module(l);
        } while (--n);
        steps = 0;
    }
    l->in_count = 0xFF;
    l->number = number;
    l->in_mem = (uint16_t)(at + 2);
    return number;
}

/* The number of the module whose name is in the entry. */
static uint8_t find_module(lib80_t *l, uint16_t name, uint8_t n)
{
    uint16_t sym;
    if (n > 7)
        unknown_module(l);
    l->name[0] = n;
    for (int i = 0; i < n; i++)
        l->name[i + 1] = l->mem[(uint16_t)(name + i)];
    l->find_only = 1;
    int found = lib80_symbol(l, LSYM_MODULE, &sym);
    l->find_only = 0;
    while (!found) {
        if (!read_module(l))
            unknown_module(l);
        sym = l->module;
        found = (l->mem[sym] & LSYM_LEN) == n;
        for (int i = 0; found && i < n; i++)
            found = l->mem[(uint16_t)(sym - name_offset(l) - i)] ==
                    l->mem[(uint16_t)(name + i)];
    }
    return l->mem[(uint16_t)(sym - 1)];
}

/* [10A1] Go to the module of an entry: flags, length of the name, offset, name.
 */
static uint8_t go_to_entry(lib80_t *l, uint16_t entry)
{
    uint8_t n = l->mem[(uint16_t)(entry + 1)];
    uint8_t offset = l->mem[(uint16_t)(entry + 2)];
    uint8_t number;
    if (n) {
        number = find_module(l, (uint16_t)(entry + 3), n);
        if (l->mem[entry] & LIB_MINUS)
            return go_to(l, (uint8_t)(number - offset));
        return go_to(l, (uint8_t)(number + offset));
    }
    if (offset)                         /* a minus has no effect here */
        return go_to(l, offset);
    if ((l->mem[entry] & 7) != LIB_LAST)
        return go_to(l, 1);
    if (l->total == 0) {
        l->from_disk = 1;
        while (read_module(l))
            ;
        l->from_disk = 0;
    }
    return go_to(l, l->total);
}

/* [0F8A] Next entry of the list. For a file, also set the name; l->new_file is
 * set if it is another file. Returns -1 at the end of the list. */
int lib80_entry(lib80_t *l, uint16_t *entry)
{
    l->new_file = 0;
    if (l->list == l->heap)
        return -1;
    uint16_t at = *entry = l->list;
    uint8_t type = l->mem[at] & 7;
    if (type == LIB_FILE) {
        uint8_t *name = l->mem + at + 3;
        if (name[8] == ' ')
            memcpy(name + 8, "REL", 3);
        if (memcmp(l->in_name, name, 11) != 0)
            l->new_file = 1;
        memcpy(l->in_name, name, 11);
        l->in_drive = l->mem[(uint16_t)(at + 2)];
    }
    l->list = (uint16_t)(at + 3 + l->mem[(uint16_t)(at + 1)]);
    return type;
}

/* [0F33] Go to the next module of the command. Returns 0 if there is none. */
static int next_module(lib80_t *l)
{
    uint16_t entry;
    l->next_module = 0;
    l->module = 0;
    if (l->range_end) {
        if (l->number != l->range_end) {
            go_to(l, (uint8_t)(l->number + 1));
            return 1;
        }
        l->range_end = 0;
    }
    for (;;) {
        int type = lib80_entry(l, &entry);
        if (type < 0)
            return 0;
        if (type == LIB_FILE) {
            if (l->new_file)
                reopen(l);
            continue;
        }
        uint8_t first = go_to_entry(l, entry);
        if (type == LIB_ONE)
            return 1;
        lib80_entry(l, &entry);
        uint8_t last = go_to_entry(l, entry);
        l->range_end = last;
        if (first >= (uint8_t)(last + 1))
            lib80_fail(l, "First module in Until clause after last");
        go_to(l, first);
        return 1;
    }
}

/* [0F0E] Next item of the modules in the command. An end-of-file item follows
 * the last one. */
int lib80_next(lib80_t *l, lib80_item_t *it)
{
    uint16_t sym;
    if (l->next_module && !next_module(l)) {
        it->code = 15;
        return it->kind = LIB_ITEM_LINK;
    }
    l->at_end = 0;
    if (lib80_item(l, it) == LIB_ITEM_LINK) {
        if (it->code == 2)
            lib80_symbol(l, LSYM_MODULE, &sym);
        else if (it->code == 14)
            l->next_module = 1;
    }
    return it->kind;
}
