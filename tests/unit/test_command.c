/* The CP/M command: object,listing=source/switches. */
#include "macro80/m80.h"
#include "test_util.h"

static m80_t m;

static int parse(const char *text)
{
    m80_free(&m);
    m80_init(&m);
    return m80_parse_command(&m, text);
}

static void test_names(void)
{
    CHECK(parse("=foo"));
    CHECK_STR(m.src.path, "FOO.MAC");
    CHECK_STR(m.obj.path, "FOO.REL");
    CHECK_INT(m.sw.rel, 1);
    CHECK_INT(m.sw.list, 0);

    CHECK(parse("a.x,b.y=c.z"));
    CHECK_STR(m.obj.path, "A.X");
    CHECK_STR(m.prn.path, "B.Y");
    CHECK_STR(m.src.path, "C.Z");
    CHECK_INT(m.sw.list != 0, 1);

    CHECK(parse("LONGNAME1=F"));
    CHECK_STR(m.obj.path, "LONGNAME.1");
    CHECK(parse("=F."));
    CHECK_STR(m.src.path, "F");
}

static void test_missing_names(void)
{
    CHECK(parse(",=F"));
    CHECK_INT(m.sw.rel, 0);
    CHECK_INT(m.sw.list, 0);
    CHECK(parse(",=F/R"));
    CHECK_INT(m.sw.rel != 0, 1);
    CHECK(parse(",A:=F"));              /* a drive asks for a listing */
    CHECK_INT(m.sw.list != 0, 1);
    CHECK_STR(m.prn.path, "F.PRN");
}

static void test_devices(void)
{
    CHECK(parse(",TTY:=F"));
    CHECK_INT(m.prn.dev, 0xFF);
    CHECK(parse(",LST:=F"));
    CHECK_INT(m.prn.dev, 0xFE);
    CHECK(parse(",TTYX:=F"));
    CHECK_INT(m.prn.dev, 0xFF);
    CHECK(!parse("RDR:=F"));
    CHECK(!parse("CON:=F"));
    CHECK(!parse("A:B:F=F"));
    CHECK(!parse("1:F=F"));
}

static void test_switches(void)
{
    CHECK(parse("=F/L/O/X/M/Z/P/P"));
    CHECK_INT(m.sw.list != 0, 1);
    CHECK_INT(m.sw.octal != 0, 1);
    CHECK_INT(m.sw.no_false != 0, 1);
    CHECK_INT(m.sw.init_ds != 0, 1);
    CHECK_INT(m.sw.intel, 0);
    CHECK_INT(m.sw.pages, 3);
    CHECK(parse("=F/C"));
    CHECK_STR(m.prn.path, "F.CRF");
    CHECK(parse("=F/"));
    CHECK(!parse("=F/Q"));
    CHECK(!parse("=F/LO"));
}

static void test_errors(void)
{
    static const char *const bad[] = {
        "", "F", "F,F", "F,F _ F", "F,F,F=F", "=", ",=", "F,F=", "F=F=F",
        "=F,F", "F-X=F", "=F;X", "=/L", "F,F==F"
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK(!parse(bad[i]));
}

int main(void)
{
    m80_init(&m);
    test_names();
    test_missing_names();
    test_devices();
    test_switches();
    test_errors();
    m80_free(&m);
    TEST_MAIN_RETURN();
}
