/* Macros and repeat blocks.
 *
 * Argument lists live in m80_t.argmem and grow downward, as in the original:
 * some of its quirks come from walking off one list into the next. */
#include "macro80/m80.h"

#include <stdlib.h>
#include <string.h>

enum { OP_ELSE = 0x08, OP_LOCAL = 0x1B };

int m80_macro_lookup(m80_t *m)
{
    uint8_t len = m->tok[0];
    if (m80_find(m, m->macros))
        return 1;
    m->tok[0] = len;
    return 0;
}

enum {
    ARG_TOP = 0xFFFF,           /* highest byte of argmem */
    ARG_LOW = 0x0400,           /* lowest usable, with room for one line */
    LOCAL_CODE = 0xC0,          /* first code of a LOCAL symbol */
    MAC_TEXT = 2                /* macro text follows two counts */
};

/* Stack use of the original, in bytes. */
enum { STACK_BASE = 4, STACK_CALL = 4, STACK_SPARE = 30 };

/* ---- Argument memory ---- */

static uint8_t arg(const m80_t *m, int p)
{
    return m->argmem[p & ARG_TOP];
}

/* Store a byte and return the next place, one lower. */
static int arg_put(m80_t *m, int p, uint8_t c)
{
    m->argmem[p & ARG_TOP] = c;
    return p - 1;
}

/* [302E] */
static void arg_keep(m80_t *m, int p)
{
    if (p < ARG_LOW) {
        m80_con_str(m, "?Symbol table full\r\n");
        longjmp(m->fatal, 2);
    }
    m->argptr = p;
}

/* [2FFE] Enter a macro level and return the free argument memory. The size
 * of the original's stack limits the nesting; pushed counts what the caller
 * has on it. */
static int enter(m80_t *m, int pushed)
{
    int used = STACK_BASE + STACK_CALL + STACK_SPARE + pushed;
    for (size_t i = 1; i < m->nframe; i++)
        used += m->frame[i].reader == RD_IRP ? 12 : 10;
    if (used >= 256 * (m->sw.pages + 2)) {
        m80_con_str(m, "?Stack overflow, try more P switches\r\n");
        longjmp(m->fatal, 2);
    }
    if (!m->argmem) {
        m->argmem = calloc(ARG_TOP + 1, 1);
        if (!m->argmem)
            longjmp(m->fatal, 2);
    }
    if (!m->depth)
        m->argptr = ARG_TOP;
    m->depth++;
    m->join = 0;
    m->def_level = 0;
    arg_keep(m, m->argptr);
    return m->argptr;
}

/* [308A] */
static void leave(m80_t *m, int p)
{
    m->argptr = p;
    m->depth--;
}

/* ---- Stored text ---- */

static void reserve(m80_t *m, m80_body_t *b, size_t n)
{
    if (n <= b->cap)
        return;
    size_t cap = b->cap ? b->cap * 2 : 256;
    uint8_t *p = realloc(b->data, cap);
    if (!p)
        longjmp(m->fatal, 2);
    memset(p + b->cap, 0, cap - b->cap);
    b->data = p;
    b->cap = cap;
}

static void new_body(m80_t *m)
{
    m80_body_t *b = calloc(1, sizeof *b);
    if (!b)
        longjmp(m->fatal, 2);
    b->next = m->bodies;
    m->bodies = b;
    m->def = b;
    reserve(m, b, 1);
}

/* [3A3B] */
static void put(m80_t *m, uint8_t c)
{
    reserve(m, m->def, m->def->len + 1);
    m->def->data[m->def->len++] = c;
}

/* [3AC6] Take back the last byte. When a body starts with a ;; comment, the
 * original goes on to unused memory and stores a comment of random bytes,
 * which only .LALL shows. Here such a line is not stored. */
static uint8_t take_back(m80_t *m)
{
    return m->def->len ? m->def->data[--m->def->len] : 0;
}

static uint8_t text_at(const m80_body_t *b, size_t pos)
{
    return b && pos < b->cap ? b->data[pos] : 0;
}

/* ---- Storing a definition ---- */

/* [30D1] */
static uint8_t keep(m80_t *m, uint8_t c)
{
    put(m, c);
    if (!(c & 0x80))
        m->skip_amp = 0;
    return c;
}

