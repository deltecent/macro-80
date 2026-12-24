/* Expression evaluator.
 *
 * This follows the original closely, including its stack of 16-bit words, so
 * that malformed expressions give the same results. An operand is the value
 * then 0100H + mode (with the common block below them for mode 3), an operator
 * is its code * 256 + the mode of its left side, and 0020H marks the start. */
#include "macro80/m80.h"

#include <string.h>

enum {
    OP_END, OP_NUM, OP_LEFT, OP_RIGHT, OP_OR, OP_XOR, OP_AND, OP_NOT, OP_ADD,
    OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_SHL, OP_SHR, OP_EQ, OP_NE, OP_LT,
    OP_LE, OP_GT, OP_GE, OP_LOW, OP_HIGH, OP_NEG,
    OP_REG, OP_REG8, OP_PAIR, OP_BD, OP_MOVREGS, OP_MOV, OP_TYPE, OP_NUL = 0xFF
};

#define ABS 0x20
#define RELOC(mode) ((mode) & 0x83)

static const uint8_t prec[] = {
    1, 1, 1, 1, 4, 4, 5, 6, 8, 8, 9, 9, 9, 9, 9, 7, 7, 7, 7, 7, 7,
    10, 10, 10, 2, 2, 2, 2, 3, 2, 10
};

typedef struct {
    m80_t   *m;
    uint16_t st[1024];
    int      sp;
    uint16_t de;                /* current value */
    uint8_t  b, c;              /* precedence or operator; mode */
    uint8_t  token;             /* [3EC6] */
    uint8_t  type2;             /* [3F57] mode of the right operand */
    uint16_t op2;               /* [3ECA] right operand */
    symref_t common2;           /* [3DE0] its common block */
} eval_t;

static void push(eval_t *e, unsigned hi, unsigned lo)
{
    if (e->sp < (int)(sizeof e->st / sizeof e->st[0]))
        e->st[e->sp++] = (uint16_t)(hi << 8 | lo);
}

static uint16_t pop(eval_t *e)
{
    return e->sp > 0 ? e->st[--e->sp] : 0;
}

static void pop_bc(eval_t *e)
{
    uint16_t w = pop(e);
    e->b = (uint8_t)(w >> 8);
    e->c = (uint8_t)w;
}

/* [25CC] Record an item for the linker. */
static void item(eval_t *e, uint8_t v)
{
    m80_items_t *it = &e->m->items;
    if (it->item[0] == 63) {
        if (RELOC(e->c))
            it->flags |= X_ERROR;
        return;
    }
    it->item[++it->item[0]] = v;
}

static void item_op(eval_t *e, uint8_t v, int extend)
{
    if (extend)
        e->m->items.flags |= X_EXTEND;
    item(e, v);
}

static void item_word(eval_t *e, uint16_t v)
{
    item(e, (uint8_t)v);
    item(e, (uint8_t)(v >> 8));
}

/* [22C4] */
static void item_value(eval_t *e)
{
    uint8_t kind = (uint8_t)((e->c << 1 | e->c >> 7) & 7);
    uint16_t v = e->de;
    item(e, 0x80 | kind);
    if (kind == 6)
        item_word(e, e->m->val_common);
    else if (kind == 1)
        v = e->m->ext_sym;
    item_word(e, v);
}

/* ---- Numbers and strings ---- */

static void check_end(m80_t *m, int ok)
{
    if (!ok)
        m80_err(m, 'O');
}

static uint8_t number_hex(m80_t *m, uint16_t *v)
{
    cc_t cc;
    *v = 0;
    for (;;) {
        uint8_t c = m80_upper(m, &cc);
        if (cc == CC_OTHER)
            return c;
        if (c > 'F') {
            if (c != 'H')
                m80_err(m, 'N');
            return c;
        }
        *v = (uint16_t)(*v << 4 | (c <= '9' ? c - '0' : c - 'A' + 10));
    }
}

static uint8_t number_dec(m80_t *m, uint16_t *v)
{
    cc_t cc;
    *v = 0;
    for (;;) {
        uint8_t c = m80_upper(m, &cc);
        if (cc != CC_DIGIT)
            return c;
        *v = (uint16_t)(*v * 10 + c - '0');
    }
}

static uint8_t number_oct(m80_t *m, uint16_t *v)
{
    cc_t cc;
    *v = 0;
    for (;;) {
        uint8_t c = m80_upper(m, &cc);
        if (cc != CC_DIGIT)
            return c;
        if (c > '7')
            m80_err(m, 'N');
        *v = (uint16_t)(*v * 8 + c - '0');
    }
}

