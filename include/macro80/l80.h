/* L80: the linking loader.
 *
 * L80 keeps its tables and the program in one memory that it shares out as it
 * goes. What is left behind there reaches the output files, so that memory is
 * kept here byte for byte. Addresses in it are 16-bit "buffer" addresses;
 * "target" addresses are where the program will run. */
#ifndef MACRO80_L80_H
#define MACRO80_L80_H

#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>

#define L80_VERSION "0.1"

enum { L80_RECORD = 128, L80_LINE = 1024 };

/* Memory areas, in address order. The first two grow up, the others down. */
enum { AREA_DATA, AREA_PROG, AREA_FIX, AREA_SYM };

/* Segments, as numbered in REL files. */
enum { SEG_ABS, SEG_PROG, SEG_DATA, SEG_COMMON };

/* Switches. */
enum {
    OPT_MAP = 0x80, OPT_GO = 0x40, OPT_EXIT = 0x20, OPT_HEX = 0x10,
    OPT_SYM = 0x08, OPT_SEARCH = 0x02, OPT_UNDEF = 0x01
};

/* Symbol flags; bits 0 to 2 are the length of the name. */
enum {
    SYM_LEN = 0x07, SYM_PRINTED = 0x10, SYM_LIBRARY = 0x20, SYM_PUBLIC = 0x40,
    SYM_COMMON = 0x80
};

/* Values for longjmp to l80_t.stop. */
enum { STOP_ERROR = 1, STOP_RESTART };

typedef struct l80 {
    uint8_t  mem[65536];
    uint16_t base, top;         /* first free byte; the word at 0006 */

    uint16_t start[4], end[4];  /* the areas */
    uint16_t org[2];            /* target address of areas 0 and 1 */
    uint16_t mod[2];            /* the same for this module's part */
    uint16_t seg[4];            /* buffer address of each segment */
    uint16_t mod_size[2];       /* sizes in this module */
    uint8_t  sized[2];          /* the size is known, so the room is there */
    uint16_t free_bytes;        /* least free memory so far */

    uint8_t  split;             /* /D given: data and program stay apart */
    uint8_t  pending;           /* the program part has no address yet */
    uint8_t  loaded;            /* something was put in memory */
    uint8_t  growing_fix;       /* making room for a new fixup */
    uint16_t moved;             /* how far area 1 moved since the last item */

    uint8_t  mode;              /* segment of the last address read */
    uint8_t  cur_seg;           /* segment being loaded */
    uint8_t  overflow;          /* the last address passed FFFF */
    uint16_t loc;               /* buffer address of the next byte */
    uint8_t  item[10];          /* length and name of the item */
    uint8_t  special;           /* a name that starts with # was defined */

    uint16_t undefined;         /* number of undefined names */
    uint8_t  undef_flag;
    uint16_t exec;              /* start address */
    uint8_t  start_name[8];     /* from /E:NAME or /G:NAME */
    uint8_t  npolish;           /* depth of the expression stack */
    uint16_t polish[256];
    uint16_t kept;              /* end of the fixups kept for later */

    uint8_t  overlay, overlaid; /* COBOL segments */
    char     module[9];

    uint8_t  opts, octal;
    uint8_t  prog_only;         /* /N:P */
    uint8_t  searched;
    uint8_t  map_col;

    uint8_t  hdr_seen, hdr_exec, hdr_open;  /* common runtime header */
    uint8_t  hdr[33];

    uint8_t  line[L80_LINE + 2];
    const uint8_t *next, *item_text;
    uint8_t  have_file;
    char     in_name[12], out_name[12];     /* 8 + 3 characters, padded */
    char    *in_path, *out_path;            /* used instead when set */

    FILE    *in, *out;
    uint8_t  buf[L80_RECORD];   /* one buffer serves input and output */
    uint8_t  buf_pos, bits, nbits;
    uint8_t  headline, warned;
    jmp_buf  stop, file_end;
} l80_t;