/* [30C3] The & after a parameter in a string is dropped. */
static uint8_t keep_delim(m80_t *m, uint8_t c)
{
    if (c == '&' && m->skip_amp) {
        m->skip_amp = 0;
        return c;
    }
    return keep(m, c);
}

static int same_name(const m80_t *m, int p)
{
    if (arg(m, p) != m->tok[0])
        return 0;
    for (int i = 1; i <= m->tok[0]; i++)
        if (arg(m, p - i) != m->tok[i])
            return 0;
    return 1;
}

/* Search one list of names. The step to the next name stops at any byte below
 * 7, so it misses names of 7 characters or more. */
static int find_name(const m80_t *m, int p, uint8_t *code)
{
    while (arg(m, p)) {
        if (same_name(m, p))
            return 1;
        do
            p--;
        while (arg(m, p) >= 7);
        ++*code;
    }
    return 0;
}

/* [30DD] Is the token a parameter or a LOCAL symbol? */
static int parameter(const m80_t *m, uint8_t *code)
{
    *code = 0;
    if (find_name(m, m->params, code)) {
        *code |= 0x80;
        return 1;
    }
    *code = LOCAL_CODE;
    return !m->not_macro && find_name(m, m->locals, code);
}

/* [313E] Store one token and the character after it, which is returned. An &
 * after a token is left for the next call. quote is changed as the original
 * does after a parameter. */
static uint8_t keep_token(m80_t *m, uint8_t *quote)
{
    uint8_t c, ch, code, *start = m->lp;
    tk_t t = m80_token(m, &ch);

    if (parameter(m, &code)) {
        for (; *start == ' ' || *start == CH_TAB; start++)
            keep(m, *start);
        keep(m, code);
        *quote = ch;
    } else {
        int is_sym, neg;
        m->lp = start;
        while ((c = m80_getc(m, NULL)) == ' ' || c == CH_TAB)
            keep(m, c);
        m->lp--;
        c = m80_symc(m, &is_sym, &neg);
        if (is_sym)
            do {
                keep(m, c);
                c = m80_symc(m, &is_sym, &neg);
            } while (!neg);
    }
    if (t == TK_NAME && ch == '&') {
        m->lp--;
        return ch;
    }
    return keep_delim(m, ch);
}

/* [3095] In a string only &name is replaced. */
static uint8_t keep_quoted(m80_t *m, uint8_t *quote)
{
    uint8_t ch, code, c = m80_getc(m, NULL);
    if (c != '&' || *m->lp == ' ' || *m->lp == CH_TAB)
        return keep(m, c);
    uint8_t *start = m->lp;
    m80_token(m, &ch);
    m->lp = start;
    if (!parameter(m, &code))
        return keep(m, c);
    m->skip_amp = '&';
    return keep_token(m, quote);
}

/* [33F0] Store up to the operation and leave its name in the token. */
static uint8_t keep_first(m80_t *m)
{
    uint8_t c, quote = 0;
    do
        c = keep_token(m, &quote);
    while (c == '&');
    if (c == ':')
        return keep_token(m, &quote);
    if (c > ' ' || c == CH_CR)
        return c;
    if (!m80_macro_lookup(m) && m80_lookup_op(m))
        return c;
    return keep_token(m, &quote);
}

/* [31C7] A comment that starts with ;; is not stored, nor are the blanks
 * before it. */
static void drop_comment(m80_t *m)
{
    uint8_t c;
    take_back(m);
    do
        c = take_back(m);
    while (c == ' ' || c == CH_TAB);
    if (!c && !m->def->len)
        return;
    m->def->len++;
    if (c != 0 && c != CH_CR)
        keep(m, CH_CR);
}

/* [3687] Store the rest of the line after c. */
static void keep_rest(m80_t *m, uint8_t c)
{
    while (c != CH_CR) {
        if (c == ';') {
            c = m80_getc(m, NULL);
            if (c == ';') {
                drop_comment(m);
                return;
            }
            while (keep(m, c) != CH_CR)
                c = m80_getc(m, NULL);
            return;
        }
        uint8_t quote = c;
        if (c == '\'' || c == '"')
            do {
                c = keep_quoted(m, &quote);
                if (c == CH_CR)
                    return;
            } while (c != quote);
        c = keep_token(m, &quote);
    }
}

