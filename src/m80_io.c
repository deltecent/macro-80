/* Files and console. */
#include "macro80/m80.h"
#include "macro80/host.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* ---- Console ---- */

void m80_con(m80_t *m, uint8_t c)
{
    (void)m;
    c &= 0x7F;
    if (c != CH_CR)
        putchar(c);
}

void m80_con_str(m80_t *m, const char *s)
{
    while (*s)
        m80_con(m, (uint8_t)*s++);
}

static void fatal(m80_t *m, const char *msg)
{
    m80_con_str(m, msg);
    m80_con_str(m, "\r\n");
    longjmp(m->fatal, 2);
}

/* ---- Output ---- */

static void put(m80_t *m, cpm_out_t *o, uint8_t c)
{
    if (!cpm_put(o, c))
        fatal(m, "DISK   FULL");
}

static void finish(m80_t *m, cpm_out_t *o)
{
    if (!cpm_finish(o))
        fatal(m, "DISK   FULL");
}

/* The list device expands tabs. */
static void printer(m80_t *m, uint8_t c)
{
    if (c == CH_TAB) {
        do
            printer(m, ' ');
        while (m->lst_col & 7);
        return;
    }
    if (c >= ' ')
        m->lst_col++;
    else if (c == CH_CR || c == CH_FF)
        m->lst_col = 0;
    m80_con(m, c);
}

void m80_prn(m80_t *m, uint8_t c)
{
    if (!m->sw.list)
        return;
    c &= 0x7F;
    if (m->prn.dev == DEV_CON)
        m80_con(m, c);
    else if (m->prn.dev == DEV_LST)
        printer(m, c);
    else
        put(m, &m->prn_out, c);
}

void m80_rel_put(m80_t *m, uint8_t c)
{
    if (!m->sw.rel)
        return;
    if (m->obj.dev)
        m80_con(m, c);
    else
        put(m, &m->rel_out, c);
}

/* ---- Input ---- */

/* Text with bare line feeds gets the CR LF line ends that CP/M expects. A last
 * line without an end gets one too, unless ^Z marks a CP/M file: the original
 * ignores such a line. */
static int normalize(m80_in_t *in)
{
    size_t end = in->len, lf = 0;
    uint8_t *eof = memchr(in->data, CH_EOF, in->len);
    if (eof)
        end = (size_t)(eof - in->data);
    in->len = end;
    int crs = memchr(in->data, CH_CR, end) != NULL;
    for (size_t i = 0; i < end; i++)
        lf += in->data[i] == CH_LF;
    int tail = !eof && end > 0 && in->data[end - 1] != CH_LF &&
               in->data[end - 1] != CH_CR;
    if (crs && !tail)
        return 1;
    uint8_t *p = malloc(end + lf + 3);
    if (!p)
        return 0;
    size_t n = 0;
    for (size_t i = 0; i < end; i++) {
        if (in->data[i] == CH_LF && !crs)
            p[n++] = CH_CR;
        p[n++] = in->data[i];
    }
    if (tail) {
        p[n++] = CH_CR;
        p[n++] = CH_LF;
    }
    free(in->data);
    in->data = p;
    in->len = n;
    return 1;
}

static int load(m80_in_t *in, FILE *fp)
{
    in->pos = 0;
    in->data = host_read_all(fp, &in->len);
    return in->data && normalize(in);
}

static int get(m80_in_t *in, uint8_t *c)
{
    if (in->pos >= in->len)
        return 0;
    *c = in->data[in->pos++];
    return 1;
}

int m80_read(m80_t *m, uint8_t *c)
{
    return get(&m->in, c);
}

int m80_include_read(m80_t *m, uint8_t *c)
{
    return get(&m->inc, c);
}

/* ---- Finding files ---- */

static FILE *search(const m80_t *m, const char *name)
{
    if (name[0] == '/')
        return host_open("", 0, name);
    const char *src = m->src.path ? m->src.path : "";
    const char *slash = strrchr(src, '/');
    FILE *fp = host_open(src, slash ? (size_t)(slash - src) + 1 : 0, name);
    if (!fp && slash)
        fp = host_open("", 0, name);
    for (size_t i = 0; i < m->nincdir && !fp; i++) {
        char dir[1024];
        int n = snprintf(dir, sizeof dir, "%s/", m->incdir[i]);
        if (n > 0 && n < (int)sizeof dir)
            fp = host_open(dir, (size_t)n, name);
    }
    return fp;
}

/* Take the name as typed if there is such a file, then as CP/M reads it:
 * no drive, 8 characters, and an extension of 3 that defaults to MAC. */
int m80_include(m80_t *m, const uint8_t *text)
{
    char name[SRC_LEN + 8], cpm[16];
    size_t n = 0, k = 0;
    FILE *fp;

    while (text[n] > ' ' && n < SRC_LEN) {
        name[n] = (char)text[n];
        n++;
    }
    name[n] = 0;
    if (!n)
        return 0;
    fp = search(m, name);
    if (!fp) {
        const char *p = name[1] == ':' ? name + 2 : name;
        while (*p && *p != '.' && k < 8)
            cpm[k++] = *p++;
        while (*p && *p != '.')
            p++;
        cpm[k++] = '.';
        p = *p ? p + 1 : "MAC";
        for (int i = 0; i < 3 && *p; i++)
            cpm[k++] = *p++;
        cpm[k] = 0;
        fp = search(m, cpm);
    }
    if (!fp)
        return 0;
    free(m->inc.data);
    m->inc.data = NULL;
    int ok = load(&m->inc, fp);
    fclose(fp);
    return ok;
}

/* ---- Opening and closing ---- */

static void create(m80_t *m, cpm_out_t *o, const cpm_file_t *f, int on,
                   size_t size)
{
    o->fp = NULL;
    o->pos = 0;
    o->size = size;
    if (!on || f->dev)
        return;
    o->fp = fopen(f->path, "wb");
    if (!o->fp)
        fatal(m, "?Can't enter file");
}

int m80_open_files(m80_t *m)
{
    if (m->src.dev) {
        if (!load(&m->in, stdin))
            fatal(m, "?File not found");
    } else {
        FILE *fp = host_open("", 0, m->src.path);
        int ok = fp && load(&m->in, fp);
        if (fp)
            fclose(fp);
        if (!ok)
            fatal(m, "?File not found");
    }
    create(m, &m->prn_out, &m->prn, m->sw.list, 512);
    create(m, &m->rel_out, &m->obj, m->sw.rel, 256);
    return 1;
}

void m80_rewind(m80_t *m)
{
    m->in.pos = 0;
}

void m80_close_files(m80_t *m)
{
    if (m->sw.list && m->prn.dev != DEV_CON) {
        m80_prn(m, CH_CR);
        m80_prn(m, CH_LF);
        if (m->prn.dev == DEV_LST)
            m80_prn(m, CH_FF);
        else
            finish(m, &m->prn_out);
    }
    finish(m, &m->rel_out);
}

/* After a fatal error the output is incomplete, so remove it. */
void m80_abandon_files(m80_t *m)
{
    if (m->prn_out.fp) {
        fclose(m->prn_out.fp);
        remove(m->prn.path);
    }
    if (m->rel_out.fp) {
        fclose(m->rel_out.fp);
        remove(m->obj.path);
    }
    m->prn_out.fp = m->rel_out.fp = NULL;
}
