/* Machine instructions, 8080 and Z80. */
#include "macro80/m80.h"

enum { IX_BASE = 0x40, REG_A = 7, PAIR_HL = 4, PAIR_SP = 6 };

static void arg_error(m80_t *m, int bad)
{
    if (bad)
        m80_err(m, 'A');
}

/* ---- Operand checks. A bad register still yields a usable code. ---- */

uint8_t m80_chk_reg(m80_t *m, uint8_t a)
{
    arg_error(m, a > 7);
    return a & 7;
}

uint8_t m80_chk_pair(m80_t *m, uint8_t a)
{
    arg_error(m, a >= 7 || (a & 1));
    return a & 6;
}

uint8_t m80_chk_bd(m80_t *m, uint8_t a)
{
    arg_error(m, a != 0 && a != 2);
    return a & 2;
}

uint8_t m80_byte_value(m80_t *m)
{
    m80_value(m);
    uint8_t hi = (uint8_t)(m->val >> 8);
    arg_error(m, hi != 0 && hi != 0xFF);
    return (uint8_t)m->val;
}

static void comma(m80_t *m)
{
    m->lp--;
    if (m80_getc(m, NULL) != ',')
        m80_err(m, 'O');
}

static void put(m80_t *m, unsigned v)
{
    m80_emit(m, (uint8_t)v);
}

/* Insert a register or condition in bits 3 to 5. */
static void put_mid(m80_t *m, unsigned base, unsigned v)
{
    put(m, base + (v << 3));
}

/* ---- Z80 operands ---- */

static void not_paren(m80_t *m)  { arg_error(m, m->paren != 0); }
static void must_paren(m80_t *m) { arg_error(m, m->paren == 0); }
static void no_value(m80_t *m)   { arg_error(m, m->val != 0); }

static void plain_value(m80_t *m)
{
    if (m->reg_class)
        m80_err(m, 'Q');
}

static void byte_range(m80_t *m)
{
    uint8_t hi = (uint8_t)(m->val >> 8);
    arg_error(m, hi != 0 && hi != 0xFF);
}

static void open_paren(m80_t *m)
{
    m->paren = m80_skip(m) == '(';
    m->lp--;
}

/* [110C] */
static void operand(m80_t *m)
{
    open_paren(m);
    m80_value(m);
    if (m->reg_class == RC_NONE)
        return;
    arg_error(m, m->reg_class == RC_COND);
    if (m->paren && m->reg_class == RC_INDEX)
        byte_range(m);
    else
        no_value(m);
}

/* [114E] A register; the class is compared with 20H by the callers. */
static void reg_operand(m80_t *m)
{
    operand(m);
    arg_error(m, m->reg_class == RC_NONE);
}

static void want_pair(m80_t *m)
{
    reg_operand(m);
    arg_error(m, m->reg_class < RC_PAIR);
}

static void want_byte_reg(m80_t *m)
{
    reg_operand(m);
    arg_error(m, m->reg_class >= RC_PAIR);
}

/* [116E] */
static uint8_t check8(m80_t *m)
{
    if (m->reg_class != RC_BYTE)
        return m->reg_class;
    arg_error(m, m->reg_num >= 8);
    return m->reg_num;
}

/* [1001] C and M are also condition names. */
static void condition(m80_t *m)
{
    if (m->reg_class == RC_COND)
        return;
    if (m->reg_class != RC_BYTE || (m->reg_num != 1 && m->reg_num != 6))
        m80_err(m, 'A');
    else
        m->reg_num = m->reg_num == 1 ? 3 : 7;
}

/* [101A] A condition and comma, or an address. */
static int cond_or_value(m80_t *m)
{
    open_paren(m);
    m80_value(m);
    if (m->delim != ',')
        return 0;
    no_value(m);
    condition(m);
    return 1;
}

/* [0FF1] IX and IY: write the prefix, then carry on as for HL. */
static void index_prefix(m80_t *m)
{
    put(m, 0xDDu + (m->reg_num & 0x20));
    m->reg_num = PAIR_HL;
}

static int index_reg(m80_t *m)
{
    if (m->reg_class != RC_INDEX)
        return 0;
    index_prefix(m);
    return 1;
}

/* Prefix for a saved destination register. */
static void saved_prefix(m80_t *m, uint8_t num)
{
    uint8_t a = (uint8_t)((num & 0x60) + 0x9D);
    if (a >= 0xC0)
        put(m, a);
}

static int is_af(const m80_t *m)
{
    return m->reg_class == RC_PAIR && m->reg_num == 6 &&
           (m->tok_first == 'A' || m->tok_first == 'a');
}

