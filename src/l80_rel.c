/* Reading REL files: a stream of bits. */
#include "macro80/l80.h"
#include "macro80/host.h"

#include <stdlib.h>
#include <string.h>

/* The name of a file as CP/M sees it, without the blanks. */
void l80_name_path(const char *name, char *path)
{
    for (int i = 0; i < 8 && name[i] != ' '; i++)
        *path++ = name[i];
    if (name[8] != ' ')
        *path++ = '.';
    for (int i = 8; i < 11 && name[i] != ' '; i++)
        *path++ = name[i];
    *path = 0;
}

/* [078E] */
void l80_open(l80_t *l)
{
    char name[16];
    if (l->in)
        fclose(l->in);
    l80_name_path(l->in_name, name);
    l->in = host_open("", 0, l->in_path ? l->in_path : name);
    if (!l->in)
        l80_missing(l);
    l->buf_pos = L80_RECORD;
    l->nbits = 0xFF;
}

/* [07B0] Next byte. A short last record leaves the rest of the buffer as it
 * was. */
uint8_t l80_get(l80_t *l)
{
    if (l->buf_pos & 0x80) {
        if (!l->in || fread(l->buf, 1, L80_RECORD, l->in) == 0)
            l80_fail(l, l->hdr_open ? "?End of file on common runtime header"
                                    : "?Loading Error");
        l->buf_pos = 0;
    }
    return l->buf[l->buf_pos++];
}

static uint8_t get_bits(l80_t *l, int n)
{
    unsigned v = 0;
    while (n-- > 0) {
        if (++l->nbits == 0) {
            l->bits = l80_get(l);
            l->nbits = (uint8_t)-8;
        }
        v = v << 1 | l->bits >> 7;
        l->bits = (uint8_t)(l->bits << 1);
    }
    return (uint8_t)v;
}

/* [1768] Add the buffer address of a segment to an address. */
void l80_relocate(l80_t *l, uint8_t mode, uint16_t *addr)
{
    if (mode == SEG_PROG && l->pending) {
        l->overflow = 0;
        return;
    }
    unsigned sum = (unsigned)*addr + l->seg[mode & 3];
    l->overflow = sum > 0xFFFF;
    *addr = (uint16_t)sum;
}

static void address(l80_t *l, uint8_t mode, uint16_t *value)
{
    l->mode = mode;
    unsigned v = get_bits(l, 8);
    v |= (unsigned)get_bits(l, 8) << 8;
    *value = (uint16_t)v;
    l80_relocate(l, mode, value);
}

/* [16EC] The code is the byte or the number of the link item. */
int l80_read_item(l80_t *l, uint8_t *code, uint16_t *value)
{
    l->mode = SEG_ABS;
    if (!get_bits(l, 1)) {
        *code = get_bits(l, 8);
        return ITEM_BYTE;
    }
    uint8_t mode = get_bits(l, 2);
    if (mode) {
        address(l, mode, value);
        return ITEM_ADDR;
    }
    *code = get_bits(l, 4);
    if (*code >= 5 && *code != 15)
        address(l, get_bits(l, 2), value);
    if (*code < 8) {
        uint8_t n = get_bits(l, 3);
        l->item[0] = n ? n : 1;
        l->item[1] = ' ';
        for (int i = 1; i <= n; i++)
            l->item[i] = get_bits(l, 8);
    }
    if (*code == 14) {          /* the next module starts on a byte */
        l->bits = 0;
        l->nbits = 0xFF;
    }
    return ITEM_LINK;
}
