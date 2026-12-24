/* The host command line and host text files. */
#include "macro80/m80.h"
#include "test_util.h"

#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static void put(const char *name, const char *text)
{
    FILE *f = fopen(name, "wb");
    if (!f || fputs(text, f) < 0 || fclose(f) != 0)
        exit(3);
}

static char *slurp(const char *name)
{
    static char buf[65536];
    FILE *f = fopen(name, "rb");
    size_t n = f ? fread(buf, 1, sizeof buf - 1, f) : 0;
    buf[n] = 0;
    if (f)
        fclose(f);
    return buf;
}

static int exists(const char *name)
{
    return access(name, F_OK) == 0;
}

static long size(const char *name)
{
    struct stat st;
    return stat(name, &st) == 0 ? (long)st.st_size : -1;
}

/* Run m80 with up to 5 arguments; the console goes to the file "console". */
static int run(const char *a, const char *b, const char *c, const char *d,
               const char *e)
{
    const char *list[] = {"m80", a, b, c, d, e, NULL};
    char *argv[7];
    int argc = 0;
    while (list[argc]) {
        argv[argc] = strdup(list[argc]);
        argc++;
    }
    argv[argc] = NULL;
    if (!freopen("console", "wb", stdout))
        exit(3);
    int rc = m80_main(argc, argv);
    fflush(stdout);
    for (int i = 0; i < argc; i++)
        free(argv[i]);
    return rc;
}
#define RUN1(a) run(a, NULL, NULL, NULL, NULL)
#define RUN2(a, b) run(a, b, NULL, NULL, NULL)
#define RUN3(a, b, c) run(a, b, c, NULL, NULL)

static void test_outputs(void)
{
    put("prog.mac", "\tnop\n\tend\n");
    CHECK_INT(RUN1("prog"), 0);
    CHECK(exists("prog.REL") && !exists("prog.PRN"));
    CHECK(strstr(slurp("console"), "No Fatal error(s)") != NULL);
    CHECK_INT(RUN2("-l", "prog.mac"), 0);
    CHECK(exists("prog.PRN"));
    CHECK_INT(RUN3("-o", "out.rel", "prog"), 0);
    CHECK(exists("out.rel"));
    CHECK_INT(RUN3("-L", "out.lst", "prog"), 0);
    CHECK(strstr(slurp("out.lst"), "\tnop") != NULL);
    CHECK_INT(RUN2("-c", "prog"), 0);
    CHECK(exists("prog.CRF"));
    CHECK_INT(RUN3("-L", "-", "prog"), 0);
    CHECK(strstr(slurp("console"), "PAGE") != NULL);

    remove("prog.REL");
    CHECK_INT(RUN2("-n", "prog"), 0);
    CHECK(!exists("prog.REL"));
}

static void test_switches(void)
{
    put("z.mac", "\tld\ta,5\n\tend\n");
    CHECK_INT(RUN1("z"), 1);
    CHECK_INT(RUN2("-z", "z"), 0);
    CHECK_INT(run("-z", "-8", "z", NULL, NULL), 1);

    put("o.mac", "\tdb\t255\n\tif\t0\n\thlt\n\tendif\n\tds\t2\n\tend\n");
    CHECK_INT(run("-l", "-O", "-x", "-m", "o"), 0);
    CHECK(strstr(slurp("o.PRN"), "377") != NULL);
    CHECK(strstr(slurp("o.PRN"), "hlt") == NULL);

    /* -m shows only in the object file. */
    put("m.mac", "\tds\t200\n\tend\n");
    CHECK_INT(RUN1("m"), 0);
    CHECK_INT(size("m.REL"), 128);
    CHECK_INT(RUN2("-m", "m"), 0);
    CHECK_INT(size("m.REL"), 256);

    /* -p lets macros nest deeper. */
    put("p.mac", "n\tdefl\t0\nm\tmacro\nn\tdefl\tn+1\n\tif\tn lt 80\n\tm\n"
                 "\tendif\n\tendm\n\tm\n\tend\n");
    int a = RUN1("p");
    int b = RUN2("-p", "p");
    CHECK_INT(a, 2);
    CHECK_INT(b, 0);
}