static void swap_items(m80_t *m)
{
    m80_items_t t = m->items;
    m->items = m->items2;
    m->items2 = t;
}

/* [129C] A register or memory operand in bits 0 to 2. After CB the
 * displacement comes before the opcode. */
static void low_operand(m80_t *m, uint8_t base, int cb)
{
    int ix = index_reg(m);
    uint8_t disp = (uint8_t)m->val;

    if (cb) {
        put(m, 0xCB);
        if (ix)
            m80_emit_byte(m, disp);
    }
    arg_error(m, m->reg_class == RC_NONE);
    if (!(m->reg_class & 0x20)) {
        put(m, base + (unsigned)m->reg_num);
        not_paren(m);
        return;
    }
    arg_error(m, m->reg_num != PAIR_HL);
    put(m, base + 6u);
    must_paren(m);
    if (ix && !cb)
        m80_emit_byte(m, disp);
}

/* ---- Z80 instructions ---- */

static void z_im(m80_t *m, uint8_t base)
{
    uint8_t a = m80_byte_value(m);
    arg_error(m, a > 2);
    plain_value(m);
    put(m, 0xED);
    put_mid(m, base, (a ? a + 1u : 0) & 3);
}

static void z_rst(m80_t *m, uint8_t base)
{
    uint8_t a = m80_byte_value(m);
    arg_error(m, (a & 0x38) != a);
    plain_value(m);
    put(m, base + (a & 0x38u));
}

static void z_push(m80_t *m, uint8_t base)
{
    want_pair(m);
    if (m->reg_class & 8)
        index_prefix(m);
    not_paren(m);
    put_mid(m, base, m->reg_num & 6);
}

static void z_ret(m80_t *m)
{
    m80_eval(m);
    if (m->no_expr) {
        put(m, 0xC9);
        return;
    }
    no_value(m);
    condition(m);
    put_mid(m, 0xC0, m->reg_num & 7);
}

static void address(m80_t *m, uint8_t op)
{
    put(m, op);
    m80_emit_word(m, m->val);
}

static void conditional(m80_t *m, uint8_t base)
{
    uint8_t op = (uint8_t)(base + ((m->reg_num << 3) & 0x38));
    m80_value(m);
    plain_value(m);
    address(m, op);
}

static void z_jp(m80_t *m, uint8_t base)
{
    if (cond_or_value(m)) {
        conditional(m, 0xC2);
        return;
    }
    if (m->reg_class < RC_PAIR) {
        address(m, base);
        return;
    }
    index_reg(m);
    must_paren(m);
    arg_error(m, m->reg_num != PAIR_HL);
    no_value(m);
    put(m, 0xE9);
}

/* [10B7] After an error the original leaves the mode as displacement. */
static uint8_t displacement(m80_t *m)
{
    uint8_t mode = m->val_mode;
    uint16_t here;

    if (mode & 0x80) {
        m80_err(m, 'E');
        return mode;
    }
    plain_value(m);
    mode &= 3;
    if (m80_here(m, &here) != mode ||
        (mode == SEG_COMMON && m->common != m->val_common)) {
        m80_err(m, 'R');
        return mode;
    }
    uint16_t d = (uint16_t)(m->val - here - 2);
    arg_error(m, d > 0x7F && d < 0xFF80);
    return (uint8_t)d;
}

static void relative(m80_t *m, uint8_t op)
{
    uint8_t d = displacement(m);
    put(m, op);
    put(m, d);
}

static void z_jr(m80_t *m, uint8_t base)
{
    if (cond_or_value(m)) {
        arg_error(m, m->reg_num > 3);
        base = (uint8_t)(0x20 + ((m->reg_num & 3) << 3));
        m80_value(m);
    }
    relative(m, base);
}

static void z_out(m80_t *m)
{
    operand(m);
    check8(m);
    comma(m);
    must_paren(m);
    if (m->reg_class == RC_BYTE) {
        arg_error(m, m->reg_num != 1);
        want_byte_reg(m);
        not_paren(m);
        put(m, 0xED);
        put_mid(m, 0x41, check8(m));
        return;
    }
    arg_error(m, m->reg_class != RC_NONE);
    byte_range(m);
    put(m, 0xD3);
    m80_emit_byte(m, (uint8_t)m->val);
    want_byte_reg(m);
    arg_error(m, m->reg_num != REG_A);
    not_paren(m);
}

