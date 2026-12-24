/* CREF80: cross-reference listings from M80's /C files.
 *
 *   cref80 [-o FILE] SOURCE       host form
 *   cref80 LISTING=SOURCE         the original command, if there is an =
 *   cref80                        prompt with * for original commands
 *
 * M80 puts control characters in front of each line of the listing: 1 and 2
 * start the name of a symbol that the line uses or defines, and 3 is the place
 * for the line number. 0 is the end. Numbers in brackets are addresses in
 * CREF80.COM. */
#include "macro80/cref80.h"
#include "macro80/host.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { CRF_END, CRF_USE, CRF_DEFINE, CRF_LINE };
enum { CTRL_Z = 0x1A, PAGE = 51, PER_LINE = 12, BUFFER = 512 };

/* ---- Output ---- */

static void fatal(cref80_t *c, const char *msg)
{
    puts(msg);
    longjmp(c->fatal, 1);
}

static void console(uint8_t ch)
{
    ch &= 0x7F;
    if (ch != '\r')
        putchar(ch);
}

/* [0FAA] The list device expands tabs. */
static void printer(cref80_t *c, uint8_t ch)
{
    ch &= 0x7F;
    if (ch == '\t') {
        do
            printer(c, ' ');
        while (c->lst_col & 7);
        return;
    }
    if (ch >= ' ')
        c->lst_col++;
    else if (ch == '\r' || ch == '\f')
        c->lst_col = 0;
    console(ch);
}

/* [0ECB] */
static void put(cref80_t *c, uint8_t ch)
{
    if (c->prn.dev == DEV_CON)
        console(ch);
    else if (c->prn.dev == DEV_LST)
        printer(c, ch);
    else if (!cpm_put(&c->out, ch & 0x7F))
        fatal(c, "DISK   FULL");
}

/* [021C] */
static void put_number(cref80_t *c, uint16_t n)
{
    char s[8];
    snprintf(s, sizeof s, "%5u", (unsigned)n);
    for (const char *p = s; *p; p++)
        put(c, (uint8_t)*p);
}

/* ---- Symbols ---- */

static void *grow(void *p, size_t used, size_t *cap, size_t size)
{
    if (used < *cap)
        return p;
    *cap = *cap ? *cap * 2 : 256;
    p = realloc(p, *cap * size);
    if (!p)
        abort();
    return p;
}

static int compare(const cref_symbol_t *a, const cref_symbol_t *b)
{
    int d = memcmp(a->name, b->name, a->len < b->len ? a->len : b->len);
    return d ? d : a->len - b->len;
}

/* [01CA] Add a use of the symbol in this line. */
static void add_use(cref80_t *c, const cref_symbol_t *name, int defined)
{
    size_t lo = 0, hi = c->nsymbols;
    int found = 0;
    while (lo < hi && !found) {
        size_t mid = (lo + hi) / 2;
        int d = compare(name, &c->symbols[mid]);
        if (d > 0)
            lo = mid + 1;
        else
            hi = mid;
        if (d == 0) {
            lo = mid;
            found = 1;
        }
    }
    c->uses = grow(c->uses, c->nuses, &c->uses_cap, sizeof *c->uses);
    size_t n = c->nuses++;
    c->uses[n] = (cref_use_t){0, c->line, (uint8_t)defined};
    if (found) {
        c->uses[c->symbols[lo].last].next = n;
        c->symbols[lo].last = n;
        return;
    }
    c->symbols = grow(c->symbols, c->nsymbols, &c->symbols_cap,
                      sizeof *c->symbols);
    cref_symbol_t *s = c->symbols + lo;
    memmove(s + 1, s, (c->nsymbols++ - lo) * sizeof *s);
    *s = *name;
    s->first = s->last = n;
}

/* ---- The listing ---- */

/* [0F59] The next character. The end of the file reads as ^Z. */
static int get(cref80_t *c)
{
    return c->pos < c->len ? c->data[c->pos++] : CTRL_Z;
}

