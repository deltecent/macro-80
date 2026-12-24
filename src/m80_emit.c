/* Code output: the listing prefix, the location counter and the REL file. */
#include "macro80/m80.h"

#include <string.h>

/* ---- REL bit stream ---- */

static void bits(m80_t *m, unsigned v, int n)
{
    while (n-- > 0) {
        m->rel_byte = (uint8_t)((unsigned)m->rel_byte << 1 | ((v >> n) & 1));
        if (++m->rel_bits == 8) {
            m80_rel_put(m, m->rel_byte);
            m->rel_bits = 0;
        }
    }
}

void m80_rel_bits8(m80_t *m, uint8_t b)
{
    bits(m, b, 8);
}

/* An absolute byte. */
void m80_rel_const(m80_t *m, uint8_t b)
{
    bits(m, b, 9);
}

/* [1BA9] Special item. Codes up to 4 have only a name; 8 and up only a value. */
void m80_rel_item(m80_t *m, int code, uint8_t mode, uint16_t v,
                  const uint8_t *name, size_t len)
{
    bits(m, 4, 3);
    bits(m, (unsigned)code, 4);
    if (code > REL_LINK) {
        if (code == REL_ENDFILE)
            return;
        bits(m, mode & 3, 2);
        bits(m, v & 0xFF, 8);
        bits(m, v >> 8, 8);
        if (code > REL_DEFINE)
            return;
    }
    size_t max = code == REL_LINK || code == REL_REQUEST ? REL_SYM + 1 : REL_SYM;
    if (len > max)
        len = max;
    bits(m, (unsigned)len, 3);
    for (size_t i = 0; i < len; i++)
        bits(m, code == REL_LINK ? name[i] : name[i] & 0x7F, 8);
}

void m80_rel_finish(m80_t *m)
{
    while (m->rel_bits)
        bits(m, 0, 1);
    m80_rel_item(m, REL_ENDFILE, 0, 0, NULL, 0);
    m80_rel_bits8(m, 0);
}

/* [1B83] Values relative to a common block apply to the last one selected. */
void m80_select_common(m80_t *m, uint8_t mode)
{
    if ((mode & 3) != SEG_COMMON || m->val_common == m->rel_common)
        return;
    m->rel_common = m->val_common;
    const m80_sym_t *p = &m->sym[m->rel_common];
    m80_rel_item(m, REL_SELCOM, 0, 0, p->name, p->len);
}

/* ---- Listing prefix ---- */

static void digits(m80_t *m, unsigned v, int bytes)
{
    static const char hex[] = "0123456789ABCDEF";
    int n, shift;
    if (m->sw.octal) {
        n = bytes == 2 ? 6 : 3;
        shift = 3;
    } else {
        n = bytes * 2;
        shift = 4;
    }
    while (n-- > 0)
        m->pfx[m->col++] = (uint8_t)hex[(v >> (n * shift)) & ((1u << shift) - 1)];
}

void m80_put_word(m80_t *m, uint16_t v)
{
    if (m->col >= COL_NUM)
        m80_list_line(m);
    digits(m, v, 2);
}

static uint8_t mode_mark(uint8_t mode)
{
    switch (mode & 3) {
    case SEG_COMMON: return '!';
    case SEG_DATA:   return '"';
    default:         return '\'';
    }
}

/* [1662] */
static void show_byte(m80_t *m, uint8_t b, int operand)
{
    m80_flush_locate(m);
    if (m->col >= COL_INCL - 3)
        m80_list_line(m);
    digits(m, b, 1);
    if (operand && (m->items.flags & 0xA0))
        m->pfx[m->col] = (m->items.flags & 0x80) ? '*' : mode_mark(m->val_mode);
    m->col++;
}

/* ---- Emitting ---- */

void m80_emit(m80_t *m, uint8_t b)
{
    if (m->pass2)
        show_byte(m, b, 0);
    m->loc++;
    if (m->pass2)
        m80_rel_const(m, b);
}

static void link_item(m80_t *m, const uint8_t *text, size_t len)
{
    m80_rel_item(m, REL_LINK, 0, 0, text, len);
}