static void z_in(m80_t *m)
{
    want_byte_reg(m);
    not_paren(m);
    uint8_t r = check8(m);
    comma(m);
    operand(m);
    must_paren(m);
    if (m->reg_class == RC_BYTE) {
        arg_error(m, m->reg_num != 1);
        put(m, 0xED);
        put_mid(m, 0x40, r);
        return;
    }
    arg_error(m, m->reg_class != RC_NONE);
    put(m, 0xDB);
    arg_error(m, r != REG_A);
    byte_range(m);
    m80_emit_byte(m, (uint8_t)m->val);
}

static void z_ex(m80_t *m)
{
    want_pair(m);
    comma(m);
    if (is_af(m)) {
        not_paren(m);
        want_pair(m);
        arg_error(m, !is_af(m));
        put(m, 0x08);
    } else if (m->reg_num == 2) {
        not_paren(m);
        want_pair(m);
        arg_error(m, m->reg_class != RC_PAIR || m->reg_num != PAIR_HL);
        put(m, 0xEB);
    } else {
        arg_error(m, m->reg_num != PAIR_SP);
        must_paren(m);
        want_pair(m);
        not_paren(m);
        no_value(m);
        index_reg(m);
        arg_error(m, m->reg_num != PAIR_HL);
        put(m, 0xE3);
    }
}

static void z_bit(m80_t *m, uint8_t base)
{
    uint8_t a = m80_byte_value(m);
    arg_error(m, a > 7);
    base = (uint8_t)(base + ((a & 7) << 3));
    comma(m);
    operand(m);
    check8(m);
    low_operand(m, base, 1);
}

static void z_inc(m80_t *m, uint8_t base)
{
    operand(m);
    check8(m);
    arg_error(m, m->reg_class == RC_NONE);
    if (m->reg_class == RC_BYTE) {
        put_mid(m, base, m->reg_num & 7);
        return;
    }
    int ix = index_reg(m);
    if (m->reg_num == PAIR_HL && m->paren) {
        put_mid(m, base, 6);
        if (ix)
            m80_emit_byte(m, (uint8_t)m->val);
        return;
    }
    not_paren(m);
    put_mid(m, base == 0x05 ? 0x0B : 0x03, m->reg_num & 6);
}

static void z_alu(m80_t *m, uint8_t base)
{
    operand(m);
    if (m->reg_class == RC_NONE) {
        put(m, base + 0x46u);
        byte_range(m);
        m80_emit_byte(m, (uint8_t)m->val);
        return;
    }
    if (m->reg_class == RC_BYTE) {
        put(m, base + (m->reg_num & 7u));
        return;
    }
    int ix = index_reg(m);
    must_paren(m);
    arg_error(m, (m->reg_num & 7) != PAIR_HL);
    put(m, base + 6u);
    if (ix)
        m80_emit_byte(m, (uint8_t)m->val);
}

static void first_operand(m80_t *m)
{
    reg_operand(m);
    comma(m);
    not_paren(m);
}

static void alu_a(m80_t *m, uint8_t base)
{
    arg_error(m, m->reg_num != REG_A);
    z_alu(m, base);
}

/* [13A2] */
static void pair_operand(m80_t *m, uint8_t base)
{
    reg_operand(m);
    arg_error(m, m->reg_class != RC_PAIR || is_af(m));
    not_paren(m);
    put_mid(m, base, m->reg_num & 6);
}

static void z_adc(m80_t *m, uint8_t base)
{
    first_operand(m);
    if (m->reg_class == RC_BYTE) {
        alu_a(m, base);
        return;
    }
    arg_error(m, m->reg_class != RC_PAIR || m->reg_num != PAIR_HL);
    put(m, 0xED);
    pair_operand(m, (uint8_t)(0x42 + (((base ^ 0x10) >> 1) & 8)));
}

static void z_add(m80_t *m, uint8_t base)
{
    first_operand(m);
    if (m->reg_class == RC_BYTE) {
        alu_a(m, base);
        return;
    }
    if (m->reg_class != RC_INDEX) {
        arg_error(m, m->reg_num != PAIR_HL);
        pair_operand(m, 0x09);
        return;
    }
    uint8_t r = m->reg_num;
    index_prefix(m);
    want_pair(m);
    arg_error(m, is_af(m));
    not_paren(m);
    arg_error(m, m->reg_num == PAIR_HL);
    if (m->reg_class == RC_PAIR || m->reg_class == RC_NONE) {
        put_mid(m, 0x09, m->reg_num & 6);
    } else {
        arg_error(m, m->reg_num != r);
        put_mid(m, 0x09, PAIR_HL);
    }
}

