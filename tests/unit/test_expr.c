/* The expression evaluator. */
#include "macro80/m80.h"
#include "test_util.h"

static m80_t m;

static uint16_t eval(const char *text)
{
    snprintf((char *)m.line, sizeof m.line, "%s\r", text);
    m.lp = m.line;
    m80_clear_prefix(&m);
    m80_eval(&m);
    return m.val;
}

static char error(const char *text)
{
    eval(text);
    return (char)m.pfx[COL_ERR];
}

static void symbol(const char *name, uint8_t seg, uint16_t v)
{
    memset(m.tok + 1, ' ', TOK_MAX);
    m.tok[0] = (uint8_t)strlen(name);
    memcpy(m.tok + 1, name, strlen(name));
    symref_t s = m80_define(&m, 0);
    m.sym[s].cc2 = (uint8_t)(S2_KNOWN | seg);
    m.sym[s].value = v;
}

static void test_operators(void)
{
    CHECK_INT(eval("2+3*4"), 14);
    CHECK_INT(eval("(2+3)*4"), 20);
    CHECK_INT(eval("17 mod 5"), 2);
    CHECK_INT(eval("-7/2"), 0xFFFD);
    CHECK_INT(eval("1 shl 4 or 1"), 17);
    CHECK_INT(eval("8000h shr 15"), 1);
    CHECK_INT(eval("1 shl 16"), 0);
    CHECK_INT(eval("not 0"), 0xFFFF);
    CHECK_INT(eval("high 1234h"), 0x12);
    CHECK_INT(eval("low 1234h"), 0x34);
    CHECK_INT(eval("5 eq 5"), 0xFFFF);
    CHECK_INT(eval("1 gt 0ffffh"), 0);  /* comparisons are unsigned */
    CHECK_INT(error("2+3*4"), ' ');
}

static void test_numbers(void)
{
    CHECK_INT(eval("0ffh"), 255);
    CHECK_INT(eval("x'ff'"), 255);
    CHECK_INT(eval("377q"), 255);
    CHECK_INT(eval("377o"), 255);
    CHECK_INT(eval("101b"), 5);
    CHECK_INT(eval("99d"), 99);
    CHECK_INT(error("129q"), 'N');
    m.radix = 16;
    CHECK_INT(eval("10"), 16);
    m.radix = 10;
}

static void test_strings(void)
{
    CHECK_INT(eval("'a'"), 'a');
    CHECK_INT(eval("'ab'"), 'a' << 8 | 'b');
    CHECK_INT(eval("''''"), '\'');
    CHECK_INT(eval("\"'\""), '\'');
    CHECK_INT(eval("'a'+1"), 'b');
}

static void test_modes(void)
{
    symbol("C1", SEG_CODE, 10);
    symbol("C2", SEG_CODE, 30);
    symbol("D1", SEG_DATA, 5);
    CHECK_INT(eval("c1+5"), 15);
    CHECK_INT(m.mode & 3, SEG_CODE);
    CHECK_INT(eval("c2-c1"), 20);
    CHECK_INT(m.mode & 3, SEG_ABS);
    CHECK_INT(error("c2-c1"), ' ');
    CHECK_INT(error("c1-d1"), ' ');     /* left to the linker */
    CHECK_INT(error("c1 eq d1"), 'R');
}

static void test_errors(void)
{
    CHECK_INT(error("5 #"), 'O');
    CHECK_INT(error("(5"), 'O');
    CHECK_INT(error("none"), 'U');
    CHECK_INT(error("1/0"), 'O');
}

/* Every operator still pending fits, however long the line is. */
static void test_deep(void)
{
    char text[SRC_LEN + 1];
    memset(text, '(', SRC_LEN);
    text[SRC_LEN] = 0;
    CHECK_INT(error(text), 'O');
    memset(text, '-', SRC_LEN);
    eval(text);
}

int main(void)
{
    m80_init(&m);
    m.radix = 10;
    m.intel = 1;
    m80_load_registers(&m);
    test_operators();
    test_numbers();
    test_strings();
    test_modes();
    test_errors();
    test_deep();
    m80_free(&m);
    TEST_MAIN_RETURN();
}