typedef enum { L_TEXT, L_END, L_LOCAL } line_t;

/* [3048] Classify a line of a definition by its operation. */
static line_t classify(m80_t *m)
{
    const m80_op_t *op = m80_lookup_op(m);
    if (!op || !op->pseudo)
        return L_TEXT;
    if (op->idx & PF_MACRO)
        m->def_level++;
    else if (op->val == OP_LOCAL && !m->def_level && !m->no_local)
        return L_LOCAL;
    if (!(op->idx & PF_ENDM))
        return L_TEXT;
    if (!m->def_level)
        return L_END;
    m->def_level--;
    return L_TEXT;
}

/* [3269] Store the token as a counted name. 0 if there was none. */
static int name_arg(m80_t *m, int *p, uint8_t *ch)
{
    if (m80_token(m, ch) != TK_NAME && *ch != CH_CR && *ch != ';') {
        m80_err(m, 'A');
        return 0;
    }
    for (int i = 0; i <= m->tok[0]; i++)
        *p = arg_put(m, *p, m->tok[i]);
    return 1;
}

static m80_frame_t *top(m80_t *m)
{
    return &m->frame[m->nframe - 1];
}

static m80_frame_t *push_frame(m80_t *m, reader_t reader, m80_body_t *body)
{
    if (m->nframe == m->capframe) {
        m80_frame_t *f = realloc(m->frame, 2 * m->capframe * sizeof *f);
        if (!f)
            longjmp(m->fatal, 2);
        m->frame = f;
        m->capframe *= 2;
    }
    m80_frame_t *f = &m->frame[m->nframe++];
    memset(f, 0, sizeof *f);
    f->reader = reader;
    f->processor = PR_STATEMENT;
    f->body = body;
    return f;
}

/* ---- REPT ---- */

/* [3441] */
result_t m80_rept(m80_t *m)
{
    m80_const(m);
    m->rept_count = m->pfx[COL_ERR] == ' ' ? m->val : 0;
    enter(m, 0);
    new_body(m);
    top(m)->processor = PR_REPT_DEF;
    return R_DONE;
}

/* [3463] */
static result_t rept_line(m80_t *m)
{
    uint8_t ch;
    m80_token(m, &ch);
    if (ch == ':')
        m80_token(m, &ch);
    if (classify(m) != L_END) {
        const uint8_t *p = m->line;
        do
            put(m, *p);
        while (*p++ != CH_CR);
        return R_DONE;
    }
    put(m, 0);
    top(m)->processor = PR_STATEMENT;
    push_frame(m, RD_REPT, m->def)->count = m->rept_count;
    return R_DONE;
}

/* ---- IRP and IRPC ---- */

/* [35FA] The characters of IRPC, in <> or up to a blank. */
static uint8_t irpc_chars(m80_t *m, int *p, uint8_t *level)
{
    uint8_t count = 0;
    for (;;) {
        uint8_t c = m80_getc(m, NULL);
        if (c == CH_CR) {
            if (!m->irpc_bare)
                m80_err(m, 'Q');
            return count;
        }
        if (m->irpc_bare) {
            if (c == ' ' || c == CH_TAB || c == ';' || c == ',')
                return count;
        } else if (c == '<') {
            ++*level;
        } else if (c == '>') {
            if (!*level)
                return count;
            --*level;
        }
        count++;
        *p = arg_put(m, *p, c);
    }
}

static uint8_t scan_arg(m80_t *m, int *ptr);

/* [3594] */
result_t m80_irp(m80_t *m, int irp)
{
    uint8_t ch, count = 0, level = 0;
    int p = enter(m, 2);

    m->params = p;
    name_arg(m, &p, &ch);
    if (m->pfx[COL_ERR] != ' ') {
        leave(m, m->params);
        return R_CHECK;
    }
    p = arg_put(m, p, 0);
    if (ch != ',')
        m80_err(m, 'A');
    if (irp) {
        if (m80_getc_eol(m) != '<')
            m80_err(m, 'A');
    } else {
        m->irpc_bare = (uint8_t)(m80_peek(m) - '<');
        if (!m->irpc_bare)
            m80_getc(m, NULL);
    }
    m->irp_args = p;
    p = arg_put(m, p, irp != 0);
    if (m->pfx[COL_ERR] == ' ') {
        if (irp) {
            do {
                ch = scan_arg(m, &p);
                count++;
            } while (ch != CH_CR && ch != '>');
            if (ch == CH_CR)
                m80_err(m, 'Q');
        } else {
            count = irpc_chars(m, &p, &level);
        }
    }
    arg_keep(m, arg_put(m, p, 0));
    if (level)
        m80_err(m, 'A');
    m->rept_count = count;
    new_body(m);
    top(m)->processor = PR_IRP_DEF;
    return R_DONE;
}

