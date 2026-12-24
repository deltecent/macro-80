/* Files of LIB80: a stream of bits in, a stream of bits out. */
#include "macro80/lib80.h"
#include "macro80/host.h"
#include "macro80/l80.h"

#include <stdlib.h>
#include <string.h>

/* CP/M records a file in the directory each time an extent is full. */
enum { EXTENT = 128 };

/* The original never sees the end of a file. It would read for ever where
 * this many records did not bring an end-of-file item. */
enum { TOO_MANY = 65536 };

static const char read_error[] = "File read error";
static const char write_error[] = "Library write error";

/* ---- Input ---- */

/* [0D90] */
void lib80_open(lib80_t *l)
{
    char name[16];
    if (l->in)
        fclose(l->in);
    l80_name_path(l->in_name, name);
    l->in = host_open("", 0, l->paths && l->in_name[0] == '@'
                                 ? l->paths[atoi(l->in_name + 1)] : name);
    l->in_pos = LIB_RECORD;
    l->at_end = 0;
    if (!l->in)
        lib80_fail(l, "File not found");
    l->in_count = 0xFF;
}

/* [0E73] Next byte. A byte from the disk is also kept in memory. At the end of
 * the file the last record comes again, as in the original. */
uint8_t lib80_byte(lib80_t *l)
{
    if (!l->from_disk) {
        if (++l->at_end > TOO_MANY * 4UL)
            lib80_fail(l, read_error);
        return l->mem[l->in_mem++];
    }
    if (l->in_pos & 0x80) {
        if (l->in && fread(l->mem + LIB_IN, 1, LIB_RECORD, l->in) == 0) {
            if (ferror(l->in))
                lib80_fail(l, read_error);
        }
        if ((!l->in || feof(l->in)) && ++l->at_end > TOO_MANY)
            lib80_fail(l, read_error);
        l->in_pos = 0;
    }
    uint8_t c = l->mem[LIB_IN + l->in_pos++];
    l->mem[l->heap_end++] = c;
    lib80_make_room(l, l->sym_end);
    return c;
}

static unsigned take(lib80_t *l, int n)
{
    unsigned v = 0;
    while (n--) {
        if (++l->in_count == 0) {
            l->in_bits = lib80_byte(l);
            l->in_count = 0xF8;
        }
        v = v << 1 | l->in_bits >> 7;
        l->in_bits = (uint8_t)(l->in_bits << 1);
    }
    return v;
}

static uint16_t take_address(lib80_t *l, uint8_t segment)
{
    l->segment = segment;
    unsigned low = take(l, 8);
    return (uint16_t)(low | take(l, 8) << 8);
}

/* [0ABA] Returns the kind of the item. */
int lib80_item(lib80_t *l, lib80_item_t *it)
{
    l->segment = 0;
    if (!take(l, 1)) {
        it->byte = (uint8_t)take(l, 8);
        return it->kind = LIB_ITEM_BYTE;
    }
    unsigned segment = take(l, 2);
    if (segment) {
        it->value = take_address(l, (uint8_t)segment);
        it->byte = l->segment;
        return it->kind = LIB_ITEM_ADDR;
    }
    it->code = (uint8_t)take(l, 4);
    if (it->code >= 5 && it->code != 15) {
        segment = take(l, 2);
        it->value = take_address(l, (uint8_t)segment);
    }
    if (it->code < 9) {
        unsigned n = take(l, 3);
        l->name[0] = (uint8_t)(n ? n : 1);
        l->name[1] = ' ';
        for (unsigned i = 1; i <= n; i++)
            l->name[i] = take(l, 8) & 0x7F;
    }
    if (it->code == 14) {               /* the next module starts a byte */
        l->in_bits = 0;
        l->in_count = 0xFF;
    }
    it->byte = l->segment;
    return it->kind = LIB_ITEM_LINK;
}

/* ---- Output ---- */

/* Put the finished records in the file. They are lost if the name was changed
 * after the file was made, because CP/M then looks for the new name. */
static void commit(lib80_t *l)
{
    if (l->nrecords && l->out && (l->out_path ||
                                  strcmp(l->out_name, l->made_name) == 0)) {
        if (fwrite(l->records, LIB_RECORD, l->nrecords, l->out) !=
                l->nrecords || fflush(l->out) != 0)
            lib80_fail(l, write_error);
        l->nrecords = 0;
    }
}

/* [0DCB] */
static void put_record(lib80_t *l)
{
    if (l->nrecords == l->room) {
        l->room = l->room ? l->room * 2 : EXTENT;
        l->records = realloc(l->records, l->room * LIB_RECORD);
        if (!l->records)
            abort();
    }
    memcpy(l->records + l->nrecords++ * LIB_RECORD, l->mem + LIB_OUT,
           LIB_RECORD);
    if (l->nrecords >= EXTENT && !l->out_path) {
        commit(l);
        if (l->nrecords)
            lib80_fail(l, write_error);
    }
}

