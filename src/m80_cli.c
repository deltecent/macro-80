/* Command line.
 *
 *   m80 [options] SOURCE          host form
 *   m80 OBJ,PRN=SOURCE/SWITCHES   the original command, if there is an =
 *   m80                           prompt with * for original commands */
#include "macro80/m80.h"
#include "macro80/host.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* ---- The original command ---- */

/* A name with its switches. */
static int file_name(m80_t *m, cpm_scan_t *s)
{
    m80_switches_t *sw = &m->sw;
    if (!cpm_file_name(s))
        return 0;
    while (s->c == '/') {
        switch (s->c = cpm_next(s)) {
        case 'L': sw->list = 1; break;
        case 'N': break;                /* accepted, does nothing */
        case 'O': sw->octal = 1; break;
        case 'R': sw->rel = 1; break;
        case 'C': sw->cref = sw->list = 1; break;
        case 'M': sw->init_ds = 1; break;
        case 'I': sw->intel = 1; break;
        case 'X': sw->no_false = 0xFF; break;
        case 'Z': sw->intel = 0; break;
        case 'P': sw->pages++; break;
        default:  return 0;
        }
        s->c = cpm_next(s);
    }
    return 1;
}

/* [4758] 0 if the command is wrong. */
int m80_parse_command(m80_t *m, const char *text)
{
    cpm_scan_t s = {text, 0, 0, 0, {0}};
    int no_obj, no_prn, prn_drive;

    memset(&m->sw, 0, sizeof m->sw);
    m->sw.pages = 1;
    m->sw.intel = 1;
    if (!file_name(m, &s))
        return 0;
    cpm_extension(&s, "REL");
    no_obj = s.f.name[0] == ' ';
    m->obj = s.f;
    cpm_no_name(&s);
    m->sw.rel = 1;
    if (s.c == ',') {
        m->sw.rel = !no_obj;
        if (!file_name(m, &s))
            return 0;
    }
    cpm_extension(&s, m->sw.cref ? "CRF" : "PRN");
    no_prn = s.f.name[0] == ' ';
    prn_drive = s.drive;
    m->prn = s.f;
    if (s.c != '=')
        return 0;
    file_name(m, &s);              /* a / at the end does no harm */
    if (s.c != '\r')
        return 0;
    cpm_extension(&s, "MAC");
    if (!s.f.dev && s.f.name[0] == ' ')
        return 0;
    m->src = s.f;
    if (no_obj)
        memcpy(m->obj.name, m->src.name, 8);
    if (m->sw.cref)
        memcpy(m->prn.name + 8, "CRF", 3);
    if (no_prn)
        memcpy(m->prn.name, m->src.name, 8);
    if (!no_prn || prn_drive)
        m->sw.list = 1;
    cpm_set_path(&m->obj);
    cpm_set_path(&m->prn);
    cpm_set_path(&m->src);
    return 1;
}

static int run_command(m80_t *m, const char *text)
{
    if (!m80_parse_command(m, text)) {
        puts("?Command error");
        return 2;
    }
    return m80_assemble(m);
}

/* ---- Host form ---- */

static void usage(FILE *f)
{
    fputs(
        "usage: m80 [options] SOURCE[.MAC]\n"
        "   or: m80 OBJ,PRN=SOURCE/SWITCHES   (the CP/M command)\n"
        "   or: m80                           (prompts for CP/M commands)\n"
        "  -o FILE   object file (default SOURCE.REL)\n"
        "  -n        no object file\n"
        "  -l        write a listing, SOURCE.PRN\n"
        "  -L FILE   write a listing to FILE; - is the console\n"
        "  -c        listing with cross-reference data, SOURCE.CRF\n"
        "  -8        start with 8080 mnemonics (/I, the default)\n"
        "  -z        start with Z80 mnemonics (/Z)\n"
        "  -O        octal listing (/O)\n"
        "  -x        do not list false conditionals (/X)\n"
        "  -m        fill DS areas with zeros (/M)\n"
        "  -p        another 256 bytes of stack for macros (/P)\n"
        "  -I DIR    also look for INCLUDE files in DIR\n", f);
}

