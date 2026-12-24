/* Pseudo-operations, except the macro facility. */
#include "macro80/m80.h"

#include <string.h>

enum { MODE_ABS = 0x20 };

/* ---- Location counters ---- */

static int in_phase(m80_t *m)
{
    if (m->phase)
        m80_err(m, 'P');
    return m->phase;
}

/* [2732] Remember how far the current segment reaches. */
void m80_save_max(m80_t *m)
{
    if (m->seg_change && in_phase(m))
        return;
    uint16_t *max = (m->seg & 3) == SEG_COMMON ? &m->sym[m->common].value
                                               : &m->seg_max[m->seg & 3];
    if (m->loc < *max)
        return;
    *max = m->loc;
    m->need_locate = 0;
}

/* [2768] ASEG writes its location only when code follows. */
void m80_flush_locate(m80_t *m)
{
    if (m->pass2 && m->need_locate)
        m80_rel_item(m, REL_LOCATE, 0, m->seg_max[0], NULL, 0);
    m->need_locate = 0;
}

/* [26B5] */
static void set_location(m80_t *m, uint16_t v)
{
    m->val_common = m->common;
    if (m->pass2)
        m80_select_common(m, m->seg);
    m->loc = v;
    if (!m->need_locate) {
        if (m->pass2)
            m80_rel_item(m, REL_LOCATE, m->seg, v, NULL, 0);
        if (!m->seg_change)
            m80_save_max(m);
    }
    if (m->seg_change) {
        uint8_t ch;
        m->seg_change = 0;
        if (m80_token(m, &ch) == TK_NAME)
            m80_err(m, 'Q');
    }
}

static void org(m80_t *m)
{
    if (in_phase(m))
        return;
    m80_eval(m);
    if (!(m->mode & MODE_ABS)) {
        m80_err(m, 'V');
        return;
    }
    m->need_locate = 0;
    uint8_t mode = m->mode & 3;
    if (mode && (mode != m->seg ||
                 (mode == SEG_COMMON && m->common != m->val_common))) {
        m80_err(m, 'R');
        return;
    }
    set_location(m, m->val);
}

static void segment(m80_t *m, uint8_t seg)
{
    m80_save_max(m);
    m80_mark_addr(m);
    m->seg = seg;
    m->seg_change = 1;
    if (seg == SEG_ABS)
        m->need_locate = 1;
    set_location(m, m->seg_max[seg]);
}

static void common(m80_t *m)
{
    uint8_t ch;
    if (in_phase(m))
        return;
    if (m80_skip(m) != '/') {
        m80_err(m, 'A');
        return;
    }
    if (m80_token(m, &ch) != TK_NAME)
        m->tok[0] = 1;          /* blank common */
    if (ch != '/') {
        m80_err(m, 'A');
        return;
    }
    m->lp++;
    symref_t s = m80_define(m, 0);
    if (m->sym[s].cc2 & (S2_EXT | S2_PUB | S2_MULT)) {
        m80_err(m, 'M');
        return;
    }
    m->sym[s].cc2 |= S2_KNOWN | S2_COMMON;
    m80_save_max(m);
    m->common = s;
    m->seg = SEG_COMMON;
    m->loc = 0;
    set_location(m, 0);
}

static void phase(m80_t *m)
{
    if (in_phase(m))
        return;
    m80_eval(m);
    if (m->pfx[COL_ERR] != ' ')
        return;
    m->phase = 1;
    if (m->mode & 0x80) {
        m80_err(m, 'A');
        return;
    }
    m->phase_seg = m->mode & 3;
    m->phase_diff = (uint16_t)(m->val - m->loc);
}

/* ---- Data ---- */

/* [27A0] Emit a string of two or more characters standing alone between
 * commas. 0 if the operand is an expression, 1 if done, 2 if more follows. */