/* LD (address),register */
static void ld_to_address(m80_t *m)
{
    uint16_t addr = m->val;
    swap_items(m);
    must_paren(m);
    uint8_t plain = m->ext_plain, mode = m->val_mode;
    comma(m);
    operand(m);
    not_paren(m);
    arg_error(m, m->reg_class == RC_NONE);
    if (m->reg_class < RC_PAIR) {
        arg_error(m, m->reg_num != REG_A);
        put(m, 0x32);
    } else if ((m->reg_num & 6) == PAIR_HL) {
        index_reg(m);
        put(m, 0x22);
    } else {
        put(m, 0xED);
        put_mid(m, 0x43, m->reg_num);
    }
    swap_items(m);
    m->val_mode = mode;
    m->ext_plain = plain;
    m80_emit_word(m, addr);
}

/* LD pair,... */
static void ld_pair(m80_t *m)
{
    uint8_t r = m->reg_num;
    comma(m);
    operand(m);
    if (m->reg_class >= RC_PAIR) {
        if (m->reg_class != RC_PAIR)
            index_prefix(m);
        arg_error(m, r != PAIR_SP);
        not_paren(m);
        arg_error(m, m->reg_num != PAIR_HL);
        put(m, 0xF9);
        return;
    }
    arg_error(m, m->reg_class != RC_NONE);
    if (!m->paren) {
        saved_prefix(m, r);
        put_mid(m, 0x01, r & 6);
    } else if ((r & 6) == PAIR_HL) {
        m->reg_num = r;
        if (r >= IX_BASE)
            index_prefix(m);
        put(m, 0x2A);
    } else {
        put(m, 0xED);
        put_mid(m, 0x4B, r & 6);
    }
    m80_emit_word(m, m->val);
}

/* LD register,... */
static void ld_reg(m80_t *m)
{
    uint8_t r = m->reg_num;
    not_paren(m);
    comma(m);
    operand(m);
    if (r >= 8) {                               /* LD I,A  LD R,A */
        arg_error(m, m->reg_class != RC_BYTE || m->reg_num != REG_A);
        put(m, 0xED);
        put_mid(m, 0x47, r & 1);
    } else if (m->reg_class == RC_NONE) {
        if (m->paren) {
            arg_error(m, r != REG_A);
            address(m, 0x3A);
        } else {
            byte_range(m);
            put_mid(m, 0x06, r);
            m80_emit_byte(m, (uint8_t)m->val);
        }
    } else if (m->reg_class == RC_BYTE && m->reg_num >= 8) {
        arg_error(m, r != REG_A);               /* LD A,I  LD A,R */
        put(m, 0xED);
        put_mid(m, 0x57, m->reg_num & 1);
    } else if (m->reg_class == RC_PAIR && m->reg_num < 4) {
        must_paren(m);
        arg_error(m, r != REG_A);
        put_mid(m, 0x0A, m->reg_num);
    } else {
        low_operand(m, (uint8_t)(0x40 + (r << 3)), 0);
    }
}

/* LD (HL),...  LD (IX+d),... */
static void ld_to_memory(m80_t *m)
{
    uint8_t r = m->reg_num, disp = (uint8_t)m->val, v;
    swap_items(m);
    comma(m);
    operand(m);
    not_paren(m);
    saved_prefix(m, r);
    if (m->reg_class != RC_NONE) {
        low_operand(m, 0x70, 0);
        swap_items(m);
        if (r >= IX_BASE)
            m80_emit_byte(m, disp);
        return;
    }
    v = (uint8_t)m->val;
    byte_range(m);
    not_paren(m);
    put(m, 0x36);
    swap_items(m);
    if (r >= IX_BASE)
        m80_emit_byte(m, disp);
    swap_items(m);
    m80_emit_byte(m, v);
}

static void z_ld(m80_t *m)
{
    operand(m);
    if (m->reg_class == RC_NONE) {
        ld_to_address(m);
    } else if (m->reg_class == RC_BYTE) {
        ld_reg(m);
    } else if (!m->paren) {
        ld_pair(m);
    } else if ((m->reg_num & 6) == PAIR_HL) {
        ld_to_memory(m);
    } else {
        uint8_t r = m->reg_num & 6;             /* LD (BC),A  LD (DE),A */
        arg_error(m, r > PAIR_HL);
        /* The comma is not checked here. */
        operand(m);
        not_paren(m);
        arg_error(m, m->reg_class != RC_BYTE || m->reg_num != REG_A);
        put_mid(m, 0x02, r);
    }
}

enum { Z_ALU, Z_BIT, Z_ADC, Z_ADD, Z_INC, Z_IM, Z_CALL, Z_RET, Z_JP, Z_JR,
       Z_ROT, Z_DJNZ, Z_RST, Z_IN, Z_OUT, Z_EX, Z_PUSH, Z_LD };