/* [366D] */
static result_t irp_line(m80_t *m)
{
    size_t start = m->def->len;
    m->not_macro = 1;
    uint8_t c = keep_first(m);
    if (classify(m) != L_END) {
        keep_rest(m, c);
        return R_DONE;
    }
    m->def->len = start;
    put(m, 0);
    top(m)->processor = PR_STATEMENT;
    m80_frame_t *f = push_frame(m, RD_IRP, m->def);
    f->args = m->irp_args;
    f->count = m->rept_count;
    return R_DONE;
}

/* ---- MACRO ---- */

/* [37AF] */
result_t m80_macro(m80_t *m)
{
    uint8_t ch, count = 0;

    m->mac_sym = m80_define_macro(m);
    m->sym[m->mac_sym].cc2 |= S2_KNOWN | S2_MACRO;
    int p = enter(m, 0);
    m->params = p;
    do {
        name_arg(m, &p, &ch);
        count++;
    } while (ch == ',');
    p = arg_put(m, p, 0);
    m->no_local = 0;
    m->nlocal = 0;
    p = arg_put(m, p, 1);
    m->locals = m->local_end = p;
    arg_put(m, p, 0);
    new_body(m);
    put(m, count);
    put(m, 0);
    top(m)->processor = PR_MACRO_DEF;
    return R_CHECK;
}

/* [381D] */
static void local_names(m80_t *m)
{
    uint8_t ch;
    do {
        if (m80_token(m, &ch) == TK_NAME)
            m->nlocal++;
        else
            m80_err(m, 'A');
        int p = m->local_end;
        for (int i = 0; i <= m->tok[0]; i++)
            p = arg_put(m, p, m->tok[i]);
        arg_put(m, p, 0);
        m->local_end = p;
    } while (ch == ',');
}

/* [37F7] */
static result_t macro_line(m80_t *m)
{
    size_t start = m->def->len;
    m->no_local = 0;
    m->not_macro = 0;
    uint8_t c = keep_first(m);
    switch (classify(m)) {
    case L_LOCAL:
        local_names(m);
        m->def->len = start;
        break;
    case L_END:
        m->def->len = start;
        put(m, 0);
        m->def->data[1] = m->nlocal;
        m->sym[m->mac_sym].body = m->def;
        leave(m, m->params);
        top(m)->processor = PR_STATEMENT;
        break;
    default:
        m->no_local = c;
        keep_rest(m, c);
        break;
    }
    return R_DONE;
}

/* ENDM and LOCAL outside a definition. [3528] */
result_t m80_local(m80_t *m)
{
    m80_err(m, 'O');
    return R_CHECK;
}

/* ---- Arguments of a call ---- */

/* [32D3] %expression: its value in the current radix. */
static int arg_value(m80_t *m, int p)
{
    char b[8];
    m80_const(m);
    m->lp--;
    if (m->pfx[COL_ERR] != ' ')
        strcpy(b, "0");
    else if (m->radix == 16)
        snprintf(b, sizeof b, "%X", m->val);
    else if (m->radix == 8)
        snprintf(b, sizeof b, "%o", m->val);
    else
        snprintf(b, sizeof b, "%u", m->val);
    if (b[0] > '9')
        p = arg_put(m, p, '0');
    for (const char *s = b; *s; s++)
        p = arg_put(m, p, (uint8_t)*s);
    return p;
}

/* [337D] Copy a string with its quotes. 0 if the line ended in it. */
static int arg_string(m80_t *m, int *p, uint8_t quote, uint8_t *next)
{
    uint8_t c = quote;
    do {
        do {
            *p = arg_put(m, *p, c);
            c = m80_getc(m, NULL);
            if (c == CH_CR)
                return 0;
        } while (c != quote);
        *p = arg_put(m, *p, c);
        c = m80_getc(m, NULL);
    } while (c == quote);
    *next = c;
    return 1;
}