static int db_string(m80_t *m, uint8_t quote)
{
    uint8_t c, n = 0;

    m80_getc_eol(m);
    c = m80_getc_eol(m);
    uint8_t *start = m->lp - 2;
    if (c == CH_CR) {
        /* Nothing follows the quote, and the original steps back one too many.
         * Before the line it finds an = of its own; at a comma it would never
         * stop, so ours goes on with the quote. */
        if (start < m->line) {
            m->lp = m->line + 1;
            m80_emit(m, 0);
            return 1;
        }
        if (*start == ',') {
            m->lp = start + 1;
            return 0;
        }
    }
    for (;;) {
        if (c == quote && m80_getc(m, NULL) != quote)
            break;
        n++;
        c = m80_getc_eol(m);
        if (c == CH_CR)
            break;
    }
    m->lp--;
    c = m80_skip(m);
    m->lp = start;
    if ((c != ',' && c != ';' && c != quote && c != CH_CR) || n < 2)
        return 0;

    quote = m80_peek(m);
    m80_getc_eol(m);
    while ((c = m80_getc_eol(m)) != CH_CR) {
        if (c == quote) {
            /* After a doubled quote the scan starts again at the second. */
            if (m80_peek(m) == quote) {
                m80_emit(m, quote);
                return 2;
            }
            return m80_getc(m, NULL) == ',' ? 2 : 1;
        }
        m80_emit(m, c);
    }
    return 1;
}

result_t m80_db(m80_t *m)
{
    for (;;) {
        m80_mark_addr(m);
        uint8_t c = m80_skip(m);
        m->lp--;
        if (c == '"' || c == '\'') {
            int r = db_string(m, c);
            if (r == 1)
                return R_CHECK;
            if (r == 2)
                continue;
        }
        uint8_t v = m80_byte_value(m);
        if (m->str_mark & 0x80)
            return R_CHECK;     /* empty string */
        m80_emit_byte(m, v);
        if (m->delim != ',')
            return R_CHECK;
    }
}

static void dc(m80_t *m)
{
    uint8_t c, quote;
    m80_mark_addr(m);
    do {
        uint8_t last = 0;
        quote = m80_skip(m);
        if (quote != '"' && quote != '\'')
            m80_err(m, 'A');
        for (;;) {
            c = m80_getc_eol(m);
            if (c == CH_CR)
                return;
            if (c == quote) {
                c = m80_getc(m, NULL);
                if (c != quote)
                    break;
            }
            if (last)
                m80_emit(m, last);
            last = c;
        }
        if (last & 0x7F)
            m80_emit(m, last | 0x80);
    } while (c == ',');
}

static void ds(m80_t *m)
{
    m80_mark_addr(m);
    m80_const(m);
    m80_flush_locate(m);
    uint16_t n = m->val;
    uint8_t fill = 0;
    if (m->delim == ',') {
        fill = m80_byte_value(m);
    } else if (!m->sw.init_ds) {
        set_location(m, (uint16_t)(m->loc + n));
        return;
    }
    while (n--) {
        m->loc++;
        if (m->pass2)
            m80_rel_const(m, fill);
    }
}

static void dw(m80_t *m)
{
    do {
        m80_mark_addr(m);
        m80_flush_locate(m);
        m80_eval(m);
        m80_emit_word(m, m->val);
    } while (m->delim == ',');
}

/* ---- Conditionals ---- */

static uint8_t saved_else(const m80_t *m)
{
    return m->if_depth < IF_DEPTH ? m->else_save[m->if_depth] : 0;
}

/* [2950] */
void m80_begin_if(m80_t *m, int cond)
{
    if (m->if_depth < IF_DEPTH)
        m->else_save[m->if_depth] = m->else_seen;
    m->else_seen = 0;
    m->if_depth++;
    if (!m->cond)
        return;
    m->cond = cond ? 0xFF : 0;
    if (cond)
        m->if_true++;
    else
        m->list_if = (uint8_t)(m->if_depth - 1 - m->if_true);
}

void m80_end_if(m80_t *m)
{
    uint8_t d = (uint8_t)(m->if_depth - 1);
    if (d & 0x80) {
        m80_err(m, 'C');
        return;
    }
    m->if_depth = d;
    if ((uint8_t)(m->if_true - 1) == d)
        m->if_true = d;
    m->cond = m->if_true >= d;
    m->else_seen = saved_else(m);
    m->lp++;
}

static void else_(m80_t *m)
{
    if (m->else_seen)
        m80_err(m, 'C');
    if (!m->if_depth)
        m80_err(m, 'C');
    uint8_t d = (uint8_t)(m->if_depth - m->if_true);
    if (d == 0) {
        m->if_true--;
        m->cond = 0;
        m->else_seen = 1;
    } else if (d == 1) {
        /* The original forgets that this ELSE was seen. */
        m->if_true++;
        m->cond = 0xFF;
        m->else_seen = 0;
    }
    m->lp++;
}

/* [29D8] Treat as false and ignore the rest of the line. */
static void false_if(m80_t *m)
{
    static uint8_t empty[] = {CH_CR, CH_LF, 0};
    m->lp = empty + 1;
    m80_begin_if(m, 0);
}

