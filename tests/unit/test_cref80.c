/* CREF80: the command, the listing, and the host form. */
#include "macro80/cref80.h"
#include "test_tools.h"

static cref80_t c;

static void test_command(void)
{
    CHECK(cref80_parse_command(&c, "=foo"));
    CHECK_STR(c.src.path, "FOO.CRF");
    CHECK_STR(c.prn.path, "FOO.PRN");
    CHECK(cref80_parse_command(&c, "a.x/l = b.y/L/L"));
    CHECK_STR(c.prn.path, "A.X");
    CHECK_STR(c.src.path, "B.Y");
    CHECK(cref80_parse_command(&c, "x.=y."));
    CHECK_STR(c.prn.path, "X");
    CHECK_STR(c.src.path, "Y");
    CHECK(cref80_parse_command(&c, "TTY:=F"));
    CHECK_INT(c.prn.dev, DEV_CON);
    CHECK(cref80_parse_command(&c, "LST:=F/"));
    CHECK_INT(c.prn.dev, DEV_LST);
    static const char *const bad[] = {
        "", "F", "A,B=F", "=", "=F/C", "=F/LL", "1:=F", "RDR:=F", "=F=F", "/=F"
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        CHECK(!cref80_parse_command(&c, bad[i]));
    cref80_free(&c);
}

static void test_listing(void)
{
    put("a.crf", "\3one\r\n\1B\1A\3two\r\n\2AB\2A\3three\r\n");
    CHECK_INT(run(cref80_main, "a"), 0);
    CHECK_STR((char *)slurp("a.PRN"),
              "    1\tone\r\n    2\ttwo\r\n    3\tthree\r\n\r\n\f\r\n"
              "A\t    2\t    3#\r\nAB\t    3#\r\nB\t    2\r\n\f\r\n\x1A");
    CHECK_INT((long)length, 128);
    CHECK_INT(run(cref80_main, "-o x.lst a.crf"), 0);
    CHECK(exists("x.lst"));
    CHECK_INT(run(cref80_main, "-o - a"), 0);
    CHECK(said("AB\t    3#\n"));
    CHECK_INT(run(cref80_main, "Y=A"), 0);
    CHECK(exists("Y.PRN"));
}

/* 12 numbers in a line, but 11 in the first line of a page. */
static void test_layout(void)
{
    FILE *f = fopen("many.crf", "wb");
    if (!f)
        exit(3);
    for (int i = 0; i < 60; i++)
        for (int k = 0; k < 12; k++)
            fprintf(f, "\1S%02d", i);
    fputs("\3x\r\n", f);
    fclose(f);
    CHECK_INT(run(cref80_main, "many"), 0);
    const char *s = (char *)slurp("many.PRN"), *p = strchr(s, '\f');
    int lines = 0, pages = 0, wrapped = 0;
    for (; p && *p && *p != 0x1A; p++) {
        lines += *p == '\n';
        pages += *p == '\f';
        wrapped += *p == '\n' && p[1] == '\t';
    }
    CHECK_INT(pages, 3);
    CHECK_INT(wrapped, 1);
    CHECK_INT(lines, 64);
}

/* More symbols and uses than the original has memory for. */
static void test_large(void)
{
    FILE *f = fopen("large.crf", "wb");
    if (!f)
        exit(3);
    for (int i = 0; i < 20000; i++)
        fprintf(f, "\1N%05d\1ALL\3\r\n", i * 7919 % 20000);
    fclose(f);
    CHECK_INT(run(cref80_main, "-o - large"), 0);
    CHECK(said("ALL\t    1\t    2"));
    CHECK(said("N00000\t    1\n"));
    CHECK_INT(run(cref80_main, "large"), 0);
    CHECK(length > 0);
}

static void test_prompt(void)
{
    put("typed", "\nP=A\nbad\nQ=NONE\nTTY:=A\n");
    CHECK_INT(run(cref80_main, ""), 0);
    CHECK(exists("P.PRN"));
    CHECK(!exists("Q.PRN"));
    CHECK(said("*?Command error\n"));
    CHECK(said("*?File not found\n"));
    CHECK(said("AB\t    3#\n"));
    put("typed", "");
}

static void test_errors(void)
{
    CHECK_INT(run(cref80_main, "none"), 2);
    CHECK(said("?File not found"));
    CHECK(!exists("none.PRN"));
    CHECK_INT(run(cref80_main, "-o no/such/file a"), 2);
    CHECK(said("?Can't enter file"));
    CHECK_INT(run(cref80_main, "X=A/Q"), 2);
    CHECK(said("?Command error"));
    CHECK_INT(run_quietly(cref80_main, "a b"), 2);
    CHECK_INT(run_quietly(cref80_main, "-q a"), 2);
    CHECK_INT(run_quietly(cref80_main, "-o"), 2);
    CHECK_INT(run_quietly(cref80_main, "a.PRN"), 2);
    CHECK_INT(run_quietly(cref80_main, "-o a.crf a"), 2);
    CHECK_INT(run(cref80_main, "a"), 0);        /* the source is still there */
    CHECK_INT(run(cref80_main, "--help"), 0);
    CHECK(said("usage: cref80"));
    CHECK_INT(run(cref80_main, "--version"), 0);
    CHECK(said("cref80 " CREF80_VERSION));
}

int main(void)
{
    enter_folder();
    put("typed", "");
    test_command();
    test_listing();
    test_layout();
    test_large();
    test_prompt();
    test_errors();
    leave_folder();
    TEST_MAIN_RETURN();
}
