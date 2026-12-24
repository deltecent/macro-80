/* Symbol table: one binary tree per leading character. */
#include "macro80/m80.h"

#include <stdlib.h>
#include <string.h>

static int bucket(uint8_t c)
{
    switch (c) {
    case '$': return 0;
    case '.': return 1;
    case '?': return 2;
    case '_': return 3;
    case ' ': return 4;
    default:  return c >= '@' && c <= 'Z' ? c - ';' : 4;
    }
}

int m80_find(m80_t *m, symref_t *table)
{
    symref_t *root = &table[bucket(m->tok[1])];
    symref_t s = *root;

    if (m->tok[0] > LAB_LEN)
        m->tok[0] = LAB_LEN;
    m->slot = root;
    m->slot_parent = 0;
    while (s) {
        const m80_sym_t *p = &m->sym[s];
        int d = p->len > 1
              ? memcmp(m->tok + 2, p->name + 1, (size_t)p->len - 1) : 0;
        if (d == 0 && p->len == m->tok[0]) {
            m->found = s;
            return 1;
        }
        m->slot_parent = s;
        m->slot_right = d >= 0;
        s = m->slot_right ? p->right : p->left;
    }
    return 0;
}

static symref_t add(m80_t *m)
{
    if (m->nsym == m->symcap) {
        size_t cap = m->symcap ? m->symcap * 2 : 512;
        m80_sym_t *p = realloc(m->sym, cap * sizeof *p);
        if (!p)
            longjmp(m->fatal, 2);
        m->sym = p;
        m->symcap = cap;
    }
    if (m->nsym > 0xFFFF)
        longjmp(m->fatal, 2);
    symref_t s = (symref_t)m->nsym++;
    m80_sym_t *p = &m->sym[s];
    memset(p, 0, sizeof *p);
    p->len = m->tok[0] < LAB_LEN ? m->tok[0] : LAB_LEN;
    memcpy(p->name, m->tok + 1, p->len);
    if (!m->slot_parent)
        *m->slot = s;
    else if (m->slot_right)
        m->sym[m->slot_parent].right = s;
    else
        m->sym[m->slot_parent].left = s;
    m->found = s;
    return s;
}

/* Cross-reference marks in a /C listing: 1 reference, 2 definition. */
void m80_cref(m80_t *m, int reference, symref_t s)
{
    if (!m->pass2 || !m->sw.cref || m->no_cref || (m->sym[s].cc1 & S1_HIDE))
        return;
    m80_prn(m, reference ? 1 : 2);
    /* A zero length wraps to 256 in the original; it cannot occur here. */
    for (int i = 1; i <= m->tok[0]; i++)
        m80_prn(m, m->tok[i]);
}

/* A new symbol has no flags yet, but the original tests the flags of the
 * first free entry, which are always clear. */
static symref_t get(m80_t *m, symref_t *table, int reference)
{
    if (m80_find(m, table)) {
        m80_cref(m, reference, m->found);
        return m->found;
    }
    uint8_t len = m->tok[0];
    symref_t s = add(m);
    m->tok[0] = len;
    m80_cref(m, reference, s);
    return s;
}

symref_t m80_define(m80_t *m, int reference)
{
    return get(m, m->symbols, reference);
}

symref_t m80_define_macro(m80_t *m)
{
    return get(m, m->macros, 0);
}

static void multiple(m80_t *m, symref_t s, uint8_t *flags)
{
    m->sym[s].cc2 |= S2_MULT;
    *flags |= S2_MULT;
    m80_err(m, 'M');
}

void m80_set_symbol(m80_t *m, symref_t s, uint8_t flags, uint16_t v)
{
    m80_sym_t *p = &m->sym[s];

    if (p->cc1 & S1_REG) {
        /* Redefining a register name. */
        p->cc1 &= S1_HIDE;
        if (!m->intel)
            m80_err(m, 'Q');
    } else if (p->cc2 & S2_KNOWN) {
        if (p->cc2 & (S2_EXT | S2_MULT | S2_COMMON))
            multiple(m, s, &flags);
        if ((p->cc2 ^ flags) & S2_SEG)
            multiple(m, s, &flags);
        if (p->value != v) {
            if (m->equ_mode || (p->cc1 & S1_DEF))
                multiple(m, s, &flags);
            else
                m80_err(m, 'P');
        }
        if ((flags & S2_SEG) == SEG_COMMON && m->val_common != p->common)
            multiple(m, s, &flags);
        if (m->pfx[COL_ERR] != ' ')
            return;
    }
    p->cc1 |= S1_DEF;
    p->cc2 |= flags;
    p->value = v;
    p->common = m->val_common;
}

/* A register name used as a label becomes an ordinary symbol. */
void m80_unregister(m80_t *m, symref_t s)
{
    m80_sym_t *p = &m->sym[s];
    if ((p->cc1 & 0x7F) >= 0x42) {
        p->cc1 = 0;
        p->cc2 = 0;
        p->value = 0;
    }
}

void m80_load_registers(m80_t *m)
{
    static const struct { const char *name; uint8_t cls, num; } reg[] = {
        {"A", 10, 7}, {"B", 10, 0}, {"C", 10, 1}, {"D", 10, 2},
        {"E", 10, 3}, {"H", 10, 4}, {"L", 10, 5}, {"M", 10, 6},
        {"SP", 12, 6}, {"PSW", 12, 6}, {"I", 10, 8}, {"R", 10, 9},
        {"BC", 12, 0}, {"DE", 12, 2}, {"HL", 12, 4}, {"AF", 12, 6},
        {"IX", 13, 0x44}, {"IY", 13, 0x64},
        {"NZ", 14, 0}, {"Z", 14, 1}, {"NC", 14, 2}, {"P", 14, 6},
        {"PO", 14, 4}, {"PE", 14, 5},
    };
    for (size_t i = 0; i < sizeof reg / sizeof reg[0]; i++) {
        size_t n = strlen(reg[i].name);
        memset(m->tok + 1, ' ', TOK_MAX);
        m->tok[0] = (uint8_t)n;
        memcpy(m->tok + 1, reg[i].name, n);
        symref_t s = m80_define(m, 0);
        m->sym[s].cc1 = (uint8_t)(reg[i].cls << 3);
        m->sym[s].cc2 = S2_KNOWN;
        m->sym[s].value = reg[i].num;
    }
}