static void number_bin(m80_t *m, uint16_t *v)
{
    cc_t cc;
    uint8_t c;
    *v = 0;
    while ((c = m80_upper(m, &cc)) != 'B') {
        uint8_t d = (uint8_t)(c - '0');
        if (d > 1)
            m80_err(m, 'N');
        *v = (uint16_t)(*v * 2 + (d != 0));
    }
}

/* [1D07] */
static uint16_t number(m80_t *m)
{
    uint8_t *start = m->lp - 1;
    uint16_t v;
    cc_t cc;
    uint8_t c;

    do
        c = m80_upper(m, &cc);
    while (cc != CC_OTHER);
    m->str_mark = c;
    m->lp -= 2;
    c = m80_upper(m, &cc);
    m->lp = start;
    /* In large radixes B and D are digits, not suffixes. */
    if (cc == CC_DIGIT ||
        (c <= 'F' && (m->radix >= 14 ||
                      (c != 'D' && (c != 'B' || m->radix >= 12))))) {
        if (m->radix_decimal) {
            number_dec(m, &v);
            m->lp--;
            return v;
        }
        v = 0;
        for (;;) {
            c = m80_upper(m, &cc);
            if (cc == CC_OTHER)
                break;
            c = (uint8_t)(c <= '9' ? c - '0' : c - 'A' + 10);
            if (c > (uint8_t)(m->radix - 1))
                m80_err(m, 'N');
            v = (uint16_t)(v * m->radix + c);
        }
        m->lp--;
        return v;
    }
    switch (c) {
    case 'B':
        number_bin(m, &v);
        break;
    case 'H':
        check_end(m, number_hex(m, &v) == 'H');
        break;
    case 'O':
    case 'Q':
        c = number_oct(m, &v);
        check_end(m, c == 'O' || c == 'Q');
        break;
    default:
        check_end(m, c == 'D');
        check_end(m, number_dec(m, &v) == 'D');
        break;
    }
    return v;
}

/* [1CC3] One or two characters; a doubled quote stands for one. */
static uint16_t string(m80_t *m, uint8_t quote)
{
    uint8_t hi = 0, lo, c = m80_getc_eol(m);

    if (c == quote) {
        if (m80_peek(m) != quote) {
            if (m->str_mark == 0)
                m->str_mark = 0xFF;
            return 0;
        }
        c = m80_getc_eol(m);
    }
    lo = c;
    m->str_mark = c;
    c = m80_getc_eol(m);
    if (c == quote) {
        if (m80_peek(m) != quote)
            return lo;
        c = m80_getc_eol(m);
    }
    hi = lo;
    lo = c;
    check_end(m, m80_getc_eol(m) == quote);
    return (uint16_t)(hi << 8 | lo);
}

/* ---- Names ---- */

/* [2065] AF' */
static int is_af(const m80_t *m)
{
    return m->reg_class == RC_PAIR && m->reg_num == 6 &&
           (m->tok_first == 'A' || m->tok_first == 'a');
}

static uint8_t word_operator(m80_t *m)
{
    static const struct { char name[5]; uint8_t code; } w[] = {
        {"XOR ", OP_XOR}, {"AND ", OP_AND}, {"NOT ", OP_NOT},
        {"MOD ", OP_MOD}, {"SHL ", OP_SHL}, {"SHR ", OP_SHR},
        {"OR  ", OP_OR}, {"EQ  ", OP_EQ}, {"NE  ", OP_NE}, {"LT  ", OP_LT},
        {"LE  ", OP_LE}, {"GT  ", OP_GT}, {"GE  ", OP_GE}, {"LOW ", OP_LOW},
        {"HIGH", OP_HIGH}, {"NUL ", OP_NUL}, {"TYPE", OP_TYPE},
    };
    if (m->tok[0] < 2 || m->tok[0] > 4 || m80_find(m, m->symbols))
        return 0;
    for (size_t i = 0; i < sizeof w / sizeof w[0]; i++)
        if (memcmp(w[i].name, m->tok + 1, 4) == 0)
            return w[i].code;
    return 0;
}

