/* Character and token scanner. */
#include "macro80/m80.h"

#include <string.h>

void m80_err(m80_t *m, char letter)
{
    /* Only the first error on a line is reported. */
    if (m->pfx[COL_ERR] == ' ') {
        m->pfx[COL_ERR] = (uint8_t)letter;
        m->items.flags |= X_ERROR;
    }
}

uint8_t m80_getc(m80_t *m, cc_t *cc)
{
    uint8_t c;
    do
        c = *m->lp++;
    while (c == CH_FF);
    if (cc) {
        if (c >= '0' && c <= '9')
            *cc = CC_DIGIT;
        else if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
            *cc = CC_ALPHA;
        else
            *cc = CC_OTHER;
    }
    return c;
}

uint8_t m80_peek(m80_t *m)
{
    uint8_t c = m80_getc(m, NULL);
    m->lp--;
    return c;
}

/* Next character; the end of the line is an error and is not consumed. */
uint8_t m80_getc_eol(m80_t *m)
{
    uint8_t c = m80_getc(m, NULL);
    if (c == CH_CR) {
        m80_err(m, 'O');
        m->lp--;
    }
    return c;
}

uint8_t m80_upper(m80_t *m, cc_t *cc)
{
    uint8_t c = m80_getc(m, cc);
    if (*cc == CC_ALPHA && c >= 'a')
        c = (uint8_t)(c - 0x20);
    return c;
}

/* is_sym: may start a symbol. neg: cannot be part of one. */
uint8_t m80_symc(m80_t *m, int *is_sym, int *neg)
{
    cc_t cc;
    uint8_t c = m80_getc(m, &cc);
    int special = c == '$' || c == '.' || c == '@' || c == '?' || c == '_';
    *is_sym = cc == CC_ALPHA || special;
    *neg = cc == CC_OTHER && !special;
    return c;
}

uint8_t m80_skip(m80_t *m)
{
    uint8_t c;
    do
        c = m80_getc(m, NULL);
    while (c == ' ' || c == CH_TAB);
    return c;
}

/* An & or an empty macro argument joins two parts of a token. Returns nonzero
 * and the next real character if one was skipped. */
static int joined(m80_t *m, uint8_t *c, int *is_sym, int *neg)
{
    if ((*c != 0 && *c != '&') || !m->join)
        return 0;
    do
        *c = m80_symc(m, is_sym, neg);
    while (*c == 0 || *c == '&');
    return 1;
}

tk_t m80_token(m80_t *m, uint8_t *ch)
{
    int is_sym, neg;
    uint8_t c, n = 0;

    m80_skip(m);
    m->lp--;
    memset(m->tok + 1, ' ', TOK_MAX);
    m->tok[0] = 0;
    c = m80_symc(m, &is_sym, &neg);
    if (!is_sym && !(joined(m, &c, &is_sym, &neg) && is_sym)) {
        *ch = c;
        return neg ? TK_OTHER : TK_DIGIT;
    }
    m->tok_first = c;
    do {
        if (n < TOK_MAX) {
            if (c >= 'a')
                c = (uint8_t)(c - 0x20);
            m->tok[++n] = c;
        }
        c = m80_symc(m, &is_sym, &neg);
        if (neg && !joined(m, &c, &is_sym, &neg))
            break;
    } while (!neg);
    m->tok[0] = n;
    *ch = c;
    return TK_NAME;
}

void m80_swap_tokens(m80_t *m)
{
    uint8_t t[sizeof m->tok];
    memcpy(t, m->tok, sizeof t);
    memcpy(m->tok, m->tok2, sizeof t);
    memcpy(m->tok2, t, sizeof t);
}