static void if_value(m80_t *m, int want)
{
    if (!m->cond) {
        false_if(m);
        return;
    }
    m80_const(m);
    m80_begin_if(m, (m->val != 0) == want);
}

static void if_pass(m80_t *m, int pass)
{
    m->lp++;
    m80_begin_if(m, (m->pass2 != 0) == (pass == 2));
}

static void if_defined(m80_t *m, int want)
{
    uint8_t ch;
    if (!m->cond) {
        false_if(m);
        return;
    }
    m80_token(m, &ch);
    int def = m80_find(m, m->symbols) &&
              (m->sym[m->found].cc2 & (S2_EXT | S2_KNOWN));
    /* No name counts as defined: the original tests its zero length. */
    def = def || !m->tok[0] || m80_macro_lookup(m);
    m80_begin_if(m, def == want);
}

/* [2A32] Text between < and the last > before a comma or the end of the
 * line. 0 if the line has an error. */
static int bracketed(m80_t *m, const uint8_t **text, uint8_t *len,
                     uint8_t **end)
{
    uint8_t *p, *close = NULL;

    if (m80_skip(m) != '<')
        m80_err(m, 'A');
    while (m80_peek(m) == 0) {
        m80_getc(m, NULL);
        if (m80_peek(m) != '&')
            break;
        m80_getc(m, NULL);
    }
    p = m->lp;
    for (;; p++) {
        if (*p == '>')
            close = p;
        if (*p == ',' && close)
            break;
        if (*p == CH_CR) {
            p++;
            break;
        }
    }
    if (!close)
        m80_err(m, 'A');
    *text = m->lp;
    *len = (uint8_t)(close ? close - m->lp : 0);
    *end = p;
    return m->pfx[COL_ERR] == ' ';
}

static void if_blank(m80_t *m, int want)
{
    const uint8_t *t;
    uint8_t n, *end;
    if (!bracketed(m, &t, &n, &end)) {
        false_if(m);
        return;
    }
    m->lp = end;
    m80_begin_if(m, (n == 0) == want);
}

static void if_same(m80_t *m, int want)
{
    const uint8_t *a, *b;
    uint8_t na, nb, *end;

    if (!bracketed(m, &a, &na, &end)) {
        false_if(m);
        return;
    }
    if (*end != ',') {
        m80_err(m, 'O');
        false_if(m);
        return;
    }
    m->lp = end + 1;
    if (!bracketed(m, &b, &nb, &end)) {
        false_if(m);
        return;
    }
    m->lp = end;
    int same = na == nb;
    /* Two empty arguments are compared as if 256 long, so they differ. */
    if (same)
        do
            same = *a++ == *b++;
        while (same && --na);
    m80_begin_if(m, same == want);
}

/* ---- Symbols ---- */

static void public_(m80_t *m)
{
    uint8_t ch;
    do {
        if (m80_token(m, &ch) != TK_NAME) {
            /* The original enters a symbol with no name here, which damages
             * its symbol table. */
            m80_err(m, 'A');
            continue;
        }
        symref_t s = m80_define(m, 1);
        m80_unregister(m, s);
        m80_sym_t *p = &m->sym[s];
        p->cc2 |= S2_PUB;
        if (!(p->cc2 & S2_KNOWN))
            m80_err(m, 'U');
        if (p->cc2 & S2_EXT) {
            m80_err(m, 'M');
            p->cc2 |= S2_MULT;
        }
    } while (ch == ',');
}

static void extrn(m80_t *m, uint8_t cc1)
{
    uint8_t ch;
    do {
        if (m80_token(m, &ch) != TK_NAME) {
            m80_err(m, 'A');
            continue;
        }
        symref_t s = m80_define(m, 0);
        m80_unregister(m, s);
        m80_sym_t *p = &m->sym[s];
        p->cc1 |= cc1;
        if (p->cc2 & (S2_PUB | S2_KNOWN | S2_COMMON)) {
            p->cc2 = (p->cc2 & (S2_PUB | S2_KNOWN | S2_COMMON)) | S2_MULT;
            m80_err(m, 'M');
        } else {
            p->cc2 = (p->cc2 & S2_SEG) | S2_EXT;
        }
    } while (ch == ',');
}

static void byte_ext(m80_t *m)
{
    uint8_t ch;
    m80_token(m, &ch);
    const m80_op_t *op = m80_lookup_op(m);
    if (!op || !op->pseudo || (op->val != 0x0F && op->val != 0x10))
        m80_err(m, 'O');
    extrn(m, S2_COMMON);
}