/* NUL is true if nothing but empty arguments follows on the line. */
static uint16_t nul_operator(m80_t *m)
{
    uint8_t c = m80_skip(m);
    uint16_t v = 0xFFFF;
    while (c != ';' && c != CH_CR) {
        if (c != 0) {
            while (m80_getc(m, NULL) != CH_CR)
                ;
            v = 0;
            break;
        }
        c = m80_getc(m, NULL);
        if (c == '&')
            c = m80_getc(m, NULL);
    }
    m->lp--;
    return v;
}

/* [1F21] Use symbol s with flags f. */
static uint8_t use_symbol(eval_t *e, symref_t s, uint8_t f)
{
    m80_t *m = e->m;
    const m80_sym_t *p = &m->sym[s];

    f &= S2_KNOWN | S2_EXT | S2_SEG;
    if (f & S2_EXT) {
        m->ext_flags = f;
        m->ext_sym = s;
        f = S2_EXT;
    }
    e->c = f;
    e->de = p->value;
    if (!m->intel && (p->cc1 & S1_HIDE))
        e->de &= 0xFF00;
    if ((f & S2_SEG) == SEG_COMMON)
        m->val_common = p->common;
    if (!(f & S2_KNOWN)) {
        if (!(f & S2_EXT))
            m80_err(m, 'U');
        e->de = 0;
    }
    return OP_NUM;
}

static uint8_t name(eval_t *e)
{
    static const uint8_t by_class[10] = {
        0, OP_BD, OP_PAIR, OP_REG, OP_REG8, 0, 0, OP_MOV, OP_REG8, OP_PAIR
    };
    m80_t *m = e->m;
    symref_t s;

    m->lp--;
    m->str_mark = m->tok[0];
    if (m->tok[0] == 1) {
        if (m->tok[1] == 'X' && m80_peek(m) == '\'') {
            m80_getc(m, NULL);
            check_end(m, number_hex(m, &e->de) == '\'');
            e->c = ' ';
            return OP_NUM;
        }
        if (m->tok[1] == '$') {
            e->c = (uint8_t)(m80_here(m, &e->de) + ABS);
            return OP_NUM;
        }
    } else {
        uint8_t op = word_operator(m);
        if (op == OP_TYPE)
            m->type_op = op;
        if (op == OP_NUL) {
            e->de = nul_operator(m);
            return OP_NUM;
        }
        if (op)
            return op;
    }

    uint8_t *lp = m->lp;
    if (m80_getc(m, NULL) == '#' && m80_getc(m, NULL) == '#') {
        s = m80_define(m, 1);
        m80_unregister(m, s);
        if (m->sym[s].cc2 & S2_KNOWN)
            m80_err(m, 'M');
        m->sym[s].cc2 = (m->sym[s].cc2 & S2_SEG) | S2_EXT;
        return use_symbol(e, s, m->sym[s].cc2);
    }
    m->lp = lp;
    if (m80_find(m, m->symbols)) {
        s = m->found;
        m80_cref(m, 1, s);
        if ((m->sym[s].cc1 & 0x7F) >= 0x42) {
            if (m->reg_class)
                m80_err(m, 'O');
            m->reg_class = m->sym[s].cc1 & S1_REG;
            m->reg_num = (uint8_t)m->sym[s].value;
            if (is_af(m) && m80_peek(m) == '\'')
                m80_getc(m, NULL);
        }
        return use_symbol(e, s, m->sym[s].cc2);
    }
    if (m->intel) {
        const m80_op_t *op = m80_lookup_op(m);
        if (op && !op->pseudo) {
            uint8_t cls = by_class[op->idx];
            e->de = op->val;
            e->c = ' ';
            if (cls == OP_MOV)
                m->reg_pair_op = cls;
            return cls ? cls : OP_NUM;
        }
    }
    if (m->type_op) {
        /* TYPE does not enter an unknown name in the symbol table. */
        m80_cref(m, 1, m->found);
        m80_err(m, 'U');
        e->c = 0;
        e->de = 0;
        return OP_NUM;
    }
    s = m80_define(m, 1);
    return use_symbol(e, s, m->sym[s].cc2);
}