static void put_bit(lib80_t *l, unsigned bit)
{
    l->out_bits = (uint8_t)((unsigned)l->out_bits << 1 | (bit & 1));
    if (++l->out_count)
        return;
    if (l->out_pos & 0x80) {
        put_record(l);
        l->out_pos = 0;
    }
    l->mem[LIB_OUT + l->out_pos++] = l->out_bits;
    l->out_bits = 0;
    l->out_count = 0xF8;
}

void lib80_put_bits(lib80_t *l, unsigned value, int n)
{
    while (n--)
        put_bit(l, value >> n);
}

static void put_word(lib80_t *l, uint16_t v)
{
    lib80_put_bits(l, v & 0xFF, 8);
    lib80_put_bits(l, v >> 8, 8);
}

/* [06C9] [06DB] [0BA7] */
void lib80_put_item(lib80_t *l, const lib80_item_t *it)
{
    if (it->kind == LIB_ITEM_BYTE) {
        lib80_put_bits(l, it->byte, 9);
        return;
    }
    if (it->kind == LIB_ITEM_ADDR) {
        lib80_put_bits(l, 4U | it->byte, 3);
        put_word(l, it->value);
        return;
    }
    lib80_put_bits(l, 4, 3);
    lib80_put_bits(l, it->code, 4);
    if (it->code == 15)
        return;
    if (it->code >= 5) {
        lib80_put_bits(l, it->byte, 2);
        put_word(l, it->value);
    }
    if (it->code == 14) {
        while (l->out_count != 0xF8)
            put_bit(l, 0);
    } else if (it->code < 9) {
        lib80_put_bits(l, l->name[0], 3);
        for (int i = 1; i <= l->name[0]; i++)
            lib80_put_bits(l, l->name[i], 8);
    }
}

/* [0E0A] Start a new library; the one under construction is gone. */
void lib80_create(lib80_t *l)
{
    char name[16];
    l->out_pos = 0;
    if (l->out_open)
        lib80_close(l);
    l80_name_path(l->out_name, name);
    l->out = fopen(name, "wb");
    if (!l->out)
        lib80_fail(l, "Can't enter file");
    strcpy(l->made_name, l->out_name);
    l->out_open = 1;
    l->out_bits = 0;
    l->out_count = 0xF8;
}

/* Open the file of the host form. This is done at the end, so that the library
 * can also be one of the inputs, and an error leaves the old one alone. */
void lib80_create_path(lib80_t *l)
{
    l->out = fopen(l->out_path, "wb");
    if (!l->out)
        lib80_fail(l, "Can't enter file");
    l->out_open = 1;
}

/* [0DE4] */
void lib80_close(lib80_t *l)
{
    static const lib80_item_t end = { .kind = LIB_ITEM_LINK, .code = 15 };
    lib80_put_item(l, &end);
    lib80_put_bits(l, 0, 8);
    if (l->out_pos)
        put_record(l);
    commit(l);
    if (l->nrecords)
        fprintf(stderr, "lib80: %.8s was not finished; its contents are lost\n",
                l->made_name);
    l->nrecords = 0;
    if (l->out && fclose(l->out) != 0) {
        l->out = NULL;
        l->out_open = 0;
        lib80_fail(l, write_error);
    }
    l->out = NULL;
    l->out_open = 0;
}

/* [0EAE] End the library and give it its final name. */
void lib80_finish(lib80_t *l)
{
    char from[16], to[16], old[16];
    if (!l->out_open)
        return;
    lib80_close(l);
    if (l->out_path)
        return;
    l80_name_path(l->out_name, from);
    char name[12];
    strcpy(name, l->out_name);
    memcpy(name + 8, l->final_ext[0] == ' ' ? "REL" : l->final_ext, 3);
    l80_name_path(name, to);
    /* The original forgets the last letter when it deletes the old file. */
    memcpy(l->in_name, name, 10);
    l80_name_path(l->in_name, old);
    remove(old);
    if (strcmp(from, to) != 0)
        rename(from, to);
}

/* The end of the program. A library without /E or /R is not finished. */
void lib80_free(lib80_t *l)
{
    if (l->out_open && !l->out_path) {
        char name[16];
        l80_name_path(l->made_name, name);
        fprintf(stderr, "lib80: %s was not finished; use /E or /R\n", name);
    }
    if (l->in)
        fclose(l->in);
    if (l->out)
        fclose(l->out);
    free(l->records);
    l->in = l->out = NULL;
    l->records = NULL;
}
