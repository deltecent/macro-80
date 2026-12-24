/* Passes, the statement loop and the end of a pass. */
#include "macro80/m80.h"

#include <stdlib.h>
#include <string.h>

enum { OP_EQU = 0x0D, OP_MACRO = 0x1C, OP_SET = 0x22, PAGE_LINES = 59 };

void m80_init(m80_t *m)
{
    static const char junk[] = ">\x6By2W?";

    memset(m, 0, sizeof *m);
    m->symcap = 512;
    m->sym = calloc(m->symcap, sizeof *m->sym);
    if (!m->sym)
        abort();
    m->nsym = SYM_FIRST;
    m->sym[SYM_JUNK].len = REL_SYM;
    memcpy(m->sym[SYM_JUNK].name, junk, REL_SYM);
}

void m80_free(m80_t *m)
{
    m80_free_bodies(m);
    free(m->sym);
    free(m->frame);
    free(m->argmem);
    free(m->in.data);
    free(m->inc.data);
    free(m->obj.path);
    free(m->prn.path);
    free(m->src.path);
}

/* ---- Reading source lines ---- */

static int file_char(m80_t *m, uint8_t *c)
{
    if (m->in_include) {
        if (m80_include_read(m, c))
            return 1;
        m->in_include = 0;
    }
    return m80_read(m, c);
}

/* [0236] 0 at the end of the source. A line longer than the buffer loses its
 * tail. Leading characters with the high bit set are an editor's line number. */
static int file_line(m80_t *m)
{
    uint8_t c, *p = m->line;
    size_t digits = 0, room = SRC_LEN + 1;

    m->not_macro = 1;
    m->no_local = 1;
    for (;;) {
        if (!file_char(m, &c))
            return 0;
        if (c & 0x80) {
            c &= 0x7F;
            if (c == CH_FF)
                m80_formfeed(m);
            else if (c >= '0' && digits < sizeof m->lineno)
                m->lineno[digits++] = c;
        } else if (c == CH_FF) {
            m80_formfeed(m);
        } else if (c != CH_LF) {
            break;
        }
    }
    for (;;) {
        if (c != CH_LF) {
            if (room) {
                *p++ = c;
                room--;
            }
            if (c == CH_CR)
                break;
        }
        if (!file_char(m, &c))
            return 0;
        c &= 0x7F;
    }
    *p = CH_CR;                 /* a second one: see TITLE */
    if (m->lineno[0])
        m->lineno_flag = (uint8_t)(m->lineno[0] - 1);
    return 1;
}

/* ---- Statements ---- */

/* [040D] A line that starts with no known word is data. */
static result_t implied_db(m80_t *m, uint8_t ch)
{
    uint8_t c;
    if (ch == ';' || ch == CH_CR)
        return R_CHECK;
    m->lp = m->line;
    if (m->cur_label)
        m80_token(m, &c);
    return m->cond ? m80_db(m) : R_DONE;
}

/* The token $ alone starts a control such as $TITLE; put it back. */
static void dollar_word(m80_t *m)
{
    uint8_t ch;
    m80_token(m, &ch);
    if (m->tok[0] < TOK_MAX)
        m->tok[0]++;
    memmove(m->tok + 2, m->tok + 1, TOK_MAX - 1);
    m->tok[1] = '$';
}

static void label(m80_t *m)
{
    uint16_t loc;
    m80_mark_addr(m);
    symref_t s = m80_define(m, 0);
    m80_unregister(m, s);
    m->cur_label = s;
    uint8_t flags = m80_here(m, &loc) | S2_KNOWN;
    if (m80_peek(m) == ':') {
        flags |= S2_PUB;
        m80_getc(m, NULL);
    }
    m80_set_symbol(m, s, flags, loc);
}

