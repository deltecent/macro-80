/* What M80 and CREF80 share: names in a command, and buffered output. */
#include "macro80/cpm.h"
#include "macro80/host.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

enum { RECORD = 128, CTRL_Z = 0x1A };

/* ---- Names. Addresses are those in M80. ---- */

char cpm_next(cpm_scan_t *s)
{
    while (*s->p == ' ' || *s->p == '\t')
        s->p++;
    return *s->p ? (char)toupper((unsigned char)*s->p++) : '\r';
}

/* [4A2A] Letters and digits, ended by s->c. */
static size_t word(cpm_scan_t *s, char *buf, size_t max)
{
    size_t n = 0;
    while (isalnum((unsigned char)(s->c = cpm_next(s))))
        if (n < max)
            buf[n++] = s->c;
    buf[n] = 0;
    return n;
}

void cpm_no_name(cpm_scan_t *s)
{
    memset(&s->f, 0, sizeof s->f);
    memset(s->f.name, ' ', 11);
    s->drive = 0;
}

/* [48E1] */
int cpm_file_name(cpm_scan_t *s)
{
    char w[12];
    cpm_no_name(s);
    size_t n = word(s, w, 11);
    while (s->c == ':' && n == 0)
        n = word(s, w, 11);
    if (s->c == ':') {
        if (strncmp(w, "TTY", 3) == 0)
            s->f.dev = DEV_CON;
        else if (strncmp(w, "LST", 3) == 0)
            s->f.dev = DEV_LST;
        else if (n > 1 || !isalpha((unsigned char)w[0]))
            return 0;
        s->drive = 1;
        n = word(s, w, 11);
    }
    memcpy(s->f.name, w, n);
    s->dot = s->c == '.';
    if (s->dot) {
        n = word(s, w, 3);
        memcpy(s->f.name + 8, w, n);
    }
    return 1;
}

void cpm_extension(cpm_scan_t *s, const char *ext)
{
    if (!s->dot && s->f.name[8] == ' ')
        memcpy(s->f.name + 8, ext, 3);
}

void cpm_set_path(cpm_file_t *f)
{
    char b[16];
    size_t n = 0;
    for (int i = 0; i < 8 && f->name[i] != ' '; i++)
        b[n++] = f->name[i];
    if (f->name[8] != ' ')
        b[n++] = '.';
    for (int i = 8; i < 11 && f->name[i] != ' '; i++)
        b[n++] = f->name[i];
    free(f->path);
    f->path = host_copy(b, n);
}

char *cpm_command(int argc, char **argv)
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
    return text;
}

/* ---- Output ---- */

static int write_out(cpm_out_t *o, size_t n)
{
    int ok = !o->fp || fwrite(o->buf, 1, n, o->fp) == n;
    o->pos = 0;
    return ok;
}

int cpm_put(cpm_out_t *o, uint8_t c)
{
    int ok = o->pos < o->size || write_out(o, o->size);
    o->buf[o->pos++] = c;
    return ok;
}

int cpm_finish(cpm_out_t *o)
{
    if (!o->fp)
        return 1;
    int ok = cpm_put(o, CTRL_Z) &&
             write_out(o, (o->pos + RECORD - 1) / RECORD * RECORD);
    if (!ok)
        return 0;
    FILE *fp = o->fp;
    o->fp = NULL;
    return fclose(fp) == 0;
}
