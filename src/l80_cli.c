/* Command line.
 *
 *   l80 [options] FILE...         host form
 *   l80 A,B,OUT/N/E               the original command
 *   l80                           prompt with * for original commands */
#include "macro80/l80.h"
#include "macro80/host.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* The word at 0006 of a large CP/M system. It changes the bytes that L80
 * leaves in DS areas, and the free memory that it reports. */
enum { DEFAULT_TOP = 0xF006 };

static void usage(FILE *f)
{
    fputs(
        "usage: l80 [options] FILE[.REL]...\n"
        "   or: l80 A,B,OUT/N/E           (the CP/M command)\n"
        "   or: l80                       (prompts for CP/M commands)\n"
        "  -o FILE     output file (default: the first file, as .COM)\n"
        "  -x          write Intel HEX, .HEX (/X)\n"
        "  -y          also write the symbols, .SYM (/Y)\n"
        "  -m          print a map (/M)\n"
        "  -p HEX      address of the files that follow (/P)\n"
        "  -d HEX      address of data and commons (/D)\n"
        "  -l LIB      search a library for undefined names (/S)\n"
        "  -e NAME     start at this public name (/E:NAME)\n"
        "  --top HEX   top of memory, the word at 0006 (default F006)\n", f);
}

/* ---- The original command ---- */

/* A switch, as /E or /P:100, at the end of an argument. */
static int has_switch(const char *a)
{
    const char *s = strrchr(a, '/');
    return s && s[1] && strchr("MGRSUXYEOHPDN", toupper((unsigned char)s[1])) &&
           (!s[2] || s[2] == ':');
}

static int is_command(int argc, char **argv)
{
    int found = 0;
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-')
            return 0;
        if (!strchr(argv[i], ',') && !has_switch(argv[i]))
            continue;
        FILE *fp = fopen(argv[i], "rb");
        if (fp)
            fclose(fp);
        else
            found = 1;
    }
    return found;
}

/* The prompt comes back until a command has /E or /G. */
static int prompt(l80_t *l)
{
    char buf[L80_LINE];
    int rc = 0;
    for (;;) {
        l80_puts(l, "\n*");
        fflush(stdout);
        if (!fgets(buf, sizeof buf, stdin))
            break;
        buf[strcspn(buf, "\r\n")] = 0;
        rc = l80_run_line(l, buf);
        if (rc == 0)
            return 0;
    }
    l80_newline(l);
    return rc < 0 ? 2 : 0;
}

static int command(l80_t *l, int argc, char **argv)
{
    size_t n = 1;
    for (int i = 1; i < argc; i++)
        n += strlen(argv[i]) + 1;
    char *text = calloc(n, 1);
    if (!text)
        abort();
    for (int i = 1; i < argc; i++) {
        strcat(text, argv[i]);
        strcat(text, " ");
    }
    l80_headline(l);
    int rc = l80_run_line(l, text);
    free(text);
    if (rc > 0)
        return prompt(l);
    if (rc < 0)
        l80_newline(l);
    return rc < 0 ? 2 : 0;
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

static void load_file(l80_t *l, const char *path, int search)
{
    free(l->in_path);
    l->in_path = host_base_len(path) == strlen(path)
                     ? host_with_ext(path, ".REL")
                     : host_copy(path, strlen(path));
    l80_open(l);
    if (setjmp(l->file_end))
        return;
    if (search)
        l80_search(l);
    else
        l80_load_all(l);
}

static int is_number_option(const char *a)
{
    return strcmp(a, "-p") == 0 || strcmp(a, "-d") == 0;
}

static int has_value(const char *a)
{
    return is_number_option(a) || strcmp(a, "-o") == 0 ||
           strcmp(a, "-l") == 0 || strcmp(a, "-e") == 0;
}

/* Set what holds for the whole link. Returns the first file, or NULL if the
 * arguments are wrong. */
static const char *read_options(l80_t *l, int argc, char **argv, int *opts)
{
    const char *first = NULL, *out = NULL;
    uint16_t v;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] != '-') {
            if (!first)
                first = a;
        } else if (has_value(a)) {
            if (++i >= argc || (is_number_option(a) && !hex(argv[i], &v)))
                return NULL;
            size_t n = strlen(argv[i]);
            if (a[1] == 'o') {
                out = argv[i];
            } else if (a[1] == 'e') {
                if (n == 0 || n > 6)
                    return NULL;
                l->start_name[0] = (uint8_t)n;
                for (size_t k = 0; k < n; k++)
                    l->start_name[k + 1] =
                        (uint8_t)toupper((unsigned char)argv[i][k]);
            }
        } else if (strcmp(a, "-x") == 0) {
            *opts |= OPT_HEX;
        } else if (strcmp(a, "-y") == 0) {
            *opts |= OPT_SYM;
        } else if (strcmp(a, "-m") == 0) {
            *opts |= OPT_MAP;
        } else {
            return NULL;
        }
    }
    if (first) {
        memcpy(l->out_name, "OUT     COM", 12);
        l->out_path = out ? host_copy(out, strlen(out))
                          : host_with_ext(first, *opts & OPT_HEX ? ".HEX"
                                                                 : ".COM");
    }
    return first;
}

static int host_form(l80_t *l, int argc, char **argv)
{
    int opts = 0;
    if (!read_options(l, argc, argv, &opts)) {
        usage(stderr);
        return 2;
    }
    if (setjmp(l->stop)) {
        l80_newline(l);
        return 2;
    }
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        uint16_t v;
        if (a[0] != '-') {
            load_file(l, a, 0);
        } else if (has_value(a)) {
            i++;
            if (a[1] == 'l')
                load_file(l, argv[i], 1);
            else if (is_number_option(a) && hex(argv[i], &v))
                l80_origin(l, a[1] == 'p', v);
        }
    }
    l->opts = (uint8_t)(opts & (OPT_HEX | OPT_SYM));
    if (opts & OPT_MAP)
        l80_report(l, 0);
    l->opts |= OPT_EXIT;
    l80_report(l, 1);           /* only counts the undefined names */
    l80_start_address(l);
    l80_finish(l);
    return l->undefined || l->warned;
}

int l80_main(int argc, char **argv)
{
    static l80_t l;
    uint16_t top = DEFAULT_TOP;
    int rc;

    if (argc > 1 && (strcmp(argv[1], "--help") == 0 ||
                     strcmp(argv[1], "-h") == 0)) {
        usage(stdout);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--version") == 0) {
        puts("l80 " L80_VERSION);
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--top") == 0) {
        if (argc < 3 || !hex(argv[2], &top) || top < 0x3400) {
            usage(stderr);
            return 2;
        }
        argv += 2;
        argc -= 2;
    }
    l80_init(&l, top);
    if (argc < 2) {
        l80_headline(&l);
        rc = prompt(&l);
    } else if (is_command(argc, argv)) {
        rc = command(&l, argc, argv);
    } else {
        rc = host_form(&l, argc, argv);
    }
    l80_free(&l);
    return rc;
}