/* [328C] Store one argument behind its length; returns what ended it. */
static uint8_t scan_arg(m80_t *m, int *ptr)
{
    int len = *ptr, p = len - 1;
    uint8_t level = 0, c = m80_skip(m);

    for (;;) {
        if (c == '\'' || c == '"') {
            if (arg_string(m, &p, c, &c))
                continue;
            m80_err(m, 'X');
            break;
        }
        if (c == '<') {
            if (level++)
                p = arg_put(m, p, c);
        } else if (c == '>') {
            if (level-- == 0)
                break;
            if (level)
                p = arg_put(m, p, c);
        } else if (c == '%') {
            p = arg_value(m, p);
        } else {
            if (!level &&
                (c == ',' || c == ' ' || c == CH_TAB || c == ';'))
                break;
            if (c == '!')
                c = m80_getc_eol(m);
            if (c == CH_CR) {
                if (level)
                    m80_err(m, 'X');
                break;
            }
            p = arg_put(m, p, c);
        }
        c = m80_getc(m, NULL);
    }
    arg_put(m, len, (uint8_t)(len - p - 1));
    *ptr = p;
    c = m->lp[-1];
    if (c == ' ' || c == CH_TAB)
        m->lp--;
    return c;
}

/* [3892] */
result_t m80_call(m80_t *m, symref_t s)
{
    uint8_t c, count = 0;

    m80_cref(m, 1, s);
    int p = enter(m, 2);
    p = arg_put(m, p, 0);
    m->args = p;
    p = arg_put(m, p, 1);
    for (;;) {
        uint8_t end = scan_arg(m, &p);
        count++;
        m->lp--;
        c = m80_skip(m);
        if (c == CH_CR || c == ';')
            break;
        if (c != ',' && end != ' ' && end != CH_TAB)
            m80_err(m, 'Q');
    }
    m80_body_t *body = m->sym[s].body;
    for (; count < text_at(body, 0); count++)
        p = arg_put(m, p, 0);
    arg_keep(m, arg_put(m, p, 0));

    m80_frame_t *f = push_frame(m, RD_MACRO, body);
    f->pos = MAC_TEXT;
    f->args = m->args;
    f->local_base = m->local_next;
    m->local_next = (uint16_t)(m->local_next + text_at(body, 1));
    return R_CHECK;
}

/* ---- Expansion ---- */

/* [33D8] A line that is too long keeps overwriting its last character. */
static uint8_t *line_put(m80_t *m, uint8_t *p, uint8_t c)
{
    if (p > m->line + SRC_LEN) {
        m->line[SRC_LEN + 1] = CH_CR;
        return m->line + SRC_LEN;
    }
    *p = c;
    return p + 1;
}

/* [31EE] Replace the code at *code by its text, except for the last
 * character, which is returned. */
static uint8_t substitute(m80_t *m, uint8_t *code, uint8_t **line)
{
    uint8_t n = *code & 0x7F, *p = *line;

    /* In IRP the code itself counts the repetitions. */
    if (m->not_macro)
        ++*code;
    if (n & 0x40) {
        char b[8];
        p = line_put(m, p, '.');
        p = line_put(m, p, '.');
        snprintf(b, sizeof b, "%04X",
                 (unsigned)(uint16_t)(m->local_base + (n & 0x3F)));
        memcpy(p, b, 4);
        *line = p + 3;
        return p[3];
    }
    int a = m->args;
    if (!arg(m, a))
        return arg(m, a - 1 - n);       /* IRPC */
    for (a--; n; n--)
        a -= arg(m, a) + 1;
    uint8_t len = arg(m, a);
    if (!len)
        return 0;
    while (--len)
        p = line_put(m, p, arg(m, --a));
    *line = p;
    return arg(m, a - 1);
}

