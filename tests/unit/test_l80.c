/* L80: the command scanner, the memory areas, expressions, and the host
 * command line with its exit status. */
#include "macro80/l80.h"
#include "test_tools.h"

#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

int m80_main(int argc, char **argv);     /* m80.h does not go with l80.h */

static l80_t l;

/* ---- Scanner ---- */

static int scan(const char *text)
{
    const uint8_t *p = (const uint8_t *)text;
    return l80_scan_file(&l, &p);
}

static uint16_t number(const char *text, uint8_t octal)
{
    const uint8_t *p = (const uint8_t *)text;
    l.octal = octal;
    return l80_scan_number(&l, &p);
}

static void test_scanner(void)
{
    char path[16];
    l80_init(&l, 0xB906);
    CHECK_INT(scan("prog,x\r"), ',');
    CHECK_STR(l.in_name, "PROG    REL");
    l80_name_path(l.in_name, path);
    CHECK_STR(path, "PROG.REL");
    CHECK_INT(scan("b:a b.com/n\r"), '/');
    CHECK_STR(l.in_name, "AB      COM");
    CHECK_INT(scan("longername1\r"), '\r');
    CHECK_STR(l.in_name, "LONGERNAME1");
    CHECK_INT(scan("\r"), '\r');
    CHECK_INT(l.have_file, 0);
    CHECK_INT(scan("1:x\r"), -1);

    CHECK_INT(number("100,", 0), 0x100);
    CHECK_INT(number("ffff\r", 0), 0xFFFF);
    CHECK_INT(number("12345\r", 0), 0x2345);
    CHECK_INT(number("777\r", 1), 0777);
    CHECK_INT(number("\r", 0), 0);
}

/* ---- Areas ---- */

static void test_areas(void)
{
    l80_init(&l, 0xB906);
    CHECK_INT(l.start[AREA_DATA], 0x2AD1);
    CHECK_INT(l.start[AREA_SYM], 0xB906 - 251);
    l80_divide(&l);
    uint16_t at = l.start[AREA_PROG];
    CHECK(at > l.end[AREA_DATA] && at < l.start[AREA_FIX]);

    /* Data past the start of the program: the program moves up whole. */
    l80_grow(&l, AREA_PROG, (uint16_t)(at + 3));
    memcpy(l.mem + at, "\x01\x02\x03", 3);
    l80_grow(&l, AREA_DATA, (uint16_t)(at + 100));
    CHECK(l.start[AREA_PROG] > at + 100);
    CHECK_INT(l.seg[SEG_PROG], l.start[AREA_PROG]);
    CHECK_INT(l80_amount(&l, AREA_PROG), 3);
    CHECK(memcmp(l.mem + l.start[AREA_PROG], "\x01\x02\x03", 3) == 0);

    /* Buffer and target addresses. */
    l80_init(&l, 0xB906);
    l80_grow(&l, AREA_DATA, (uint16_t)(l.base + 16));
    uint16_t v = (uint16_t)(l.base + 5);
    l.mode = SEG_DATA;
    CHECK_INT(l80_to_target(&l, &v), 0);
    CHECK_INT(v, 0x108);
    CHECK_INT(l80_to_buffer(&l, v), l.base + 5);

    if (setjmp(l.stop) == 0) {
        l80_grow(&l, AREA_DATA, 0xF000);
        CHECK_INT(0, 1);        /* there must be an error */
    }
}

/* ---- Symbols ---- */

static uint16_t symbol(uint8_t type, const char *name, int *is_new)
{
    uint16_t s;
    l.item[0] = (uint8_t)strlen(name);
    memcpy(l.item + 1, name, strlen(name));
    *is_new = l80_symbol(&l, type, &s, NULL);
    return s;
}

static void test_symbols(void)
{
    int is_new;
    uint16_t v;
    l80_init(&l, 0xB906);
    uint16_t a = symbol(0, "SUB", &is_new);
    CHECK_INT(is_new, 1);
    uint16_t c = symbol(SYM_COMMON, "SUB", &is_new);
    CHECK_INT(is_new, 1);
    CHECK(a != c);
    CHECK_INT(symbol(0, "SUB", &is_new), a);
    CHECK_INT(is_new, 0);
    symbol(0, "SU", &is_new);
    CHECK_INT(is_new, 1);
    l80_set_value(&l, a, 0x1234);
    CHECK_INT(l80_value(&l, a), 0x1234);
    CHECK_INT(l80_next_symbol(&l, a), c);
    a = symbol(0, "$MEMRY", &is_new);
    l80_set_value(&l, a, 0x1234);
    CHECK(!l80_find_public(&l, "$MEMRY", &v));
    l.mem[a] |= SYM_PUBLIC;
    CHECK(l80_find_public(&l, "$MEMRY", &v));
    CHECK_INT(v, 0x1234);
}

/* ---- Host command line ---- */

