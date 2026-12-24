/* LIB80: lists, memory, the host form, the CP/M form and the prompt. */
#include "macro80/l80.h"
#include "macro80/lib80.h"
#include "test_tools.h"

static lib80_t l;

/* The entries that a list of modules makes, as "flags,offset,NAME;". */
static const char *entries(const char *text)
{
    static char out[256];
    uint16_t p = LIB_LINE;
    lib80_init(&l, 0xB906);
    if (setjmp(l.stop))
        return "error";
    l.list = LIB_HEAP;
    snprintf((char *)l.mem + LIB_LINE, 128, "%s\r", text);
    int after = lib80_scan_modules(&l, &p);
    char *q = out;
    for (uint16_t a = LIB_HEAP; a != l.list;) {
        int n = l.mem[a + 1];
        q += snprintf(q, (size_t)(out + sizeof out - q), "%02X,%d,%.*s;", 
                      (unsigned)l.mem[a], l.mem[a + 2], n,
                      (char *)l.mem + a + 3);
        a = (uint16_t)(a + 3 + n);
    }
    snprintf(q, (size_t)(out + sizeof out - q), "%c",
             after == '\r' ? '.' : after);
    return out;
}

static void test_modules(void)
{
    CHECK_STR(entries("sin>"), "00,0,SIN;.");
    CHECK_STR(entries("A, B+2 ,C-10>,"), "00,0,A;00,2,B;80,10,C;,");
    CHECK_STR(entries("A..B>"), "01,0,A;02,0,B;.");
    CHECK_STR(entries("..B-1>"), "01,0,;82,1,B;.");
    CHECK_STR(entries("A+1..>"), "01,1,A;02,0,;.");
    CHECK_STR(entries("+3>"), "00,3,;.");
    freopen("console", "wb", stdout);
    CHECK_STR(entries(">"), "error");
    CHECK_STR(entries("A.B>"), "error");
    CHECK_STR(entries("A"), "error");
    CHECK_STR(entries("A/Q>"), "error");
}

static uint16_t add(const char *name, uint8_t kind, int *old)
{
    uint16_t sym = 0;
    l.name[0] = (uint8_t)strlen(name);
    memcpy(l.name + 1, name, l.name[0]);
    *old = lib80_symbol(&l, kind, &sym);
    return sym;
}

static void test_symbols(void)
{
    int old;
    lib80_init(&l, 0xB906);
    CHECK_INT(l.top, 0xB906 - 300);
    if (setjmp(l.stop)) {
        CHECK(0);
        return;
    }
    l.number = 3;
    uint16_t a = add("ALPHA", 0, &old);     /* first names the module "3" */
    CHECK_INT(old, 0);
    CHECK_INT(l.mem[l.module], LSYM_MODULE + 1);
    CHECK_INT(l.mem[l.module - 5], '3');
    CHECK_INT(l.mem[a], 5);
    CHECK_INT(l.mem[a - 1], 3);
    CHECK_INT(l.mem[a - 5], 'A');
    CHECK_INT(l.mem[a - 9], 'A');
    uint16_t c = add("ALPHA", LSYM_COMMON, &old);
    CHECK_INT(old, 0);
    CHECK(c < a);
    CHECK_INT(add("ALPHA", 0, &old), a);
    CHECK_INT(old, 1);
}

static void test_room(void)
{
    lib80_init(&l, 0xB906);
    if (setjmp(l.stop)) {
        CHECK(0);
        return;
    }
    /* Modules at 2000 and 2010, and room for more from 2030. */
    l.heap = 0x2000;
    l.mem[0x2000] = 0x10;
    l.mem[0x2001] = 0x20;
    l.mem[0x2010] = 0x30;
    l.mem[0x2011] = 0x20;
    l.mem[0x2012] = 0xAA;
    l.heap_end = 0x2030;
    l.in_mem = 0x2015;
    l.first_kept = 1;
    lib80_make_room(&l, 0x2131);
    CHECK_INT(l.first_kept, 1);
    lib80_make_room(&l, 0x2130);
    CHECK_INT(l.first_kept, 2);
    CHECK_INT(l.heap_end, 0x2020);
    CHECK_INT(l.in_mem, 0x2005);
    CHECK_INT(l.mem[0x2000], 0x20);
    CHECK_INT(l.mem[0x2002], 0xAA);
}

/* ---- The program ---- */

static void make_files(void)
{
    put("typed", "");
    source("one", "\tname\t('ONE')\n\textrn\ttwo\none::\tcall\ttwo\n\tret\n"
                  "\tend\n");
    source("two", "\tname\t('TWO')\ntwo::\tret\n\tdseg\n\tds\t3\n\tend\n");
    source("main", "\textrn\tone\ns::\tcall\tone\n\tret\n\tend\ts\n");
    source("other", "\tname\t('OTHER')\nx::\tret\n\tend\n");
}