/* Copy one line of the body at f->pos to the line buffer. */
static void copy_line(m80_t *m, m80_frame_t *f)
{
    uint8_t c, *p = m->line;
    do {
        if (f->pos >= f->body->cap)
            c = CH_CR;
        else
            c = f->body->data[f->pos];
        if (f->reader != RD_REPT && (c & 0x80))
            c = substitute(m, &f->body->data[f->pos], &p);
        f->pos++;
        p = line_put(m, p, c);
    } while (c != CH_CR);
}

/* Is there another repetition? [34AB, 36F1] */
static int repeats(m80_t *m, m80_frame_t *f)
{
    while (f->pos == 0) {
        if (m->exitm || !f->count)
            return 0;
        if (text_at(f->body, 0))
            return 1;
        f->count--;
    }
    if (text_at(f->body, f->pos))
        return 1;
    f->count--;
    f->pos = 0;
    return repeats(m, f);
}

/* The next line of the innermost macro. When it has ended, this drops it and
 * returns 0. [34A6, 36DC, 3911] */
int m80_expand_line(m80_t *m)
{
    m80_frame_t *f = top(m);
    int more, p = m->argptr;

    switch (f->reader) {
    case RD_REPT:
        more = repeats(m, f);
        break;
    case RD_IRP:
        m->not_macro = 1;
        m->args = f->args;
        more = repeats(m, f);
        if (!more)
            /* Back to the length of the parameter's name; a name of 8 or
             * more characters is not recognized as the end. */
            for (p = m->args + 2; p < ARG_TOP && arg(m, p) >= 8; p++)
                ;
        break;
    default:
        m->args = f->args;
        m->local_base = f->local_base;
        m->not_macro = 0;
        more = text_at(f->body, f->pos) != 0;
        p = m->args + 1;
        break;
    }
    if (more) {
        copy_line(m, f);
        return 1;
    }
    m->exitm = 0;
    leave(m, p);
    m->nframe--;
    return 0;
}

/* ---- EXITM ---- */

/* [350E] */
result_t m80_exitm(m80_t *m)
{
    if (!m->depth) {
        m80_err(m, 'X');
        return R_CHECK;
    }
    m->exitm = m->depth;
    top(m)->processor = PR_EXITM;
    m->def_level = 0;
    m->lp++;
    return R_CHECK;
}

/* [352B] Skip the rest of the body, but keep count of conditionals. */
static result_t exitm_line(m80_t *m)
{
    uint8_t ch;
    m80_token(m, &ch);
    if (ch == ':')
        m80_token(m, &ch);
    const m80_op_t *op = m80_lookup_op(m);
    if (!op || !op->pseudo)
        return R_SKIP;
    if (op->idx & PF_ENDM) {
        m->def_level--;
    } else if (op->idx & PF_MACRO) {
        m->def_level++;
    } else if (!m->def_level) {
        if ((op->idx & PF_ENDC) && m->if_depth)
            m80_end_if(m);
        else if ((op->idx & PF_COND) && op->val != OP_ELSE)
            m80_begin_if(m, 1);
    }
    return R_SKIP;
}

/* ---- .COMMENT ---- */

/* [3769] */
result_t m80_comment(m80_t *m)
{
    uint8_t c, end = m80_skip(m);
    if (end == CH_CR) {
        m80_err(m, 'A');
        return R_CHECK;
    }
    m->comment_ch = end;
    while ((c = m80_getc(m, NULL)) != CH_CR)
        if (c == end) {
            m->lp++;
            return R_CHECK;
        }
    top(m)->processor = PR_COMMENT;
    return R_DONE;
}

static result_t comment_line(m80_t *m)
{
    for (const uint8_t *p = m->line; *p != CH_CR || *p == m->comment_ch; p++)
        if (*p == m->comment_ch) {
            top(m)->processor = PR_STATEMENT;
            break;
        }
    return R_DONE;
}

result_t m80_process(m80_t *m)
{
    switch (top(m)->processor) {
    case PR_REPT_DEF:  return rept_line(m);
    case PR_IRP_DEF:   return irp_line(m);
    case PR_MACRO_DEF: return macro_line(m);
    case PR_COMMENT:   return comment_line(m);
    case PR_EXITM:     return exitm_line(m);
    default:           return m80_statement(m);
    }
}

void m80_free_bodies(m80_t *m)
{
    while (m->bodies) {
        m80_body_t *b = m->bodies;
        m->bodies = b->next;
        free(b->data);
        free(b);
    }
}