static void test_text(void)
{
    /* All of these are the same program. */
    static const char *const text[] = {
        "\tnop\n\thlt\n", "\tnop\r\n\thlt\r\n", "\tnop\n\thlt",
        "\tnop\r\n\thlt\r\n\x1a garbage"
    };
    static char first[65536];
    for (size_t i = 0; i < sizeof text / sizeof text[0]; i++) {
        put("t.mac", text[i]);
        CHECK_INT(RUN2("-l", "t"), 0);
        if (i == 0)
            strcpy(first, slurp("t.PRN"));
        CHECK_STR(slurp("t.PRN"), first);
    }
    CHECK(strstr(first, "0001'   76") != NULL);
}

static void test_include(void)
{
    mkdir("inc", 0777);
    mkdir("src", 0777);
    put("inc/defs.lib", "k\tequ\t5\n");
    put("src/near.mac", "j\tequ\t6\n");
    put("src/main.mac",
        "\tinclude\tDEFS.LIB\n\tinclude\tnear\n\tmvi\ta,j-k\n\tend\n");
    CHECK_INT(RUN1("src/main"), 1);
    CHECK_INT(RUN3("-I", "inc", "src/main"), 0);
    CHECK(exists("src/main.REL"));
    put("src/path.mac", "\tinclude\t../inc/defs.lib\n\tmvi\ta,k\n\tend\n");
    CHECK_INT(RUN1("src/path"), 0);
    put("src/drive.mac", "\tinclude\tb:near.mac\n\tmvi\ta,j\n\tend\n");
    CHECK_INT(RUN1("src/drive"), 0);
}

static void test_failures_(void)
{
    CHECK_INT(RUN1("none"), 2);
    CHECK(strstr(slurp("console"), "?File not found") != NULL);
    CHECK_INT(RUN1("=none"), 2);
    CHECK_INT(RUN3("-o", "nodir/x.rel", "prog"), 2);
    CHECK_INT(RUN1("--version"), 0);
    CHECK(strstr(slurp("console"), M80_VERSION) != NULL);
    CHECK_INT(RUN1("--help"), 0);

    /* The usage text and messages go to stderr. */
    fflush(stderr);
    int saved = dup(2);
    if (!freopen("errors", "wb", stderr))
        exit(3);
    int a = RUN1("-q"), b = RUN2("prog", "z"), c = RUN1("-o"), d = RUN1("-l");
    fflush(stderr);
    dup2(saved, 2);
    close(saved);
    CHECK_INT(a, 2);
    CHECK_INT(b, 2);
    CHECK_INT(c, 2);
    CHECK_INT(d, 2);
}

/* The original writes nothing useful after a fatal error; ours removes it. */
static void test_abandon(void)
{
    put("deep.mac", "m\tmacro\n\tm\n\tendm\n\tm\n\tend\n");
    CHECK_INT(RUN2("-l", "deep"), 2);
    CHECK(!exists("deep.REL") && !exists("deep.PRN"));
}

/* The original never ends when a quote follows a comma at the end of a line. */
static void test_quote(void)
{
    put("q.mac", "\tdb\t1,'\n\tdb\t1,\"\n\tend\n");
    CHECK_INT(RUN1("q"), 1);
    CHECK(strstr(slurp("console"), "2 Fatal error(s)") != NULL);
}

int main(void)
{
    char dir[] = "/tmp/m80-test-XXXXXX", cmd[64];
    if (!mkdtemp(dir) || chdir(dir) != 0)
        return 3;
    test_outputs();
    test_switches();
    test_text();
    test_include();
    test_failures_();
    test_abandon();
    test_quote();
    if (chdir("/") == 0) {
        snprintf(cmd, sizeof cmd, "rm -r %s", dir);
        if (system(cmd) != 0)
            fprintf(stderr, "could not remove %s\n", dir);
    }
    TEST_MAIN_RETURN();
}
