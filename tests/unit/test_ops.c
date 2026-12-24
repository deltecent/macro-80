/* The mnemonic table. */
#include "macro80/m80.h"
#include "test_util.h"

static m80_t m;

static const m80_op_t *look(const char *name, int intel)
{
    m.tok[0] = (uint8_t)strlen(name);
    memcpy(m.tok + 1, name, strlen(name));
    m.intel = (uint8_t)intel;
    return m80_lookup_op(&m);
}

int main(void)
{
    /* The same word can be an instruction in both modes. */
    CHECK_INT(look("ADD", 1)->val, 0x80);
    CHECK_INT(look("ADD", 0)->idx, 10);
    CHECK_INT(look("CPI", 1)->val, 0xFE);
    CHECK_INT(look("CPI", 0)->val, 0xA1);
    /* One mode only. */
    CHECK(look("MVI", 1) && !look("MVI", 0));
    CHECK(look("LD", 0) && !look("LD", 1));
    /* SET is an instruction in Z80 mode and a pseudo-op in 8080 mode. */
    CHECK_INT(look("SET", 1)->pseudo != 0, 1);
    CHECK_INT(look("SET", 0)->pseudo, 0);
    /* Pseudo-ops work in both. */
    CHECK(look(".PHASE", 0) == look(".PHASE", 1));
    CHECK(!look("MV", 1) && !look("MVIX", 1) && !look("", 1));
    TEST_MAIN_RETURN();
}