static void test_host_form(void)
{
    CHECK_INT(run(lib80_main, "-o lib one two.REL other"), 0);
    CHECK(exists("lib.REL"));
    CHECK_INT(run(l80_main, "-o main.com main -l lib"), 0);
    CHECK(memcmp(slurp("main.com"), "\xC3\x03\x01\xCD\x07\x01\xC9\xCD\x0E\x01"
                                    "\xC9", 11) == 0);

    CHECK_INT(run(lib80_main, "-l lib"), 0);
    CHECK(said("Module ONE\t of lib.REL"));
    CHECK(said("Length of Data area\t3\n"));
    CHECK(said("\nTWO\t0000'\tTWO\tONE\t\n"));

    CHECK_INT(run(lib80_main, "-u lib.REL"), 0);
    CHECK_INT(run(lib80_main, "-u lib<TWO,ONE>"), 1);
    CHECK(said("Unsatisfied external request(s):\nTWO"));

    CHECK_INT(run(lib80_main, "-o part.lib lib<other,ONE..TWO>"), 0);
    CHECK_INT(run(lib80_main, "-l -O part.lib"), 0);
    const char *all = (char *)slurp("console"), *first = strstr(all, "Module");
    CHECK(strncmp(first, "Module OTHER", 12) == 0);
    CHECK(strstr(all, "000001'") != NULL);

    /* The library can be one of its own inputs, and an error leaves it. */
    CHECK_INT(run(lib80_main, "-o part.lib part.lib main"), 0);
    CHECK_INT(run(lib80_main, "-l part.lib"), 0);
    CHECK(said("Module MAIN") && said("Module OTHER"));
    size_t before = (slurp("part.lib"), length);
    CHECK_INT(run(lib80_main, "-o part.lib one two<NONE>"), 2);
    CHECK(said("?Module name/number not found in file"));
    CHECK_INT((slurp("part.lib"), length), before);
    CHECK_INT(run(lib80_main, "-o new nofile"), 2);
    CHECK(said("?File not found") && !exists("new.REL"));
}

static void test_command_form(void)
{
    CHECK_INT(run(lib80_main, "ABC=ONE,TWO/E"), 0);
    CHECK(exists("ABC.REL") && !exists("ABC.LIB"));
    CHECK_INT(run(lib80_main, "ABC/L"), 0);
    CHECK(said("Module ONE\t of ABC     REL"));
    CHECK_INT(run(lib80_main, "ABC;X/L"), 2);
    CHECK(said("?Command error"));

    /* Without /E the library is not finished, and is empty. */
    CHECK_INT(run_quietly(lib80_main, "ABD=ONE"), 0);
    CHECK(exists("ABD.LIB"));
    CHECK_INT((slurp("ABD.LIB"), length), 0);
    CHECK(strstr((char *)slurp("usage"), "ABD.LIB was not finished") != NULL);

    put("typed", "XYZ=TWO\nONE/R\nXYZ<NO>/L\nXYZ/U\n");
    CHECK_INT(run(lib80_main, ""), 0);
    CHECK(said("?Module name/number") && said("TWO"));
    CHECK(exists("XYZ.REL"));
    put("typed", "A;\n");
    CHECK_INT(run(lib80_main, ""), 2);
    put("typed", "");
}

static void test_many(void)
{
    /* 256 modules in one file: refused in the host form. */
    FILE *f = fopen("many.REL", "wb");
    if (!f)
        exit(3);
    for (int i = 0; i < 256; i++)
        fwrite("\x9C\x00\x00\x00", 1, 4, f);    /* only ends of modules */
    fputc(0x9E, f);
    fclose(f);
    CHECK_INT(run(lib80_main, "-u many"), 2);
    CHECK(said("?More than 255 modules in file"));
}

static void test_usage(void)
{
    int rc[] = {
        run_quietly(lib80_main, "one"), run_quietly(lib80_main, "-o"),
        run_quietly(lib80_main, "-o x"), run_quietly(lib80_main, "-l -u one"),
        run_quietly(lib80_main, "-o x -l one"), run_quietly(lib80_main, "-q x"),
        run_quietly(lib80_main, "--top 100 -l one"),
    };
    int bad = 0;
    for (size_t i = 0; i < sizeof rc / sizeof *rc; i++)
        bad += rc[i] != 2;
    CHECK_INT(bad, 0);
    CHECK(strstr((char *)slurp("usage"), "usage: lib80") != NULL);
    CHECK_INT(run(lib80_main, "--help"), 0);
    CHECK(said("usage: lib80"));
    CHECK_INT(run(lib80_main, "--version"), 0);
    CHECK(said("lib80 " LIB80_VERSION));
}

int main(void)
{
    enter_folder();
    test_modules();
    test_symbols();
    test_room();
    make_files();
    test_host_form();
    test_command_form();
    test_many();
    test_usage();
    leave_folder();
    TEST_MAIN_RETURN();
}