/* l80_mem.c */
uint16_t *l80_cur(l80_t *l, int area);
uint16_t l80_org_top(const l80_t *l, int area);
uint16_t l80_amount(const l80_t *l, int area);
void     l80_clear(l80_t *l, uint16_t from, uint16_t to);
uint16_t l80_move(l80_t *l, uint16_t to, uint16_t from, uint16_t n);
uint16_t l80_grow(l80_t *l, int area, uint16_t want);
void     l80_note_free(l80_t *l);
int      l80_to_target(const l80_t *l, uint16_t *addr);
uint16_t l80_to_buffer(l80_t *l, uint16_t addr);
int      l80_overlap(l80_t *l, int self, uint16_t addr);
void     l80_check_addr(l80_t *l, int kind, uint16_t *addr);
void     l80_divide(l80_t *l);
void     l80_origin(l80_t *l, int prog, uint16_t addr);
void     l80_set_org(l80_t *l, int area, uint16_t addr, int aseg);

/* l80_rel.c */
enum { ITEM_BYTE, ITEM_ADDR, ITEM_LINK };
uint8_t  l80_get(l80_t *l);
void     l80_open(l80_t *l);
void     l80_relocate(l80_t *l, uint8_t mode, uint16_t *addr);
int      l80_read_item(l80_t *l, uint8_t *code, uint16_t *value);

/* l80_sym.c */
int      l80_symbol(l80_t *l, uint8_t type, uint16_t *sym, uint16_t *after);
uint16_t l80_value(const l80_t *l, uint16_t sym);
void     l80_set_value(l80_t *l, uint16_t sym, uint16_t value);
uint16_t l80_next_symbol(l80_t *l, uint16_t sym);
void     l80_drop_special(l80_t *l);
void     l80_print_name(l80_t *l, uint16_t sym);
int      l80_find_public(l80_t *l, const char *name, uint16_t *value);
uint8_t  l80_report(l80_t *l, int brief);
void     l80_write_symbols(l80_t *l);

/* l80_link.c */
void     l80_load_module(l80_t *l);
void     l80_load_all(l80_t *l);
void     l80_search(l80_t *l);

/* l80_fix.c */
uint16_t l80_new_fix(l80_t *l);
void     l80_put_down(l80_t *l, uint16_t *at, uint16_t value);
void     l80_fill_chain(l80_t *l, uint16_t head, uint16_t value);
void     l80_join_chain(l80_t *l, uint16_t sym, uint16_t head);
void     l80_place(l80_t *l);
void     l80_overlay_item(l80_t *l);
void     l80_start_address(l80_t *l);
void     l80_finish(l80_t *l);

/* l80_out.c */
void     l80_write_program(l80_t *l);
void     l80_create(l80_t *l);
void     l80_put(l80_t *l, uint8_t c);
void     l80_put_line(l80_t *l);
void     l80_put_hex(l80_t *l, uint16_t v);
void     l80_close(l80_t *l);
void     l80_save_overlay(l80_t *l, uint16_t at, uint16_t n, uint8_t number);
uint16_t l80_load_overlay(l80_t *l, uint16_t at, uint8_t number);

/* l80_cmd.c */
void     l80_init(l80_t *l, uint16_t top);
void     l80_reset(l80_t *l);
void     l80_free(l80_t *l);
void     l80_con(l80_t *l, uint8_t c);
void     l80_puts(l80_t *l, const char *s);
void     l80_newline(l80_t *l);
void     l80_warn(l80_t *l, const char *s);
uint8_t  l80_number(l80_t *l, uint16_t v);
void     l80_decimal(l80_t *l, uint16_t v);
_Noreturn void l80_fail(l80_t *l, const char *msg);
_Noreturn void l80_missing(l80_t *l);
void     l80_headline(l80_t *l);
uint16_t l80_scan_number(const l80_t *l, const uint8_t **p);
int      l80_scan_file(l80_t *l, const uint8_t **p);
int      l80_run_line(l80_t *l, const char *text);
void     l80_name_path(const char *name, char *path);

/* l80_cli.c */
int      l80_main(int argc, char **argv);

#endif