/* [02CC] */
result_t m80_statement(m80_t *m)
{
    uint8_t ch;
    const m80_op_t *op;

    m->cur_label = 0;
    m->equ_mode = 0;
    m->join = 0xFF;
    m->val_common = m->common;
    if (m->line[0] == '*')
        m->line[0] = '$';
    m->star = (uint8_t)(m->line[0] - '$');
    m->lp = m->line;

    if (m80_token(m, &ch) != TK_NAME)
        return implied_db(m, ch);
    if (ch == ':') {
        if (m->cond)
            label(m);
        if (m80_token(m, &ch) != TK_NAME)
            return implied_db(m, ch);
    } else {
        if (!m->star && m->tok[0] == 1)
            dollar_word(m);
        if (m->lp[-1] != CH_CR) {
            /* name EQU, name SET, name MACRO */
            uint8_t *lp = m->lp;
            m80_swap_tokens(m);
            m80_token(m, &ch);
            op = m80_lookup_op(m);
            if (op && op->pseudo && (op->val == OP_SET || op->val == OP_EQU ||
                                     op->val == OP_MACRO)) {
                m->lp--;
                if (!m->cond)
                    return R_DONE;
                m80_swap_tokens(m);
                if (op->val == OP_MACRO)
                    return m80_macro(m);
                symref_t s = m80_define(m, 0);
                m80_unregister(m, s);
                return op->val == OP_EQU ? m80_equ(m, s) : m80_set(m, s);
            }
            m->lp = lp;
            m80_swap_tokens(m);
        }
    }

    m->lp--;
    if (m->cond && m80_macro_lookup(m))
        return m80_call(m, m->found);
    op = m80_lookup_op(m);
    if (!op)
        return implied_db(m, 1);
    if (!m->cond && !(op->pseudo && (op->idx & (PF_COND | PF_ENDC))))
        return R_DONE;
    if (op->pseudo)
        return m80_pseudo(m, op->val);
    m80_mark_addr(m);
    m80_insn(m, op->idx, op->val);
    return R_CHECK;
}

/* [0452] */
static void finish_line(m80_t *m, result_t r)
{
    if (r == R_SKIP)
        return;
    if (r == R_CHECK) {
        uint8_t c;
        m->lp--;
        do
            c = m80_skip(m);
        while (c == 0);
        if (c != CH_CR && c != ';')
            m80_err(m, 'Q');
    }
    if (m->pass2) {
        m80_list_line(m);
        return;
    }
    /* Pass 1 reports only the errors that pass 2 might not see. */
    switch (m->pfx[COL_ERR]) {
    case 'V': case 'M': case 'D': case 'X':
        m->to_console = 1;
        m80_count_error(m);
        m80_print_line(m);
        break;
    default:
        break;
    }
}

/* ---- Passes ---- */

static void both(m80_t *m, const char *s)
{
    m80_print_str(m, s);
    if (m->prn.dev != 0xFF)
        m80_con_str(m, s);
}

static void both_num(m80_t *m, uint16_t v)
{
    m80_print_num(m, v);
    if (m->prn.dev != 0xFF) {
        m->to_console = 1;
        m80_print_num(m, v);
        m->to_console = 0;
    }
}

static void end_message(m80_t *m)
{
    m80_newline(m);
    m80_newline(m);
    if (m->prn.dev != 0xFF)
        m80_con_str(m, "\r\n");
}

static void begin_pass(m80_t *m)
{
    m->exitm = 0;
    m->subtitle[0] = 0;
    m->no_cref = 0;
    m->if_depth = m->if_true = m->else_seen = 0;
    m->need_locate = 0;
    m->depth = 0;
    m->phase = 0;
    m->loc = 0;
    memset(m->seg_max, 0, sizeof m->seg_max);
    m->common = 0;
    m->cond = 1;
    m->mac_list = 1;
    m->list_on = 1;
    m->seg = SEG_CODE;
    m->radix = 10;
    m->intel = m->sw.intel != 0;
    m->no_false = (uint8_t)m->sw.no_false;
    m->page_line = PAGE_LINES;
    m->page_len = PAGE_LINES + 1;
    m->page = 1;
    m->subpage = 0xFFFF;
    m->local_next = 0;
    m->nframe = 1;
    m->frame[0].reader = RD_FILE;
    m->frame[0].processor = PR_STATEMENT;
}

/* [2DE2] The module is named by NAME, the title or the source file. */
static void module_name(m80_t *m)
{
    const uint8_t *p = m->modname;
    size_t n;
    if (!*p)
        p = m->title;
    if (!*p)
        p = (const uint8_t *)m->src.name;
    for (n = 0; n < REL_SYM; n++) {
        uint8_t c = p[n];
        if (c == ' ' || c == CH_TAB || c == 0 || c == CH_CR)
            break;
        m->modname[n] = c;
    }
    m80_rel_item(m, REL_NAME, 0, 0, m->modname, n);
}