/* [1C5C] Next operand (OP_NUM) or operator. */
static uint8_t token(eval_t *e)
{
    m80_t *m = e->m;
    uint8_t ch;
    tk_t t;

    do                          /* a blank can follow a skipped & */
        t = m80_token(m, &ch);
    while (t == TK_OTHER && (ch == ' ' || ch == CH_TAB));
    if (t == TK_NAME)
        return name(e);
    if (t == TK_DIGIT) {
        e->de = number(m);
        e->c = ' ';
        return OP_NUM;
    }
    switch (ch) {
    case '\'':
    case '"':
        e->de = string(m, ch);
        e->c = ' ';
        return OP_NUM;
    case '(': return OP_LEFT;
    case ')': return OP_RIGHT;
    case '+': return OP_ADD;
    case '-': return OP_SUB;
    case '*': return OP_MUL;
    case '/': return OP_DIV;
    case ';':
    case ',':
    case CH_CR:
        return OP_END;
    default:
        m80_err(m, 'O');
        return OP_END;
    }
}

/* ---- Operators ---- */

static uint8_t either(const eval_t *e)
{
    return e->type2 | e->c;
}

/* [2484] Both operands must be absolute. */
static uint16_t absolute(eval_t *e)
{
    if (e->type2 != e->c || e->type2 != ABS)
        m80_err(e->m, 'R');
    return e->op2;
}

/* [2599] Compared operands must have the same mode. */
static void comparable(eval_t *e)
{
    if (e->type2 != e->c)
        m80_err(e->m, 'R');
    if ((e->type2 & 3) == SEG_COMMON && e->m->val_common != e->common2)
        m80_err(e->m, 'R');
}

static uint16_t negate(uint16_t v)
{
    return (uint16_t)-v;
}

/* [24B3] Signed quotient; the remainder keeps no sign. */
static uint16_t divide(m80_t *m, uint16_t n, uint16_t d, uint16_t *rem)
{
    int neg = ((n ^ d) & 0x8000) != 0;
    if (d == 0)
        m80_err(m, 'O');
    if (d & 0x8000)
        d = negate(d);
    *rem = d;
    if (n == 0)
        return 0;
    if (n & 0x8000)
        n = negate(n);
    if (d == 0) {
        *rem = n & 0x7FFF;
        return 0;
    }
    *rem = n % d;
    return neg ? negate(n / d) : n / d;
}

static void subtract(eval_t *e)
{
    m80_t *m = e->m;
    int extend = 0;

    e->de = (uint16_t)(e->de - e->op2);
    if (RELOC(e->type2) & 0x80) {
        extend = 1;
    } else if (RELOC(e->type2)) {
        if (RELOC(e->c) && !(e->c & 0x80) && e->type2 == e->c) {
            e->c = ABS;         /* same segment: a constant */
            item_op(e, 7, 0);
            return;
        }
        extend = 1;
    }
    if (!RELOC(e->type2) && RELOC(e->c) == 0x80)
        m->ext_plain = 0x80;
    e->c = either(e);
    item_op(e, 7, extend);
}