result_t m80_equ(m80_t *m, symref_t s)
{
    m->cur_label = s;
    m80_value(m);
    m->is_equ = m->pfx[COL_ERR];
    if (m->is_equ == 'U')
        return R_CHECK;
    if (m->mode & 0x80) {
        m80_err(m, 'E');
        return R_CHECK;
    }
    m->equ_mode = m->mode | S2_KNOWN;
    m80_set_symbol(m, s, m->equ_mode, m->val);
    m80_mark_value(m, m->val, m->mode);
    return R_CHECK;
}

result_t m80_set(m80_t *m, symref_t s)
{
    m->cur_label = s;
    m->sym[s].cc1 |= S1_DEF;
    m->is_equ = 1;
    m80_value(m);
    if (m->mode & 0x80) {
        m80_err(m, 'E');
        return R_CHECK;
    }
    m80_unregister(m, s);
    m80_sym_t *p = &m->sym[s];
    if (p->cc2 & (S2_EXT | S2_MULT | S2_COMMON)) {
        m80_err(m, 'M');
        return R_CHECK;
    }
    p->cc2 = (uint8_t)((p->cc2 & S2_PUB) | m->mode | S2_KNOWN);
    p->value = m->val;
    p->common = m->val_common;
    m80_mark_value(m, m->val, m->mode);
    return R_CHECK;
}

/* ---- Titles and listing control ---- */

/* [2AC5] Leaves the scan one character past the terminator. */
static void heading_text(m80_t *m, uint8_t *dst, int max, uint8_t end)
{
    m80_skip(m);
    uint8_t c, *p = m->lp - 1;
    while ((c = *p++) != CH_CR && c != end)
        if (max > 0) {
            *dst++ = c;
            max--;
        }
    *dst = 0;
    m->lp = p + 1;
}

static void quoted_subtitle(m80_t *m)
{
    if (m80_skip(m) != '(' || m80_getc_eol(m) != '\'') {
        m80_err(m, 'A');
        return;
    }
    heading_text(m, m->subtitle, 59, '\'');
    m->lp--;
    if (m80_getc_eol(m) != ')')
        m80_err(m, 'A');
    m->lp++;
}

static void name(m80_t *m)
{
    uint8_t ch;
    if (m80_skip(m) != '(' || m80_getc_eol(m) != '\'' ||
        m80_token(m, &ch) != TK_NAME || ch != '\'' || m80_getc_eol(m) != ')') {
        m80_err(m, 'A');
        return;
    }
    m->lp++;
    if (m->pass2)
        return;
    if (m->modname[0]) {
        m80_err(m, 'M');
        return;
    }
    size_t n = m->tok[0] < REL_SYM ? m->tok[0] : REL_SYM;
    memcpy(m->modname, m->tok + 1, n);
    m->modname[n] = 0;
}

static void xcref(m80_t *m)
{
    uint8_t ch;
    if (m80_token(m, &ch) != TK_NAME) {
        m->no_cref = 1;
        return;
    }
    for (;;) {
        if (m80_macro_lookup(m) || m80_find(m, m->symbols))
            m->sym[m->found].cc1 |= S1_HIDE;
        if (ch != ',')
            return;
        if (m80_token(m, &ch) != TK_NAME) {
            m80_err(m, 'O');
            return;
        }
    }
}

static void radix(m80_t *m)
{
    m->radix_decimal = 1;
    m80_const(m);
    m->radix_decimal = 0;
    if (m->val > 0xFF) {
        m80_err(m, 'A');
        return;
    }
    if (m->pfx[COL_ERR] != ' ')
        return;
    uint8_t r = (uint8_t)m->val;
    if (r == 0 || r > 0x80)
        return;                 /* silently ignored */
    if (r == 1 || r > 16) {
        m80_err(m, 'A');
        return;
    }
    m->radix = r;
    m80_mark_value(m, r, 0);
}

static void page(m80_t *m)
{
    m80_const(m);
    if (m->val > 0xFF) {
        m80_err(m, 'A');
        return;
    }
    if (!m->pass2)
        return;
    if (m->val) {
        if (m->val < 10)
            m80_err(m, 'A');
        if (m->pfx[COL_ERR] == ' ')
            m->page_len = (uint8_t)m->val;
    }
    m80_list_line(m);
    m80_clear_prefix(m);
    m80_new_page(m);
}