/* [0160] Read a name. Return the character after it. */
static int get_name(cref80_t *c, int defined)
{
    cref_symbol_t s = {0};
    int ch;
    while ((ch = get(c)) >= ' ')
        if (s.len < CREF_NAME)
            s.name[s.len++] = (uint8_t)ch;
    if (s.len)
        add_use(c, &s, defined);
    return ch;
}

/* [011C] Copy the listing with line numbers, and collect the symbols. */
static void copy_listing(cref80_t *c)
{
    int ch = get(c);
    while (ch != CRF_END && ch != CTRL_Z) {
        if (ch == CRF_USE || ch == CRF_DEFINE) {
            ch = get_name(c, ch == CRF_DEFINE);
            if (ch != CTRL_Z)
                continue;       /* the original misses an end here */
        }
        if (ch == CRF_LINE) {
            put_number(c, c->line++);
            put(c, '\t');
        } else {
            put(c, (uint8_t)ch);
        }
        ch = get(c);
    }
}

static void new_line(cref80_t *c);

/* [038C] */
static void new_page(cref80_t *c)
{
    c->page_line = c->column = 1;
    new_line(c);
    put(c, '\f');
}

/* [039C] */
static void new_line(cref80_t *c)
{
    if (++c->page_line >= PAGE)
        new_page(c);
    put(c, '\r');
    put(c, '\n');
}

/* [0325] The table of symbols. */
static void put_table(cref80_t *c)
{
    new_page(c);
    for (size_t i = 0; i < c->nsymbols; i++) {
        const cref_symbol_t *s = &c->symbols[i];
        /* A new page sets the column to 1, so its first symbol has one number
         * less in the first line. */
        c->column = 0;
        new_line(c);
        for (int k = 0; k < s->len; k++)
            put(c, s->name[k]);
        for (size_t u = s->first; u; u = c->uses[u].next) {
            if (c->column >= PER_LINE) {        /* [03B2] */
                new_line(c);
                c->column = 0;
            }
            c->column++;
            put(c, '\t');
            put_number(c, c->uses[u].line);
            if (c->uses[u].defined)
                put(c, '#');
        }
    }
    new_page(c);
}

/* ---- Files ---- */

static void open_files(cref80_t *c)
{
    FILE *fp = c->src.dev ? stdin : host_open("", 0, c->src.path);
    if (fp)
        c->data = host_read_all(fp, &c->len);
    if (fp && fp != stdin)
        fclose(fp);
    if (!c->data)
        fatal(c, "?File not found");
    c->out.pos = 0;
    c->out.size = BUFFER;
    if (c->prn.dev)
        return;
    c->out.fp = fopen(c->prn.path, "wb");
    if (!c->out.fp)
        fatal(c, "?Can't enter file");
}

/* [0E30] */
static void close_files(cref80_t *c)
{
    if (c->prn.dev == DEV_CON)
        return;
    put(c, '\r');
    put(c, '\n');
    if (c->prn.dev == DEV_LST)
        put(c, '\f');
    else if (!cpm_finish(&c->out))
        fatal(c, "DISK   FULL");
}

int cref80_run(cref80_t *c)
{
    c->pos = c->len = 0;
    c->nsymbols = 0;
    c->nuses = 1;
    c->line = 1;
    c->lst_col = 0;
    if (setjmp(c->fatal)) {
        if (c->out.fp) {        /* the output is not complete */
            fclose(c->out.fp);
            c->out.fp = NULL;
            remove(c->prn.path);
        }
        free(c->data);
        c->data = NULL;
        return 2;
    }
    open_files(c);
    copy_listing(c);
    put_table(c);
    close_files(c);
    free(c->data);
    c->data = NULL;
    return 0;
}

void cref80_free(cref80_t *c)
{
    free(c->src.path);
    free(c->prn.path);
    free(c->symbols);
    free(c->uses);
    memset(c, 0, sizeof *c);
}

/* ---- The original command ---- */

/* [0B9E] A name with its switches. The only switch, /L, does nothing. */
static int file_name(cpm_scan_t *s)
{
    if (!cpm_file_name(s))
        return 0;
    while (s->c == '/') {
        if ((s->c = cpm_next(s)) != 'L')
            return 0;
        s->c = cpm_next(s);
    }
    return 1;
}

