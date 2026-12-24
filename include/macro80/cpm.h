/* What M80 and CREF80 share: names in a command, and buffered output. */
#ifndef MACRO80_CPM_H
#define MACRO80_CPM_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

enum { DEV_CON = 0xFF, DEV_LST = 0xFE };

typedef struct {
    uint8_t  dev;               /* 0 file, FF console, FE list device */
    char     name[12];          /* 8 + 3 characters, blank padded */
    char    *path;              /* host path */
} cpm_file_t;

/* A command being read. Start with p at the text. */
typedef struct {
    const char *p;
    char        c;              /* delimiter */
    int         dot;            /* an extension was given */
    int         drive;          /* a drive or device was given */
    cpm_file_t  f;
} cpm_scan_t;

/* The next character that is not blank, in upper case; CR at the end. */
char cpm_next(cpm_scan_t *s);

/* Read [d:]name[.ext] into s->f, up to s->c. A drive only counts as given.
 * 0 if it is wrong. */
int  cpm_file_name(cpm_scan_t *s);
void cpm_no_name(cpm_scan_t *s);

/* Use ext if the name has none. */
void cpm_extension(cpm_scan_t *s, const char *ext);

/* Make the host path from the name. */
void cpm_set_path(cpm_file_t *f);

/* The arguments as one command, separated by blanks. Allocated. */
char *cpm_command(int argc, char **argv);

/* Buffered output. A record keeps old buffer contents after the last byte,
 * as CP/M programs do, so the buffer is never cleared. */
typedef struct {
    FILE    *fp;
    uint8_t  buf[512];
    size_t   size, pos;
} cpm_out_t;

/* These return 0 if the disk is full. cpm_finish adds ^Z, fills the last
 * record and closes the file. */
int cpm_put(cpm_out_t *o, uint8_t c);
int cpm_finish(cpm_out_t *o);

#endif
