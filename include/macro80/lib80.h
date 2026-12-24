/* LIB80: the library manager.
 *
 * As in L80, the work memory is kept byte for byte: it decides which modules
 * stay in memory, when LIB80 runs out of it, and what is left in the last
 * record of a file. Numbers in brackets in the sources are addresses in the
 * original program. */
#ifndef MACRO80_LIB80_H
#define MACRO80_LIB80_H

#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>

#define LIB80_VERSION "0.1"

/* Places in the memory of the original. The command line and the input buffer
 * are the same bytes. */
enum {
    LIB_TEXT = 0x0100,          /* the program; here, text of the host form */
    LIB_TEXT_SIZE = 0x1000,
    LIB_LINE = 0x11E5, LIB_IN = LIB_LINE,
    LIB_OUT = 0x1265,
    LIB_HEAP = 0x1318,
    LIB_RECORD = 128
};

/* Switches. */
enum {
    LIB_UNDEF = 0x80, LIB_LIST = 0x40, LIB_CREATE = 0x20, LIB_EXIT = 0x10,
    LIB_RENAME = 0x08
};

/* Entries in the list of a command. LIB_MINUS goes with LIB_ONE and
 * LIB_FIRST, and with the second half of a range. */
enum { LIB_ONE, LIB_FIRST, LIB_LAST, LIB_FILE, LIB_MINUS = 0x80 };

/* Symbol flags; bits 0 to 2 are the length of the name. */
enum {
    LSYM_LEN = 0x07, LSYM_DEFINED = 0x08, LSYM_EXTERNAL = 0x10,
    LSYM_END = 0x20, LSYM_MODULE = 0x40, LSYM_COMMON = 0x80
};

/* What lib80_item found. */
enum { LIB_ITEM_BYTE, LIB_ITEM_ADDR, LIB_ITEM_LINK };

typedef struct {
    int      kind;
    uint8_t  code;              /* number of a link item */
    uint8_t  byte;              /* a constant, or the segment of an address */
    uint16_t value;             /* an address */
} lib80_item_t;

typedef struct lib80 {
    uint8_t  mem[65536];
    uint16_t top;               /* symbols start here and go down */
    uint16_t sym_end;           /* first free byte below them */
    uint16_t list;              /* next entry of the command's list */
    uint16_t heap;              /* first module kept in memory */
    uint16_t heap_end;
    uint16_t in_mem;            /* next byte of a module kept in memory */
    uint16_t module;            /* the symbol that names the current module */

    uint8_t  opts, octal, listing;
    uint8_t  got_char, have_file;
    uint8_t  column;

    uint8_t  next_module;       /* the current module has ended */
    uint8_t  from_disk;
    uint8_t  range_end;
    uint8_t  new_file;
    uint8_t  first_kept;        /* number of the first module in memory */
    uint8_t  last_read;         /* number of the last module read */
    uint8_t  number;            /* number of the current module */
    uint8_t  total;             /* modules in the file, when known */
    uint8_t  find_only;

    uint8_t  name[9];           /* length and text of the item's name */
    uint8_t  segment;
    uint16_t data_size, prog_size;
    uint8_t  headed;

    uint8_t  in_pos, in_bits, in_count;
    uint8_t  out_pos, out_bits, out_count;
    uint8_t  out_open;
    uint8_t  in_drive;          /* only for the listing */
    char     in_name[12], out_name[12];     /* 8 + 3 characters, padded */
    char     made_name[12];     /* the name when the file was made */
    char     final_ext[4];      /* the extension after /E or /R */
    FILE    *in, *out;
    uint8_t *records;           /* written, but not yet in the directory */
    size_t   nrecords, room;
    unsigned long at_end;       /* reads past the end of the input */

    const char *const *paths;   /* the files of the host form */
    const char *out_path;
    unsigned undefined;
    jmp_buf  stop;
} lib80_t;

/* lib80_io.c */
void     lib80_open(lib80_t *l);
uint8_t  lib80_byte(lib80_t *l);
int      lib80_item(lib80_t *l, lib80_item_t *it);
void     lib80_put_bits(lib80_t *l, unsigned value, int n);
void     lib80_put_item(lib80_t *l, const lib80_item_t *it);
void     lib80_create_path(lib80_t *l);
void     lib80_create(lib80_t *l);
void     lib80_close(lib80_t *l);
void     lib80_finish(lib80_t *l);
void     lib80_free(lib80_t *l);

/* lib80_mod.c */
void     lib80_need(lib80_t *l, uint16_t end);
void     lib80_make_room(lib80_t *l, uint16_t sym_end);
int      lib80_symbol(lib80_t *l, uint8_t kind, uint16_t *sym);
uint16_t lib80_module(lib80_t *l);
int      lib80_entry(lib80_t *l, uint16_t *entry);
int      lib80_next(lib80_t *l, lib80_item_t *it);

/* lib80_list.c */
void     lib80_undefined(lib80_t *l);
void     lib80_list(lib80_t *l);

/* lib80_cmd.c */
void     lib80_init(lib80_t *l, uint16_t top);
void     lib80_con(lib80_t *l, uint8_t c);
void     lib80_puts(lib80_t *l, const char *s);
void     lib80_newline(lib80_t *l);
_Noreturn void lib80_fail(lib80_t *l, const char *msg);
int      lib80_scan_modules(lib80_t *l, uint16_t *p);
void     lib80_all_modules(lib80_t *l);
void     lib80_no_library(lib80_t *l);
void     lib80_begin(lib80_t *l);
void     lib80_run(lib80_t *l);
int      lib80_run_line(lib80_t *l, const char *text);

/* lib80_cli.c */
int      lib80_main(int argc, char **argv);

#endif