static void apply(eval_t *e, uint8_t op)
{
    m80_t *m = e->m;
    uint16_t r = 0, a = e->de;
    int t;

    switch (op) {
    case OP_OR:  e->de |= absolute(e); break;
    case OP_XOR: e->de ^= absolute(e); break;
    case OP_AND: e->de &= absolute(e); break;
    case OP_NOT:
    case OP_NEG:
        e->de = (uint16_t)(op == OP_NOT ? ~e->op2 : -e->op2);
        e->c = e->type2;
        item_op(e, op == OP_NOT ? 5 : 6, RELOC(e->c));
        break;
    case OP_SHL:
        r = absolute(e);
        e->de = r > 15 ? 0 : (uint16_t)(a << r);
        break;
    case OP_SHR:
        r = absolute(e);
        e->de = r > 15 ? 0 : (uint16_t)(a >> r);
        break;
    case OP_ADD:
        if (e->type2 != ABS)
            m->val_common = e->common2;
        e->de = (uint16_t)(a + e->op2);
        item_op(e, 8, RELOC(e->type2) && RELOC(e->c));
        e->c = either(e);
        if (RELOC(e->c) == 0x80)
            m->ext_plain = 0x80;
        break;
    case OP_SUB:
        subtract(e);
        break;
    case OP_MUL:
        e->de = (uint16_t)((unsigned)a * e->op2);
        e->c = e->type2;        /* the left side's mode is lost */
        item_op(e, 9, RELOC(e->c));
        break;
    case OP_DIV:
        e->de = divide(m, a, e->op2, &r);
        e->c = either(e);
        item_op(e, 10, RELOC(e->c));
        break;
    case OP_MOD:
        if (e->op2 != 0 && a != 0) {
            int neg = ((a ^ e->op2) & 0x8000) != 0;
            divide(m, a, e->op2, &r);
            e->de = neg ? negate(r) : r;
        }
        e->c = either(e);
        item_op(e, 11, RELOC(e->c));
        break;
    case OP_EQ: case OP_NE: case OP_LT: case OP_LE: case OP_GT: case OP_GE:
        comparable(e);
        t = op == OP_EQ ? a == e->op2 : op == OP_NE ? a != e->op2 :
            op == OP_LT ? a <  e->op2 : op == OP_LE ? a <= e->op2 :
            op == OP_GT ? a >  e->op2 : a >= e->op2;
        e->de = t ? 0xFFFF : 0;
        e->c = ABS;
        break;
    case OP_LOW:
        e->de = e->op2 & 0xFF;
        e->c = e->type2;
        item_op(e, 4, 1);
        break;
    case OP_HIGH:
        e->de = e->op2 >> 8;
        e->c = e->type2;
        item_op(e, 3, 1);
        break;
    /* 8080 instructions used as operands. Only the low byte changes. */
    case OP_REG:
        r = m80_chk_reg(m, (uint8_t)absolute(e)) & 7;
        goto low_byte;
    case OP_REG8:
        r = (uint16_t)((m80_chk_reg(m, (uint8_t)absolute(e)) & 7) << 3);
        goto low_byte;
    case OP_PAIR:
        r = (uint16_t)((m80_chk_pair(m, (uint8_t)absolute(e)) & 6) << 3);
        goto low_byte;
    case OP_BD:
        r = (uint16_t)((m80_chk_bd(m, (uint8_t)absolute(e)) & 2) << 3);
        goto low_byte;
    case OP_MOVREGS:
        r = m80_chk_reg(m, (uint8_t)absolute(e)) & 7;
        r |= (uint16_t)((m80_chk_reg(m, (uint8_t)a) & 7) << 3);
        e->de = (uint16_t)((a & 0xFF00) | r);
        break;
    case OP_MOV:
        r = absolute(e) & 0x3F;
    low_byte:
        e->de = (uint16_t)((a & 0xFF00) | ((a + r) & 0xFF));
        break;
    case OP_TYPE:
        e->de = e->type2;
        e->c = ABS;
        if (m->pfx[COL_ERR] == 'O')
            e->de = 0;
        m->pfx[COL_ERR] = ' ';
        break;
    default:
        break;
    }
}

/* [2166] */
static void push_operand(eval_t *e)
{
    if ((e->c & 3) == SEG_COMMON)
        push(e, e->m->val_common >> 8, e->m->val_common & 0xFF);
    push(e, e->de >> 8, e->de & 0xFF);
    push(e, 1, e->c);
}

/* [218E] Pop an operator; an operand here is an error and reads as code 0. */
static uint8_t pop_operator(eval_t *e)
{
    pop_bc(e);
    if (e->b == 1) {
        m80_err(e->m, 'O');
        push(e, e->b, e->c);
        e->b = 0;
    }
    return e->b;
}

/* [22AA] Returns the common block of the operand. */
static symref_t pop_operand(eval_t *e)
{
    pop_bc(e);
    if (e->b != 1) {
        m80_err(e->m, 'O');
        push(e, e->b, e->c);
        return SYM_JUNK;
    }
    e->b = 0;
    e->de = pop(e);
    if ((e->c & 3) != SEG_COMMON)
        return SYM_JUNK;
    return e->m->val_common = pop(e);
}

/* [223F] Carry out the operator on top of the stack. */
static void reduce(eval_t *e)
{
    /* The value of a missing operand: the operator's own stack entry. */
    e->de = e->sp ? e->st[e->sp - 1] : 0;
    if (e->de >> 8 == 0) {
        push(e, 0, 0);
        push(e, 1, ABS);
    }
    e->common2 = pop_operand(e);
    e->op2 = e->de;
    e->type2 = e->c;
    uint8_t op = pop_operator(e);
    if (op == 0 || op == OP_LEFT) {
        push(e, e->b, e->c);
        e->c = e->type2;
        return;
    }
    if (op != OP_NOT && op != OP_HIGH && op != OP_LOW && op != OP_NEG &&
        op != OP_TYPE)
        pop_operand(e);
    apply(e, op);
}

