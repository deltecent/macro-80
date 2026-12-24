/* The original command, the console and the messages.
 *
 *   L80 [/switch]NAME[/switch...],...
 *
 * Each item, up to a comma, is read whole and then done. */
#include "macro80/l80.h"

#include <stdlib.h>
#include <string.h>

/* ---- Console ---- */

void l80_con(l80_t *l, uint8_t c)
{
    (void)l;
    c &= 0x7F;
    if (c != '\r')
        putchar(c);
}

void l80_puts(l80_t *l, const char *s)
{
    while (*s)
        l80_con(l, (uint8_t)*s++);
}

void l80_newline(l80_t *l)
{
    l80_con(l, '\n');
}

void l80_warn(l80_t *l, const char *s)
{
    l->warned = 1;
    l80_puts(l, s);
}

/* [0E27] In hex, or octal after /O. Returns the last digit. */
uint8_t l80_number(l80_t *l, uint16_t v)
{
    char text[8];
    snprintf(text, sizeof text, l->octal ? "%06o" : "%04X", (unsigned)v);
    l80_puts(l, text);
    return (uint8_t)text[strlen(text) - 1];
}

void l80_decimal(l80_t *l, uint16_t v)
{
    char text[8];
    snprintf(text, sizeof text, "%5u", (unsigned)v);
    l80_puts(l, text);
}

void l80_fail(l80_t *l, const char *msg)
{
    l80_puts(l, msg);
    l->hdr_open = 0;
    longjmp(l->stop, STOP_ERROR);
}

/* [0769] The name is cut after its first blank, but the blank is printed. */
void l80_missing(l80_t *l)
{
    l80_con(l, '?');
    if (l->in_path) {
        l80_puts(l, l->in_path);
    } else {
        for (int i = 0; i < 8; i++) {
            l80_con(l, (uint8_t)l->in_name[i]);
            if (l->in_name[i] <= ' ')
                break;
        }
    }
    l80_fail(l, l->hdr_open ? " not found, please create header file"
                            : " Not Found");
}

void l80_headline(l80_t *l)
{
    if (!l->headline)
        l80_puts(l, "\nLink-80  3.44  09-Dec-81  "
                    "Copyright (c) 1981 Microsoft\n");
    l->headline = 1;
}

/* ---- State ---- */

/* [0103] What /R does. */
void l80_reset(l80_t *l)
{
    uint16_t sym = (uint16_t)(l->top - 1 - 250);
    uint16_t fix = (uint16_t)(sym - 2048);
    for (int k = 0; k < 2; k++) {
        l->start[k] = l->end[k] = l->base;
        l->org[k] = l->mod[k] = 0x103;
    }
    l->start[AREA_FIX] = l->end[AREA_FIX] = fix;
    l->start[AREA_SYM] = l->end[AREA_SYM] = sym;
    l->seg[SEG_PROG] = l->seg[SEG_DATA] = l->base;
    l->exec = l->undefined = 0;
    l->undef_flag = l->loaded = l->opts = l->octal = 0;
    l->prog_only = l->split = 0;
    l->hdr[0] = l->hdr_seen = l->hdr_open = l->hdr_exec = 0;
    l->free_bytes = 0xFFFF;
    l->out_name[0] = 0;
}

void l80_init(l80_t *l, uint16_t top)
{
    memset(l, 0, sizeof *l);
    l->base = 0x2AD1;
    l->top = top;
    memset(l->module, ' ', 7);
    memset(l->in_name, ' ', 11);
    l80_reset(l);
}

void l80_free(l80_t *l)
{
    if (l->in)
        fclose(l->in);
    if (l->out)
        fclose(l->out);
    free(l->in_path);
    free(l->out_path);
    l->in = l->out = NULL;
    l->in_path = l->out_path = NULL;
}

/* ---- Scanning ---- */

/* [0383] Next character in upper case; stays at the end of the line. */
static uint8_t next(const uint8_t **p)
{
    uint8_t c;
    do
        c = *(*p)++ & 0x7F;
    while (c == ' ' || c == '\n');
    if (c >= 'a' - 1 && c <= 'z')
        c = (uint8_t)(c - 0x20);
    if (c == '\r')
        --*p;
    return c;
}

/* [109F] Count the characters of a name; *c is the one after it. */
static int name_length(const uint8_t **p, uint8_t *c)
{
    for (int n = 0;; n++) {
        *c = next(p);
        if (!(*c >= '0' && *c <= '9') && !(*c >= '@' && *c <= '_'))
            return n;
    }
}

/* [0683] A number in hex, or octal after /O. The characters from : to @ count
 * as digits 3 to 9, and a letter that is not a digit shifts the number. */
uint16_t l80_scan_number(const l80_t *l, const uint8_t **p)
{
    unsigned v = 0;
    uint8_t c;
    for (;;) {
        c = next(p);
        unsigned d = (unsigned)c - '0';
        if (c < '0')
            break;
        if (d >= 10)
            d -= 7;
        v <<= 3;
        if (d >= (l->octal ? 8 : 16))
            break;
        if (!l->octal)
            v <<= 1;
        v += d;
    }
    if (c != '\r')
        --*p;
    return (uint16_t)v;
}

static void copy_name(char *to, int n, const uint8_t *from)
{
    while (n-- > 0)
        *to++ = (char)next(&from);
}

/* [1002] [d:]name[.ext]. Returns the character after it, or -1 if the drive
 * is wrong. The drive is not used. */