/* [1711] Pass the saved expression to the linker. */
static void link_expression(m80_t *m)
{
    const uint8_t *p = m->items.item + 1;
    const uint8_t *end = p + m->items.item[0];
    uint8_t t[8];

    while (p < end) {
        uint8_t c = *p++;
        if (!(c & 0x80)) {
            t[0] = 'A';
            t[1] = c;
            link_item(m, t, 2);
            continue;
        }
        uint8_t mode = (c & 0x7F) >> 1;
        if (c & 1) {
            const m80_sym_t *s = &m->sym[p[0] | p[1] << 8];
            size_t n = s->len < REL_SYM ? s->len : REL_SYM;
            p += 2;
            t[0] = 'B';
            memcpy(t + 1, s->name, n);
            link_item(m, t, n + 1);
            continue;
        }
        if (mode == SEG_COMMON) {
            m->val_common = (symref_t)(p[0] | p[1] << 8);
            p += 2;
            m80_select_common(m, mode);
        }
        t[0] = 'C';
        t[1] = mode;
        t[2] = p[0];
        t[3] = p[1];
        p += 2;
        link_item(m, t, 4);
    }
    t[0] = 'A';
    t[1] = m->items.flags & X_EXTEND ? 1 : 2;
    link_item(m, t, 2);
}

/* [16FE] X_EXTEND set means a byte, clear a word. */
static void rel_expression(m80_t *m, uint8_t b)
{
    if (m->items.flags & X_ERROR) {
        m80_err(m, 'E');
    } else if (m->items.flags & 0xA0) {
        link_expression(m);
    } else {
        m80_rel_const(m, b);
        return;
    }
    if (!(m->items.flags & X_EXTEND))
        m80_rel_const(m, 0);
    m80_rel_const(m, 0);
}

void m80_emit_byte(m80_t *m, uint8_t b)
{
    m->items.flags |= X_EXTEND;
    if (m->pass2)
        show_byte(m, b, 1);
    m->loc++;
    if (m->pass2)
        rel_expression(m, b);
}

/* [1893] external + offset */
static void external_offset(m80_t *m, uint16_t v)
{
    uint8_t mode = m->val_mode;
    if (!(mode & 0x80))
        return;
    m->val_mode = m->ext_flags;
    if (!m->ext_plain)
        return;
    m80_select_common(m, mode);
    if ((mode & 3) || v)
        m80_rel_item(m, REL_OFFSET, mode, v, NULL, 0);
    m->ext_plain = 0;
    m->val_mode = m->sym[m->ext_sym].cc2;
}

/* [17D5] */
void m80_emit_word(m80_t *m, uint16_t v)
{
    if (m->pass2)
        m80_put_word(m, v);
    m->loc = (uint16_t)(m->loc + 2);
    if (!m->pass2)
        return;
    if (!(m->items.flags & X_EXTEND))
        external_offset(m, v);

    uint8_t mode = m->val_mode;
    m80_select_common(m, mode);
    if (!(mode & 0x83)) {
        m->col++;
        m80_rel_const(m, (uint8_t)v);
        m80_rel_const(m, (uint8_t)(v >> 8));
        return;
    }
    if (mode & 0x80) {
        /* The word holds the address of the previous reference. */
        m->pfx[m->col] = '*';
        v = m->sym[m->ext_sym].value;
    } else {
        m->pfx[m->col] = mode_mark(mode);
    }
    m->col += 2;
    m80_select_common(m, mode);
    if ((mode & 0x80) && (m->items.flags & X_EXTEND)) {
        m->items.flags &= (uint8_t)~X_EXTEND;
        rel_expression(m, (uint8_t)v);
        return;
    }
    if (mode & 3) {
        bits(m, 4u | (mode & 3), 3);
        m80_rel_bits8(m, (uint8_t)v);
        m80_rel_bits8(m, (uint8_t)(v >> 8));
    } else {
        m80_rel_const(m, (uint8_t)v);
        m80_rel_const(m, (uint8_t)(v >> 8));
    }
    if (mode & 0x80) {
        m80_sym_t *s = &m->sym[m->ext_sym];
        s->cc2 = (uint8_t)((s->cc2 & 0xFC) | m->seg);
        s->value = (uint16_t)(m->loc - 2);
        s->common = m->rel_common;
    }
}
