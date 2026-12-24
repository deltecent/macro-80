/* CREF80: cross-reference listings from M80's /C files. */
#ifndef MACRO80_CREF80_H
#define MACRO80_CREF80_H

#include "macro80/cpm.h"

#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>

#define CREF80_VERSION "0.1"

enum { CREF_NAME = 31 };        /* the original's limit; M80 has 16 */

/* A line that uses a symbol. */
typedef struct {
    size_t   next;              /* index in uses; 0 ends the list */
    uint16_t line;
    uint8_t  defined;
} cref_use_t;

typedef struct {
    uint8_t len, name[CREF_NAME];
    size_t  first, last;        /* indexes in uses */
} cref_symbol_t;

typedef struct {
    cpm_file_t src, prn;

    uint8_t *data;              /* the source file */
    size_t   len, pos;

    cref_symbol_t *symbols;     /* in alphabetic order */
    size_t   nsymbols, symbols_cap;
    cref_use_t *uses;           /* the first is not used */
    size_t   nuses, uses_cap;

    uint16_t line;              /* [03D3] cross-reference line number */
    int      page_line;         /* [0402] */
    int      column;            /* [0403] line numbers in this line */
    uint8_t  lst_col;           /* [0416] column of the list device */

    cpm_out_t out;              /* old contents fill the last record */
    jmp_buf  fatal;
} cref80_t;

/* 0 if the command is wrong. */
int  cref80_parse_command(cref80_t *c, const char *text);

/* Read c->src and write c->prn. Return 0, or 2 after an error. */
int  cref80_run(cref80_t *c);
void cref80_free(cref80_t *c);

int  cref80_main(int argc, char **argv);

#endif