static void make_files(void)
{
    put("typed", "");
    source("main", "\textrn\tsub\nstart::\tcall\tsub\n\tret\n\tend\tstart\n");
    source("sub", "sub::\tmvi\ta,7\n\tret\n\tend\n");
    source("other", "\tpublic\tsub\nsub:\tret\n\tend\n");
    source("data", "\tdseg\n\tdb\t55h\n\tcseg\nd::\tret\n\tend\td\n");
    source("expr", "\textrn\tfour,zero\ne::\tdw\t3*four,four*3+1,four mod zero,-four\n"
                   "\tdb\tlow (four-5),high (four-5)\n\tend\te\n");
    source("four", "four\tequ\t4\nzero\tequ\t0\n\tpublic\tfour,zero\n\tend\n");
}

static void test_host_form(void)
{
    CHECK_INT(run(l80_main, "main sub"), 0);
    uint8_t *p = slurp("main.COM");
    CHECK_INT(length % 128, 0);
    CHECK(memcmp(p, "\xC3\x03\x01\xCD\x07\x01\xC9\x3E\x07\xC9", 10) == 0);

    CHECK_INT(run(l80_main, "-o out.bin -p 100 -y -m main.REL sub"), 0);
    CHECK(memcmp(slurp("out.bin"), "\xCD\x04\x01\xC9", 4) == 0);
    CHECK(exists("out.SYM"));
    CHECK(said("SUB") && said("START"));

    CHECK_INT(run(l80_main, "-x main sub"), 0);
    CHECK_INT(slurp("main.HEX")[0], ':');

    CHECK_INT(run(l80_main, "-o lib.com main -l sub"), 0);
    CHECK_INT(run(l80_main, "-o two.com -p 100 -d 200 data"), 0);
    p = slurp("two.com");
    CHECK_INT(p[0], 0xC9);
    CHECK_INT(p[0x100], 0x55);

    CHECK_INT(run(l80_main, "-o e.com -p 100 -e sub main sub"), 0);
    CHECK(said("[0104"));
    CHECK_INT(run(l80_main, "--top 6006 -o t.com main sub"), 0);
}

static void test_expressions(void)
{
    CHECK_INT(run(l80_main, "-p 100 expr four"), 0);
    uint8_t *p = slurp("expr.COM");
    /* M80 loses the external in four*3+1, so that is 1. */
    CHECK(memcmp(p, "\x0C\x00\x01\x00\x00\x00\xFC\xFF\xFF\xFF", 10) == 0);
}

static void test_status(void)
{
    /* Undefined names and warnings give 1, but the file is written. */
    CHECK_INT(run(l80_main, "-o u.com main"), 1);
    CHECK(exists("u.com") && said("SUB"));
    CHECK_INT(run(l80_main, "-o w.com main sub other"), 1);
    CHECK(said("%Mult. Def. Global SUB"));

    /* Errors give 2 and no file. */
    CHECK_INT(run(l80_main, "-o n.com nofile"), 2);
    CHECK(said("Not Found") && !exists("n.com"));
    CHECK_INT(run(l80_main, "-o n.com -e nope main sub"), 2);
    CHECK(said("undefined") && !exists("n.com"));
    CHECK_INT(run(l80_main, "-o no/such/dir.com main sub"), 2);
    put("junk.rel", "");
    CHECK_INT(run(l80_main, "-o n.com junk.rel"), 2);
    CHECK(!exists("n.com"));
}

static void test_command_form(void)
{
    CHECK_INT(run(l80_main, "main,sub,cpm/n/e"), 0);
    CHECK(exists("CPM.COM") && said("Link-80"));
    CHECK_INT(run(l80_main, "nofile,sub,cpm/n/e"), 2);
    CHECK_INT(run(l80_main, "main,sub/q"), 2);
    CHECK(said("?Command Error"));

    /* Without /E the prompt takes over. */
    put("typed", "sub\nkeep/n/e\n");
    CHECK_INT(run(l80_main, "main,"), 0);
    CHECK(exists("KEEP.COM") && said("*"));
    put("typed", "main,sub,typed/n/e\n");
    CHECK_INT(run(l80_main, ""), 0);
    CHECK(exists("TYPED.COM"));
    put("typed", "");
}

static void test_usage(void)
{
    int rc[] = {
        run_quietly(l80_main, "-o x"), run_quietly(l80_main, "-p xyz main"),
        run_quietly(l80_main, "-p 10000 main"), run_quietly(l80_main, "-e toolong main"),
        run_quietly(l80_main, "-q main"), run_quietly(l80_main, "main -o"),
        run_quietly(l80_main, "--top 100 main"), run_quietly(l80_main, "--top"),
    };
    size_t n = sizeof rc / sizeof *rc;
    int bad = 0;
    for (size_t i = 0; i < n; i++)
        bad += rc[i] != 2;
    CHECK_INT(bad, 0);
    CHECK(strstr((char *)slurp("usage"), "usage: l80") != NULL);
    CHECK_INT(run(l80_main, "--help"), 0);
    CHECK(said("usage: l80"));
    CHECK_INT(run(l80_main, "--version"), 0);
    CHECK(said("l80 " L80_VERSION));
}

int main(void)
{
    enter_folder();
    test_scanner();
    test_areas();
    test_symbols();
    make_files();
    test_host_form();
    test_expressions();
    test_status();
    test_command_form();
    test_usage();
    leave_folder();
    TEST_MAIN_RETURN();
}
