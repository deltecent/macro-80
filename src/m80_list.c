/* Listing and console output. */
#include "macro80/m80.h"

#include <stdlib.h>
#include <string.h>

static const char heading[] =
    "\tMACRO-80 " M80_VERSION "\t09-Dec-81\tPAGE\t";

/* [1A64] */
static void out(m80_t *m, uint8_t c)
{
    if (m->to_console)
        m80_con(m, c);
    else
        m80_prn(m, c);
}

void m80_newline(m80_t *m)
{
    out(m, CH_CR);
    out(m, CH_LF);
}

void m80_print_str(m80_t *m, const char *s)
{
    while (*s)
        m80_prn(m, (uint8_t)*s++);
}

void m80_print_num(m80_t *m, uint16_t v)
{
    if (v >= 10)
        m80_print_num(m, v / 10);
    out(m, (uint8_t)('0' + v % 10));
}

/* ---- Prefix ---- */

void m80_clear_prefix(m80_t *m)
{
    m->col = COL_CODE;
    memset(m->pfx, ' ', PRN_PREFIX);
}

uint8_t m80_here(m80_t *m, uint16_t *loc)
{
    *loc = m->loc;
    if (!m->phase)
        return m->seg;
    *loc = (uint16_t)(m->loc + m->phase_diff);
    return m->phase_seg;
}

void m80_mark_value(m80_t *m, uint16_t v, uint8_t mode)
{
    if (!m->pass2 || m->pfx[COL_ADDR] != ' ')
        return;
    m->col = COL_ADDR;
    m80_put_word(m, v);
    m->pfx[m->col] = (uint8_t)" '\"!"[mode & 3];
    m->col = COL_CODE;
}

void m80_mark_addr(m80_t *m)
{
    uint16_t loc;
    uint8_t mode = m80_here(m, &loc);
    m80_mark_value(m, loc, mode);
}

/* ---- Pages ---- */

/* [021D] */
void m80_formfeed(m80_t *m)
{
    m->page++;
    m->subpage = 0xFFFF;
    m->page_line = (uint8_t)(m->page_len - 1);
}

/* [1A70] Page FFFF is the symbol table. */
void m80_new_page(m80_t *m)
{
    m->page_line = 4;
    if (m->list_on) {
        m80_prn(m, CH_FF);
        m80_print_str(m, (const char *)m->title);
        m80_print_str(m, heading);
        if (m->page == 0xFFFF)
            m80_prn(m, 'S');
        else
            m80_print_num(m, m->page);
    }
    m->subpage++;
    if (!m->list_on)
        return;
    if (m->subpage) {
        m80_prn(m, '-');
        m80_print_num(m, m->subpage);
    }
    m80_newline(m);
    m80_print_str(m, (const char *)m->subtitle);
    m80_newline(m);
    m80_newline(m);
}

static void count_line(m80_t *m)
{
    if (++m->page_line == m->page_len)
        m80_new_page(m);
}

/* ---- Lines ---- */

void m80_count_error(m80_t *m)
{
    if (m->pfx[COL_ERR] == 'Q')
        m->warnings++;
    else if (m->pfx[COL_ERR] != ' ')
        m->errors++;
}

/* [197E] */
void m80_print_line(m80_t *m)
{
    int error = m->pfx[COL_ERR] != ' ';

    if (m->depth == 1 && !m->join) {
        if (!m->mac_list)
            m->pfx[COL_MAC] = '+';
    } else if (m->depth) {
        m->pfx[COL_MAC] = '+';
        if (!error && !(m->mac_list & 0x80) &&
            (!m->mac_list || m->pfx[COL_ADDR] == ' ' || m->is_equ))
            return;
    }
    if (m->in_include)
        m->pfx[COL_INCL] = 'C';
    if (!m->to_console) {
        if (!m->list_on && !error)
            return;
        count_line(m);
        if (m->sw.cref)
            m80_prn(m, CRF_EOL);
    }

    for (int i = 0; i < PRN_PREFIX; i++)
        out(m, m->pfx[i]);
    if (!m->more_code) {
        int n = 0;
        while (n < 6 && m->lineno[n] >= '0')
            out(m, m->lineno[n++]);
        if (n || m->lineno_flag)
            out(m, CH_TAB);
        for (const uint8_t *p = m->line; *p != CH_CR; p++)
            if (*p != CH_FF)
                out(m, *p);
    }
    m80_newline(m);
}

/* [192B] */
void m80_list_line(m80_t *m)
{
    int error = m->pfx[COL_ERR] != ' ';

    m80_count_error(m);
    if (error || (m->list_on && !(m->no_false && m->list_if && !m->cond)))
        m80_print_line(m);
    if (error && m->prn.dev != 0xFF) {
        m->to_console = 1;
        m80_print_line(m);
        m->to_console = 0;
    }
    m->more_code = 1;
    m80_clear_prefix(m);
    m80_mark_addr(m);
}

/* ---- Symbol table ---- */

typedef struct {
    int left, per_line;
} columns_t;

/* [3BE6] Printing also writes the REL items for externals and publics. */
static void print_symbol(m80_t *m, symref_t s, columns_t *col)
{
    m80_sym_t *p = &m->sym[s];
    uint8_t mode = p->cc2 & 3;

    if (p->cc1 & S1_HIDE)
        return;
    if (p->cc2 & S2_EXT)
        m80_rel_item(m, REL_CHAIN, mode, p->value, p->name, p->len);
    if (!(p->cc2 & S2_MACRO)) {
        m->col = 0;
        m80_put_word(m, p->value);
        for (int i = 0; i < m->col; i++)
            m80_prn(m, m->pfx[i]);
        if (p->cc2 & S2_EXT) {
            m80_prn(m, '*');
        } else if (p->cc2 & S2_COMMON) {
            m80_prn(m, 'C');
        } else {
            if (p->cc2 & S2_PUB) {
                m->val_common = p->common;
                m80_select_common(m, mode);
                if (p->cc2 & S2_KNOWN)
                    m80_rel_item(m, REL_DEFINE, mode, p->value, p->name,
                                 p->len);
                m80_prn(m, 'I');
            }
            m80_prn(m, p->cc2 & S2_KNOWN ? (uint8_t)" '\"!"[mode] : 'U');
        }
        m80_prn(m, CH_TAB);
    }
    for (int i = 0; i < p->len; i++)
        m80_prn(m, p->name[i]);
    int pad = p->len == LAB_LEN ? 1 : LAB_LEN - p->len;
    while (pad--)
        m80_prn(m, ' ');
    if (--col->left == 0) {
        col->left = col->per_line;
        m80_newline(m);
        count_line(m);
    }
    p->cc1 |= S1_HIDE;
}

/* [3B97] */
void m80_print_symbols(m80_t *m, const symref_t *table, uint8_t per_line)
{
    columns_t col = {per_line, per_line};
    symref_t *stack = malloc(m->nsym * sizeof *stack);
    if (!stack)
        longjmp(m->fatal, 2);
    for (int i = 0; i < N_BUCKET; i++) {
        size_t n = 0;
        symref_t s = table[i];
        while (s || n) {
            for (; s; s = m->sym[s].left)
                stack[n++] = s;
            s = stack[--n];
            print_symbol(m, s, &col);
            s = m->sym[s].right;
        }
    }
    free(stack);
    if (col.left != col.per_line)
        m80_newline(m);
}