int l80_scan_file(l80_t *l, const uint8_t **p)
{
    const uint8_t *from = *p;
    uint8_t c;
    int n = name_length(p, &c);
    if (c == ':') {
        c = next(&from);
        if (c > 'Z' || c < '@')
            return -1;
        from = *p;
        n = name_length(p, &c);
    }
    if (n > 11)
        n = 11;
    memset(l->in_name, ' ', 11);
    copy_name(l->in_name, n, from);
    l->have_file = (uint8_t)n;
    if (c == '.') {
        from = *p;
        n = name_length(p, &c);
        copy_name(l->in_name + 8, n > 3 ? 3 : n, from);
    } else if (l->in_name[8] == ' ') {
        memcpy(l->in_name + 8, "REL", 3);
    }
    return c;
}

/* ---- Switches ---- */

static _Noreturn void command_error(l80_t *l)
{
    l80_fail(l, "?Command Error");
}

/* [0236] /E:NAME and /G:NAME */
static void start_name(l80_t *l)
{
    const uint8_t *from = l->next;
    uint8_t c;
    int n = name_length(&l->next, &c);
    if (n == 0 || n > 6)
        command_error(l);
    l->start_name[0] = (uint8_t)n;
    copy_name((char *)l->start_name + 1, n, from);
    l->next = from;
    while (n-- > 0)
        next(&l->next);
}

/* [049A] /N: the item is the output file, not a module. */
static void output_file(l80_t *l)
{
    uint8_t c = next(&l->next);
    if (c == ':') {
        if (next(&l->next) != 'P')
            command_error(l);
        l->prog_only = 1;
    } else if (c != '\r') {
        l->next--;
    }
    l->have_file = 0;
    memcpy(l->out_name, l->in_name, sizeof l->out_name);
}

static void origin(l80_t *l, int prog)
{
    if (next(&l->next) != ':')
        command_error(l);
    l80_origin(l, prog, l80_scan_number(l, &l->next));
}

/* [01F3] After a slash. Returns the character after the switch. */
static uint8_t option(l80_t *l)
{
    uint8_t opt = 0;
    switch (next(&l->next)) {
    case 'M': opt = OPT_MAP; break;
    case 'G': opt = OPT_GO; break;
    case 'S': opt = OPT_SEARCH; break;
    case 'U': opt = OPT_UNDEF; break;
    case 'X': opt = OPT_HEX; break;
    case 'Y': opt = OPT_SYM; break;
    case 'E': opt = OPT_EXIT; break;
    case 'R': longjmp(l->stop, STOP_RESTART);
    case 'O': l->octal = 1; break;
    case 'H': l->octal = 0; break;
    case 'P': origin(l, 1); break;
    case 'D': origin(l, 0); break;
    case 'N': output_file(l); break;
    default:  command_error(l);
    }
    l->opts |= opt;
    uint8_t c = next(&l->next);
    if (c == ':') {
        if (!(opt & (OPT_GO | OPT_EXIT)))
            command_error(l);
        start_name(l);
        c = next(&l->next);
    }
    return c;
}

/* ---- Doing a command ---- */

/* [025D] Load or search the file of an item. */
static void do_item(l80_t *l)
{
    uint8_t opts = l->opts;
    if (l->have_file)
        l80_open(l);
    l->opts &= (uint8_t)~OPT_UNDEF;
    if ((opts & OPT_UNDEF) && !(opts & OPT_MAP) && !l->have_file) {
        l80_report(l, 1);
        return;
    }
    opts = l->opts;
    l->opts &= (uint8_t)~OPT_SEARCH;
    if (opts & OPT_SEARCH) {
        /* The original forgets the totals here, unless another switch is on.
         * The undefined names are then not counted either. */
        l->searched = l->opts;
        l80_search(l);
    } else if (l->have_file) {
        l->searched = 1;
        l80_load_all(l);
    }
}

/* Do a command line. Returns 1 to go on to the prompt, 0 after /E or /G, and
 * -1 after an error. */
int l80_run_line(l80_t *l, const char *text)
{
    switch (setjmp(l->stop)) {
    case 0:
        break;
    case STOP_RESTART:
        l80_reset(l);
        return 1;
    default:
        return -1;
    }
    size_t n = strlen(text);
    if (n > L80_LINE)
        n = L80_LINE;
    memcpy(l->line, text, n);
    l->line[n] = '\r';
    l->next = l->line;
    l->searched = 0;
    l->opts &= OPT_HEX | OPT_SYM;
    if (setjmp(l->file_end) == 0)
        goto first;
    for (;;) {                  /* comes back here after the end of a file */
        if ((*l->next & 0x7F) == '\r')
            break;
first:;
        int c = l80_scan_file(l, &l->next);
        while (c == '/')
            c = option(l);
        if (c != '\r' && c != ',')
            command_error(l);
        do_item(l);
    }

    uint8_t todo = l->opts;
    if (l->searched)
        todo = l80_report(l, !(todo & OPT_MAP));
    else if (todo & OPT_MAP)
        todo = l80_report(l, 0);
    if (!(todo & (OPT_GO | OPT_EXIT)))
        return 1;
    l80_start_address(l);
    if ((todo & OPT_GO) && !l->exec)
        l80_fail(l, "?No Start Address");
    l80_finish(l);
    if (todo & OPT_GO)
        l80_puts(l, "[Begin execution]\n");
    return 0;
}