static void end_pass1(m80_t *m)
{
    module_name(m);
    m80_save_max(m);
    for (size_t i = SYM_FIRST; i < m->nsym; i++) {
        m80_sym_t *p = &m->sym[i];
        p->cc1 &= (uint8_t)~S1_DEF;
        if (p->cc2 & S2_PUB)
            m80_rel_item(m, REL_ENTRY, m->seg, 0, p->name, p->len);
        else if (p->cc2 & S2_COMMON)
            m80_rel_item(m, REL_COMSIZE, 0, p->value, p->name, p->len);
    }
    m80_rel_item(m, REL_DATASIZE, 0, m->seg_max[SEG_DATA], NULL, 0);
    if (m->seg_max[SEG_CODE])
        m80_rel_item(m, REL_PROGSIZE, 1, m->seg_max[SEG_CODE], NULL, 0);
}

/* [2E5A] */
static void end_pass2(m80_t *m, int no_end)
{
    uint16_t start = 0;
    uint8_t mode = 0;

    if (!no_end) {
        m80_eval(m);
        start = m->val;
        mode = m->mode;
    }
    m80_list_line(m);
    m->page = 0xFFFF;
    m->subpage = 0xFFFF;
    m->list_on = 0xFF;
    m80_new_page(m);
    m80_print_str(m, "Macros:\r\n");
    m->page_line += 2;
    m80_print_symbols(m, m->macros, 5);
    m80_newline(m);
    if (m->page_line >= PAGE_LINES - 3)
        m80_new_page(m);
    m->page_line += 2;
    m80_print_str(m, "Symbols:\r\n");
    m80_print_symbols(m, m->symbols, 3);
    m80_newline(m);
    end_message(m);
    if (m->errors)
        both_num(m, m->errors);
    else
        both(m, "No");
    both(m, " Fatal error(s)");
    if (m->warnings) {
        both(m, ",");
        both_num(m, m->warnings);
        both(m, " Warning(s)");
    }
    end_message(m);
    m80_select_common(m, mode);
    m80_rel_item(m, REL_ENDMOD, mode, start, NULL, 0);
    m80_rel_finish(m);
    if (m->sw.cref)
        m80_prn(m, CRF_EOF);
}

static void end_pass(m80_t *m, int no_end)
{
    if (m->depth) {
        both(m, "Unterminated ");
        both(m, "REPT/IRP/IRPC/MACRO");
        m->warnings++;
        end_message(m);
    }
    if (m->if_depth) {
        both(m, "Unterminated ");
        both(m, "Conditional");
        m->warnings++;
        end_message(m);
    }
    if (m->pass2)
        end_pass2(m, no_end);
    else
        end_pass1(m);
}

static void run_pass(m80_t *m)
{
    begin_pass(m);
    for (;;) {
        m->to_console = 0;
        m->is_equ = 0;
        m->more_code = 0;
        m->lineno[0] = 0;
        m->join = 0;
        m->list_if = 1;
        m80_clear_prefix(m);
        int expanded = 0;
        while (m->frame[m->nframe - 1].reader != RD_FILE && !expanded)
            expanded = m80_expand_line(m);
        if (!expanded && !file_line(m)) {
            m80_con_str(m, "%No END statement\r\n");
            m->line[0] = CH_CR;
            end_pass(m, 1);
            return;
        }
        m->lp = m->line;
        for (int i = 0; i < SRC_LEN + 2 && m->line[i] != CH_CR; i++)
            if (m->line[i] == CH_FF)
                m80_formfeed(m);
        result_t r = m80_process(m);
        if (r == R_END) {
            end_pass(m, 0);
            return;
        }
        finish_line(m, r);
    }
}

/* Assemble m->src. Returns 0, 1 for errors in the source, 2 if it failed. */
int m80_assemble(m80_t *m)
{
    int rc = setjmp(m->fatal);
    if (rc) {
        m80_abandon_files(m);
        return rc;
    }
    if (!m->frame) {
        m->capframe = 16;
        m->frame = calloc(m->capframe, sizeof *m->frame);
        if (!m->frame)
            longjmp(m->fatal, 2);
    }
    m80_open_files(m);
    m80_load_registers(m);
    m->pass2 = 0;
    run_pass(m);
    m80_rewind(m);
    m->pass2 = 1;
    run_pass(m);
    m80_close_files(m);
    return m->errors ? 1 : 0;
}