static void request(m80_t *m)
{
    uint8_t ch;
    do {
        if (m80_token(m, &ch) != TK_NAME) {
            m80_err(m, 'A');
            return;
        }
        if (m->tok[0] >= 8) {
            m80_err(m, 'Q');
            m->tok[0] = 7;
        }
        if (m->pass2)
            m80_rel_item(m, REL_REQUEST, 0, 0, m->tok + 1, m->tok[0]);
    } while (ch == ',');
}

static void include(m80_t *m)
{
    if (m->in_include) {
        m80_err(m, 'O');
        return;
    }
    m80_skip(m);
    if (!m80_include(m, m->lp - 1)) {
        m80_err(m, 'V');
        return;
    }
    m->in_include = 0xFF;
    while (*m->lp++ > ' ')
        ;
}

static void printx(m80_t *m)
{
    uint8_t end = m80_skip(m), c;
    if (end == CH_CR) {
        m80_err(m, 'A');
        return;
    }
    m80_con(m, end);
    do {
        c = m80_getc_eol(m);
        if (c == CH_CR)
            break;
        m80_con(m, c);
    } while (c != end);
    m80_con_str(m, "\r\n");
    if (m->pfx[COL_ERR] == ' ')
        m->lp++;
}

/* Codes from the table at 0A06. */
result_t m80_pseudo(m80_t *m, uint8_t code)
{
    switch (code) {
    case 0x00: segment(m, SEG_ABS); break;
    case 0x01: common(m); break;
    case 0x02: segment(m, SEG_CODE); break;
    case 0x03: return m80_db(m);
    case 0x04: dc(m); break;
    case 0x05: ds(m); break;
    case 0x06: segment(m, SEG_DATA); break;
    case 0x07: dw(m); break;
    case 0x08: else_(m); break;
    case 0x09: return R_END;
    case 0x0A: m80_end_if(m); break;
    case 0x0C: public_(m); break;
    case 0x0E: return m80_exitm(m);
    case 0x0F:
    case 0x10: extrn(m, 0); break;
    case 0x11:
    case 0x14: if_value(m, 1); break;
    case 0x12:
    case 0x13: if_value(m, 0); break;
    case 0x15: if_pass(m, 1); break;
    case 0x16: if_pass(m, 2); break;
    case 0x17: if_defined(m, 1); break;
    case 0x18: if_defined(m, 0); break;
    case 0x19: return m80_irp(m, 1);
    case 0x1A: return m80_irp(m, 0);
    case 0x0B:
    case 0x1B: return m80_local(m);
    case 0x1D: name(m); break;
    case 0x1E: org(m); break;
    case 0x1F: page(m); break;
    case 0x20: public_(m); break;
    case 0x21: return m80_rept(m);
    case 0x23: heading_text(m, m->subtitle, 59, 0); break;
    case 0x24: heading_text(m, m->title, 79, 0); break;
    case 0x25: return m80_comment(m);
    case 0x26: m->no_cref = 0; m->lp++; break;
    case 0x27:
        if (!m->phase)
            m80_err(m, 'Q');
        m->phase = 0;
        m->lp++;
        break;
    case 0x28: m->mac_list = 0xFF; m->lp++; break;
    case 0x29: m->list_on = 1; m->lp++; break;
    case 0x2B: phase(m); break;
    case 0x2C: printx(m); break;
    case 0x2D: radix(m); break;
    case 0x2E: m->mac_list = 0; m->lp++; break;
    case 0x2F: m->mac_list = 1; m->lp++; break;
    case 0x30: xcref(m); break;
    case 0x31: m->list_on = 0; m->lp++; break;
    case 0x32: if_blank(m, 1); break;
    case 0x33: if_blank(m, 0); break;
    case 0x34: quoted_subtitle(m); break;
    case 0x35: request(m); break;
    case 0x36: m->intel = 1; m->lp++; break;
    case 0x37: m->intel = 0; m->lp++; break;
    case 0x38: include(m); break;
    case 0x39: if_same(m, 0); break;
    case 0x3A: if_same(m, 1); break;
    case 0x3B: m->no_false = 0; m->lp++; break;
    case 0x3C: m->no_false = 0xFF; m->lp++; break;
    case 0x3D:
        if (m->pass2) {
            m->sw.no_false = m->sw.no_false ? 0 : 0xFF;
            m->no_false = (uint8_t)m->sw.no_false;
        }
        m->lp++;
        break;
    case 0x3E: byte_ext(m); break;
    default:                    /* EQU SET MACRO without a name, .PASS2 */
        m80_err(m, 'O');
        break;
    }
    return R_CHECK;
}