/* [220C] Stack operator a; b becomes its precedence. */
static void push_operator(eval_t *e, uint8_t a)
{
    pop_bc(e);
    push(e, e->b, e->c);
    if (e->b != 1) {
        /* No left operand: a prefix operator. */
        if (a == OP_ADD)
            return;
        if (a != OP_NOT && a != OP_LOW && a != OP_HIGH && a != OP_TYPE) {
            if (a != OP_SUB)
                m80_err(e->m, 'O');
            a = OP_NEG;
        }
    }
    push(e, a, e->c);
    e->b = prec[a];
}

/* Handle operator a: reduce while the stacked ones bind as tightly.
 * [20CE to 2160] */
static void binary(eval_t *e, uint8_t a)
{
    for (;;) {
        int force = a == OP_RIGHT;
        if (!force) {
            e->c = a;
            e->token = a;
            if (prec[a] > e->b) {
                push_operator(e, a);
                return;
            }
            if ((a == OP_ADD || a == OP_SUB) &&
                (e->st[e->sp - 1] >> 8) != 1) {
                push_operator(e, a);
                return;
            }
        }
        reduce(e);
        e->type2 = e->c;
        uint8_t op = pop_operator(e);
        if (op == 0 || op == OP_LEFT) {
            if (op == 0 && e->token == OP_RIGHT) {
                m80_err(e->m, 'O');
                push(e, e->b, e->c);
            }
            if (e->token == OP_RIGHT) {
                pop_bc(e);
                push(e, e->b, e->c);
                e->b = prec[e->b];
                e->c = e->type2;
                push_operand(e);
                return;
            }
            push(e, e->b, e->c);
            e->c = e->type2;
            push_operand(e);
            push_operator(e, e->token);
            return;
        }
        push(e, e->b, e->c);
        e->c = e->type2;
        push_operand(e);
        e->b = prec[op];
        a = e->token;
    }
}

/* [2083] The result is left in m->val, m->mode, m->delim and m->items. */
void m80_eval(m80_t *m)
{
    eval_t e;

    e.m = m;
    e.sp = 0;
    e.de = 0;
    e.b = 0;
    e.c = ' ';
    e.token = e.type2 = 0;
    e.op2 = 0;
    e.common2 = 0;
    m->reg_pair_op = 0;
    m->ext_plain = 0;
    m->str_mark = 0;
    m->type_op = 0;
    m->items.flags = 0;
    m->items.item[0] = 0;
    m->reg_class = 0;
    m->reg_num = 0;
    push(&e, 0, ' ');

    for (;;) {
        uint8_t t = token(&e);
        if (t == OP_NUM) {
            item_value(&e);
            push_operand(&e);
        } else if (t == OP_LEFT) {
            e.b = OP_LEFT;
            push(&e, e.b, e.c);
        } else if (t == OP_RIGHT) {
            uint8_t top = (uint8_t)(e.st[e.sp - 1] >> 8);
            e.token = t;
            if (top == OP_LEFT || top == 0)
                m80_err(m, 'O');
            binary(&e, t);
        } else if (t == OP_END) {
            if (m->lp[-1] != ',' || !m->reg_pair_op)
                break;
            /* MOV used as an operand: the comma joins its registers. */
            m->reg_pair_op = 0;
            binary(&e, OP_MOVREGS);
        } else {
            if (t >= OP_REG && t < OP_TYPE)
                push_operand(&e);       /* base opcode */
            binary(&e, t);
        }
    }

    m->no_expr = (e.st[e.sp - 1] >> 8) == 0;
    for (;;) {
        reduce(&e);
        e.type2 = e.c;
        uint8_t op = pop_operator(&e);
        if (op == 0)
            break;
        if (op == OP_LEFT) {
            m80_err(m, 'O');
            e.de = 0;
            m->lp++;
            e.type2 = 0;
            break;
        }
        push(&e, e.b, e.c);
        e.c = e.type2;
        push_operand(&e);
    }
    m->val = e.de;
    m->mode = m->val_mode = e.type2;
    m->items.flags |= (uint8_t)((e.type2 & 0x80) | (e.type2 & 3 ? 0x20 : 0));
    m->delim = m->lp[-1];
}

/* [2D6D] */
void m80_value(m80_t *m)
{
    m80_eval(m);
    if (m->no_expr)
        m80_err(m, 'Q');
}

/* [28C4] An absolute value; an undefined symbol is V in pass 1. */
void m80_const(m80_t *m)
{
    m80_eval(m);
    if (RELOC(m->mode))
        m80_err(m, 'R');
    if (!m->pass2 && m->pfx[COL_ERR] == 'U')
        m->pfx[COL_ERR] = 'V';
}