/* [0A84] Indexed by half the value in the mnemonic table. */
static const struct { uint8_t kind, base; } z80[] = {
    {Z_ADC, 0x88}, {Z_ADD, 0x80}, {Z_ALU, 0xA0}, {Z_BIT, 0x40},
    {Z_CALL, 0xCD}, {Z_ALU, 0xB8}, {Z_INC, 0x05}, {Z_DJNZ, 0x10},
    {Z_EX, 0}, {Z_IM, 0x46}, {Z_IN, 0}, {Z_INC, 0x04}, {Z_JP, 0xC3},
    {Z_JR, 0x18}, {Z_LD, 0}, {Z_ALU, 0xB0}, {Z_OUT, 0}, {Z_PUSH, 0xC1},
    {Z_PUSH, 0xC5}, {Z_BIT, 0x80}, {Z_RET, 0}, {Z_ROT, 0x10}, {Z_ROT, 0x00},
    {Z_ROT, 0x18}, {Z_ROT, 0x08}, {Z_RST, 0xC7}, {Z_ADC, 0x98},
    {Z_BIT, 0xC0}, {Z_ROT, 0x20}, {Z_ROT, 0x28}, {Z_ROT, 0x38},
    {Z_ALU, 0x90}, {Z_ALU, 0xA8},
};

static void z80_insn(m80_t *m, uint8_t code)
{
    uint8_t base = z80[code / 2].base;
    switch (z80[code / 2].kind) {
    case Z_ALU:  z_alu(m, base); break;
    case Z_BIT:  z_bit(m, base); break;
    case Z_ADC:  z_adc(m, base); break;
    case Z_ADD:  z_add(m, base); break;
    case Z_INC:  z_inc(m, base); break;
    case Z_IM:   z_im(m, base); break;
    case Z_CALL:
        if (cond_or_value(m))
            conditional(m, 0xC4);
        else
            address(m, base);
        break;
    case Z_RET:  z_ret(m); break;
    case Z_JP:   z_jp(m, base); break;
    case Z_JR:   z_jr(m, base); break;
    case Z_ROT:
        operand(m);
        check8(m);
        low_operand(m, base, 1);
        break;
    case Z_DJNZ:
        m80_value(m);
        relative(m, base);
        break;
    case Z_RST:  z_rst(m, base); break;
    case Z_IN:   z_in(m); break;
    case Z_OUT:  z_out(m); break;
    case Z_EX:   z_ex(m); break;
    case Z_PUSH: z_push(m, base); break;
    default:     z_ld(m); break;
    }
}

/* cls and code come from the mnemonic table. */
void m80_insn(m80_t *m, int cls, uint8_t code)
{
    uint8_t a;
    switch (cls) {
    case 14:                                    /* Z80 with ED prefix */
        put(m, 0xED);
        /* fall through */
    case 0:
    case 13:                                    /* one byte */
        put(m, code);
        m->lp++;
        break;
    case 1:                                     /* LDAX STAX */
        put_mid(m, code, m80_chk_bd(m, m80_byte_value(m)));
        break;
    case 2:                                     /* DAD PUSH ... */
        put_mid(m, code, m80_chk_pair(m, m80_byte_value(m)));
        break;
    case 3:                                     /* ADD CMP ... */
        put(m, code + (unsigned)m80_chk_reg(m, m80_byte_value(m)));
        break;
    case 4:                                     /* INR DCR RST */
        put_mid(m, code, m80_chk_reg(m, m80_byte_value(m)));
        break;
    case 5:                                     /* ADI IN ... */
        a = m80_byte_value(m);
        put(m, code);
        m80_emit_byte(m, a);
        break;
    case 6:                                     /* JMP LDA ... */
        m80_value(m);
        address(m, code);
        break;
    case 7:                                     /* MOV */
        code = (uint8_t)(code + (m80_chk_reg(m, m80_byte_value(m)) << 3));
        comma(m);
        code = (uint8_t)(code + m80_chk_reg(m, m80_byte_value(m)));
        arg_error(m, code == 0x76);
        put(m, code);
        break;
    case 8:                                     /* MVI */
        code = (uint8_t)(code + (m80_chk_reg(m, m80_byte_value(m)) << 3));
        comma(m);
        a = m80_byte_value(m);
        put(m, code);
        m80_emit_byte(m, a);
        break;
    case 9:                                     /* LXI */
        code = (uint8_t)(code + (m80_chk_pair(m, m80_byte_value(m)) << 3));
        comma(m);
        m80_value(m);
        address(m, code);
        break;
    default:
        z80_insn(m, code);
        break;
    }
}