static int host_form(m80_t *m, int argc, char **argv)
{
    const char *src = NULL, *obj = NULL, *prn = NULL;

    m->sw.rel = 1;
    m->sw.pages = 1;
    m->sw.intel = 1;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] != '-' || !a[1]) {
            if (src) {
                fputs("m80: more than one source file\n", stderr);
                return 2;
            }
            src = a;
            continue;
        }
        if (strcmp(a, "--help") == 0) {
            usage(stdout);
            return 0;
        }
        if (strcmp(a, "--version") == 0) {
            puts("m80 " M80_VERSION);
            return 0;
        }
        if (a[1] && a[2])
            goto bad;
        switch (a[1]) {
        case 'n': m->sw.rel = 0; break;
        case 'l': m->sw.list = 1; break;
        case 'c': m->sw.cref = m->sw.list = 1; break;
        case '8': m->sw.intel = 1; break;
        case 'z': m->sw.intel = 0; break;
        case 'O': m->sw.octal = 1; break;
        case 'x': m->sw.no_false = 0xFF; break;
        case 'm': m->sw.init_ds = 1; break;
        case 'p': m->sw.pages++; break;
        case 'h': usage(stdout); return 0;
        case 'o':
        case 'L':
        case 'I':
            if (++i >= argc)
                goto bad;
            if (a[1] == 'o') {
                obj = argv[i];
            } else if (a[1] == 'L') {
                prn = argv[i];
                m->sw.list = 1;
            } else if (m->nincdir < sizeof m->incdir / sizeof m->incdir[0]) {
                m->incdir[m->nincdir++] = argv[i];
            }
            break;
        default:
            goto bad;
        }
    }
    if (!src)
        goto bad;

    m->src.path = host_base_len(src) == strlen(src) ? host_with_ext(src, ".MAC")
                                               : host_copy(src, strlen(src));
    m->obj.path = obj ? host_copy(obj, strlen(obj)) : host_with_ext(src, ".REL");
    if (prn && strcmp(prn, "-") == 0)
        m->prn.dev = DEV_CON;
    m->prn.path = prn ? host_copy(prn, strlen(prn))
                      : host_with_ext(src, m->sw.cref ? ".CRF" : ".PRN");
    const char *base = strrchr(src, '/');
    base = base ? base + 1 : src;
    size_t n = host_base_len(base);
    memset(m->src.name, ' ', 11);
    for (size_t i = 0; i < n && i < 8; i++)
        m->src.name[i] = (char)toupper((unsigned char)base[i]);
    return m80_assemble(m);

bad:
    usage(stderr);
    return 2;
}

static int prompt(m80_t *m)
{
    static cpm_out_t prn, rel;  /* old contents fill the last records */
    char buf[256];
    int rc = 0;
    for (;;) {
        fputs("\n*", stdout);
        fflush(stdout);
        if (!fgets(buf, sizeof buf, stdin))
            break;
        buf[strcspn(buf, "\r\n")] = 0;
        if (!buf[strspn(buf, " \t")])
            continue;
        m80_init(m);
        m->prn_out = prn;
        m->rel_out = rel;
        rc = run_command(m, buf);
        prn = m->prn_out;
        rel = m->rel_out;
        m80_free(m);
    }
    putchar('\n');
    return rc;
}

int m80_main(int argc, char **argv)
{
    static m80_t m;
    int rc, cpm = 0;

    if (argc < 2)
        return prompt(&m);
    m80_init(&m);
    for (int i = 1; i < argc; i++)
        cpm = cpm || strchr(argv[i], '=');
    if (cpm) {
        char *text = cpm_command(argc, argv);
        rc = run_command(&m, text);
        free(text);
    } else {
        rc = host_form(&m, argc, argv);
    }
    m80_free(&m);
    return rc;
}