static void set_file(cpm_file_t *to, const cpm_file_t *from)
{
    free(to->path);
    *to = *from;
}

int cref80_parse_command(cref80_t *c, const char *text)
{
    cpm_scan_t s = {text, 0, 0, 0, {0}};

    if (!file_name(&s))
        return 0;
    cpm_extension(&s, "PRN");
    set_file(&c->prn, &s.f);
    if (s.c != '=')
        return 0;
    file_name(&s);              /* a / at the end does no harm */
    if (s.c != '\r')
        return 0;
    cpm_extension(&s, "CRF");
    if (!s.f.dev && s.f.name[0] == ' ')
        return 0;
    set_file(&c->src, &s.f);
    if (c->prn.name[0] == ' ')
        memcpy(c->prn.name, c->src.name, 8);
    cpm_set_path(&c->prn);
    cpm_set_path(&c->src);
    return 1;
}

static int run_command(cref80_t *c, const char *text)
{
    if (!cref80_parse_command(c, text)) {
        puts("?Command error");
        return 2;
    }
    return cref80_run(c);
}

static int prompt(cref80_t *c)
{
    char buf[256];
    int rc = 0;
    for (;;) {
        fputs("\n*", stdout);
        fflush(stdout);
        if (!fgets(buf, sizeof buf, stdin))
            break;
        buf[strcspn(buf, "\r\n")] = 0;
        if (buf[strspn(buf, " \t")])
            rc = run_command(c, buf);
    }
    putchar('\n');
    return rc;
}

/* ---- Host form ---- */

static void usage(FILE *f)
{
    fputs(
        "usage: cref80 [-o FILE] SOURCE[.CRF]\n"
        "   or: cref80 LISTING=SOURCE     (the CP/M command)\n"
        "   or: cref80                    (prompts for CP/M commands)\n"
        "  -o FILE   listing (default SOURCE.PRN); - is the console\n"
        "\"m80 -c\" makes the source file.\n", f);
}

/* Whether the listing would replace its source. */
static int same_file(const cref80_t *c)
{
    struct stat a, b;
    FILE *fp = host_open("", 0, c->src.path);
    if (!fp)
        return 0;
    int same = fstat(fileno(fp), &a) == 0 && stat(c->prn.path, &b) == 0 &&
               a.st_dev == b.st_dev && a.st_ino == b.st_ino;
    fclose(fp);
    return same;
}

static int host_form(cref80_t *c, int argc, char **argv)
{
    const char *src = NULL, *out = NULL;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "-o") == 0 && i + 1 < argc) {
            out = argv[++i];
        } else if (a[0] == '-' || src) {
            usage(stderr);
            return 2;
        } else {
            src = a;
        }
    }
    if (!src) {
        usage(stderr);
        return 2;
    }
    c->src.path = host_base_len(src) == strlen(src)
                      ? host_with_ext(src, ".CRF")
                      : host_copy(src, strlen(src));
    c->prn.path = out ? host_copy(out, strlen(out))
                      : host_with_ext(src, ".PRN");
    if (out && strcmp(out, "-") == 0)
        c->prn.dev = DEV_CON;
    if (!c->prn.dev && same_file(c)) {
        fputs("cref80: the listing would replace its source\n", stderr);
        return 2;
    }
    return cref80_run(c);
}

int cref80_main(int argc, char **argv)
{
    static cref80_t c;
    int rc, cpm = 0;

    if (argc == 2 && (strcmp(argv[1], "--help") == 0 ||
                      strcmp(argv[1], "-h") == 0)) {
        usage(stdout);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        puts("cref80 " CREF80_VERSION);
        return 0;
    }
    for (int i = 1; i < argc; i++)
        cpm = cpm || strchr(argv[i], '=');
    if (argc < 2) {
        rc = prompt(&c);
    } else if (cpm) {
        char *text = cpm_command(argc, argv);
        rc = run_command(&c, text);
        free(text);
    } else {
        rc = host_form(&c, argc, argv);
    }
    cref80_free(&c);
    return rc;
}
