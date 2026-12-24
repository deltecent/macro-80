/* Command line.
 *
 *   lib80 [options] FILE...       host form
 *   lib80 NEW=A,B<MOD>/E          the original command
 *   lib80                         prompt with * for original commands */
#include "macro80/lib80.h"
#include "macro80/host.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* The word at 0006 of a large CP/M system, as in l80. */
enum { DEFAULT_TOP = 0xF006 };

static void usage(FILE *f)
{
    fputs(
        "usage: lib80 [options] FILE[.REL]['<MODULES>']...\n"
        "   or: lib80 NEW=A,B<MOD>/E     (the CP/M command)\n"
        "   or: lib80                    (prompts for CP/M commands)\n"
        "  -o FILE     make a library, FILE[.REL], of the modules\n"
        "  -l          list the modules and their symbols (/L)\n"
        "  -u          list names that one search leaves undefined (/U)\n"
        "  -O          octal listing (/O)\n"
        "  --top HEX   top of memory, the word at 0006 (default F006)\n"
        "MODULES is a list as MOD1,MOD2+1,FIRST..LAST,..LAST,FIRST..\n", f);
}

/* ---- The original command ---- */

static int has_switch(const char *a)
{
    const char *s = strrchr(a, '/');
    return s && isalpha((unsigned char)s[1]) && !s[2];
}

static int is_command(int argc, char **argv)
{
    int found = 0;
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-')
            return 0;
        size_t n = strcspn(argv[i], "<");
        if (n == strcspn(argv[i], "<=,") && !has_switch(argv[i]))
            continue;
        FILE *fp = fopen(argv[i], "rb");
        if (fp)
            fclose(fp);
        else
            found = 1;
    }
    return found;
}

/* The prompt comes back until a command has /E. */
static int prompt(lib80_t *l)
{
    char buf[256];
    int rc = 0;
    for (;;) {
        lib80_puts(l, "\n*");
        fflush(stdout);
        if (!fgets(buf, sizeof buf, stdin))
            break;
        buf[strcspn(buf, "\r\n")] = 0;
        rc = lib80_run_line(l, buf);
        if (rc == 0)
            return 0;
    }
    lib80_newline(l);
    return rc < 0 ? 2 : 0;
}

static int command(lib80_t *l, int argc, char **argv)
{
    char text[LIB_RECORD + 1] = "";
    for (int i = 1; i < argc; i++) {
        if (strlen(text) + strlen(argv[i]) + 1 >= sizeof text) {
            fputs("lib80: the command is longer than 127 characters\n",
                  stderr);
            return 2;
        }
        strcat(text, argv[i]);
        strcat(text, " ");
    }
    return lib80_run_line(l, text) < 0 ? 2 : 0;
}

/* ---- Host form ---- */

static int hex(const char *s, uint16_t *v)
{
    char *end;
    unsigned long n = strtoul(s, &end, 16);
    if (!isxdigit((unsigned char)*s) || n > 0xFFFF)
        return 0;
    if (*end == 'h' || *end == 'H')
        end++;
    *v = (uint16_t)n;
    return !*end;
}

/* Put "FILE<MODULES>" in the list. The file gets a number for a name, and its
 * path goes to paths. */
static void add_file(lib80_t *l, const char *arg, char **paths, int number)
{
    size_t n = strlen(arg), text = n;
    if (n && arg[n - 1] == '>')
        text = strcspn(arg, "<");
    char *path = host_copy(arg, text);
    paths[number] = host_base_len(path) == strlen(path)
                        ? host_with_ext(path, ".REL")
                        : host_copy(path, strlen(path));
    free(path);

    char name[16];
    snprintf(name, sizeof name, "@%010d", number);
    l->mem[l->list] = LIB_FILE;
    l->mem[l->list + 1] = 11;
    l->mem[l->list + 2] = 0;
    memcpy(l->mem + l->list + 3, name, 11);
    lib80_need(l, (uint16_t)(l->list + 14));
    l->have_file = 1;
    if (text == n) {
        lib80_all_modules(l);
        return;
    }
    uint16_t p = LIB_TEXT;
    n -= text;
    if (n >= LIB_TEXT_SIZE || strchr(arg + text, '/') ||
        strpbrk(arg + text, "\r\n"))
        lib80_fail(l, "Command error");
    memcpy(l->mem + LIB_TEXT, arg + text, n);
    l->mem[LIB_TEXT + n] = '\r';
    p++;                                /* the < */
    if (lib80_scan_modules(l, &p) != '\r')
        lib80_fail(l, "Command error");
}

static int host_form(lib80_t *l, int argc, char **argv)
{
    const char *out = NULL;
    int files = 0;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] != '-') {
            files++;
        } else if (strcmp(a, "-o") == 0 && i + 1 < argc) {
            out = argv[++i];
        } else if (strcmp(a, "-l") == 0) {
            l->opts |= LIB_LIST;
        } else if (strcmp(a, "-u") == 0) {
            l->opts |= LIB_UNDEF;
        } else if (strcmp(a, "-O") == 0) {
            l->octal = 1;
        } else {
            files = 0;
            break;
        }
    }
    if (!files || (out != NULL) + !!(l->opts & LIB_LIST) +
                          !!(l->opts & LIB_UNDEF) != 1) {
        usage(stderr);
        return 2;
    }

    char **volatile paths = calloc((size_t)files, sizeof *paths);
    char *volatile out_path = NULL;
    volatile int rc = 2;
    if (!paths)
        abort();
    if (setjmp(l->stop) == 0) {
        l->paths = (const char *const *)paths;
        lib80_no_library(l);
        for (int i = 1, k = 0; i < argc; i++) {
            if (strcmp(argv[i], "-o") == 0)
                i++;
            else if (argv[i][0] != '-')
                add_file(l, argv[i], paths, k++);
        }
        lib80_begin(l);
        if (out)
            out_path = host_base_len(out) == strlen(out)
                           ? host_with_ext(out, ".REL")
                           : host_copy(out, strlen(out));
        l->out_path = out_path;
        l->out_count = 0xF8;
        lib80_run(l);
        if (out) {
            lib80_create_path(l);
            lib80_finish(l);
        }
        rc = l->undefined != 0;
    }
    for (int i = 0; i < files; i++)
        free(paths[i]);
    free(paths);
    l->paths = NULL;
    lib80_free(l);
    free(out_path);
    l->out_path = NULL;
    return rc;
}

int lib80_main(int argc, char **argv)
{
    static lib80_t l;
    uint16_t top = DEFAULT_TOP;
    int rc;

    if (argc > 1 && (strcmp(argv[1], "--help") == 0 ||
                     strcmp(argv[1], "-h") == 0)) {
        usage(stdout);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--version") == 0) {
        puts("lib80 " LIB80_VERSION);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--top") == 0) {
        if (argc < 3 || !hex(argv[2], &top) || top < 0x1600) {
            usage(stderr);
            return 2;
        }
        argv += 2;
        argc -= 2;
    }
    lib80_init(&l, top);
    if (argc < 2)
        rc = prompt(&l);
    else if (is_command(argc, argv))
        rc = command(&l, argc, argv);
    else
        rc = host_form(&l, argc, argv);
    lib80_free(&l);
    return rc;
}
