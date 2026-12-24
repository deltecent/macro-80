/* MACRO-80 3.44: shared state and module interfaces.
 *
 * The assembler reproduces the original program's behaviour, including its
 * quirks, so several fields mirror variables in M80.COM. Addresses in square
 * brackets are the original locations, as listed in M80-SPEC.md. */
#ifndef MACRO80_M80_H
#define MACRO80_M80_H

#include "macro80/cpm.h"

#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define M80_VERSION "3.44"

/* Codes marking symbols in a /C listing. */
enum { CRF_EOF, CRF_REF, CRF_DEF, CRF_EOL };

enum {
    CH_TAB = 0x09, CH_LF = 0x0A, CH_FF = 0x0C, CH_CR = 0x0D, CH_EOF = 0x1A
};

/* Limits of the original. */
enum {
    LAB_LEN  = 16,      /* significant characters in a symbol */
    TOK_MAX  = 18,      /* characters kept by the token scanner */
    SRC_LEN  = 130,     /* longest source line */
    REL_SYM  = 6,       /* symbol characters in a REL file */
    IF_DEPTH = 50,      /* nested IFs that remember their ELSE state */
    N_BUCKET = 33,      /* symbol trees, selected by first character */
    PRN_PREFIX = 32     /* columns before the source text */
};

/* Columns in the listing prefix. */
enum { COL_ERR = 0, COL_ADDR = 2, COL_CODE = 10, COL_NUM = 18,
       COL_INCL = 25, COL_MAC = 26 };

/* Segments, also the low two bits of every mode byte. */
enum { SEG_ABS, SEG_CODE, SEG_DATA, SEG_COMMON };

/* Symbol flags: first byte (cc1). Register classes use bits 3 to 6. */
enum { S1_DEF = 0x80, S1_HIDE = 0x40, S1_REG = 0x38 };
/* Symbol flags: second byte (cc2). */
enum { S2_EXT = 0x80, S2_PUB = 0x40, S2_KNOWN = 0x20, S2_MULT = 0x10,
       S2_MACRO = 0x08, S2_COMMON = 0x04, S2_SEG = 0x03 };

/* Expression flags in m80_items_t.flags. */
enum { X_ERROR = 0x10, X_EXTEND = 0x40 };

/* REL special items. */
enum { REL_ENTRY, REL_SELCOM, REL_NAME, REL_REQUEST, REL_LINK, REL_COMSIZE,
       REL_CHAIN, REL_DEFINE, REL_OFFSET = 9, REL_DATASIZE, REL_LOCATE,
       REL_PROGSIZE = 13, REL_ENDMOD, REL_ENDFILE };

/* Register classes held in m80_t.reg_class. */
enum { RC_NONE = 0, RC_BYTE = 0x10, RC_PAIR = 0x20, RC_INDEX = 0x28,
       RC_COND = 0x30 };

typedef uint16_t symref_t;      /* index into m80_t.sym; 0 means none */

/* The original sometimes takes a code address for a common block when modes
 * are mixed. This entry stands for the bytes it finds there. */
enum { SYM_JUNK = 1, SYM_FIRST = 2 };

typedef struct {
    symref_t left, right;
    uint8_t  len;
    uint8_t  cc1, cc2;
    uint16_t value;             /* value, chain head or common size */
    symref_t common;            /* common block for SEG_COMMON values */
    uint8_t  name[LAB_LEN];
    struct m80_body *body;      /* macro definition */
} m80_sym_t;

/* Stored text of a macro or repeat block. Bytes with the high bit set stand
 * for arguments (80H+n) and local symbols (C0H+n). */
typedef struct m80_body {
    uint8_t *data;
    size_t   len, cap;
    struct m80_body *next;      /* all bodies, for release */
} m80_body_t;

/* Expression operators saved for the linker [3ED4]. */
typedef struct {
    uint8_t flags;
    uint8_t item[64];           /* item[0] is the length */
} m80_items_t;

typedef enum { RD_FILE, RD_REPT, RD_IRP, RD_MACRO } reader_t;
typedef enum { PR_STATEMENT, PR_REPT_DEF, PR_IRP_DEF, PR_MACRO_DEF,
               PR_COMMENT, PR_EXITM } processor_t;

/* One source of lines: the file, or a macro or repeat being expanded. */
typedef struct {
    reader_t    reader;
    processor_t processor;
    m80_body_t *body;
    size_t      start, pos;
    uint16_t    count;          /* iterations left */
    int         args;           /* argument list in m80_t.argmem */
    uint16_t    local_base;
} m80_frame_t;

typedef struct {
    uint8_t *data;
    size_t   len, pos;
} m80_in_t;

typedef struct {
    int list, octal, cref, no_false, rel, init_ds, intel;
    int pages;
} m80_switches_t;

typedef struct m80 {
    /* Command */
    m80_switches_t sw;
    cpm_file_t obj, prn, src;

    /* Pass and counts */
    uint8_t  intel;             /* [3CEA] 8080 mnemonics */
    int      pass2;             /* [3CEC] */
    uint16_t errors, warnings;
    uint8_t  radix, radix_decimal;

    /* Conditionals */
    uint8_t  if_depth, if_true, else_seen, else_save[IF_DEPTH];
    uint8_t  cond;              /* [3D28] assembling */
    uint8_t  list_if;           /* [3D29] */
    uint8_t  no_false;          /* [3D2A] suppress false conditionals */

    /* Listing */
    uint8_t  more_code;         /* [3D2B] line continues an earlier one */
    uint8_t  in_include;
    uint8_t  no_cref, mac_list, list_on;
    uint8_t  equ_mode;          /* [3D30] */
    uint8_t  is_equ;            /* [3D31] line is an EQU or SET */
    uint8_t  page_len, page_line;
    uint16_t page, subpage;
    uint8_t  lineno_flag, lineno[16];
    uint8_t  pfx[64];           /* [3E11] listing prefix, error letter first */
    int      col;               /* [3E0F] next code column */
    uint8_t  title[81], subtitle[61];
    uint8_t  to_console;        /* [3F5B] */

    /* Source line and scanner */
    uint8_t  line[256];
    uint8_t *lp;
    symref_t cur_label;         /* [3D43] */
    uint8_t  star;              /* [3D45] */
    uint8_t  tok[24];           /* [3DE9] length, then blank-padded text */
    uint8_t  tok2[24];          /* [3DFC] */
    uint8_t  tok_first;         /* [3CE6] first character as typed */
    uint8_t  join;              /* [3FFB] & joins tokens */

    /* Location */
    uint8_t  seg;
    uint16_t loc, seg_max[3];
    symref_t common;            /* [3DDA] current common block */
    symref_t rel_common;        /* [3DDC] block selected in the REL file */
    symref_t val_common;        /* [3DDE] block of the current value */
    uint8_t  phase, phase_seg;
    uint16_t phase_diff;
    uint8_t  need_locate;       /* [3DE8] */
    uint8_t  seg_change;        /* [3F5C] */
    uint8_t  modname[12];

    /* Expression results */
    uint16_t val;               /* DE */
    uint8_t  mode;              /* B */
    uint8_t  delim;             /* C, the character after the expression */
    uint8_t  str_mark;          /* [3DE2] */
    uint8_t  reg_class, reg_num, paren;
    uint8_t  ext_plain;         /* [3EBD] */
    uint8_t  ext_flags;         /* [3EBE] */
    symref_t ext_sym;           /* [3EBF] */
    uint8_t  val_mode;          /* [3EC1] */
    uint8_t  no_expr;           /* [3EC2] expression was empty */
    uint8_t  type_op;           /* [3CEB] */
    uint8_t  reg_pair_op;       /* [3EC7] */
    m80_items_t items, items2;

    /* Symbols */
    m80_sym_t *sym;
    size_t   nsym, symcap;
    symref_t macros[N_BUCKET], symbols[N_BUCKET];
    symref_t found;             /* [3D3F] */
    symref_t *slot;             /* where a missing symbol belongs */
    symref_t slot_parent;
    int      slot_right;

    /* Macros */
    m80_frame_t *frame;
    size_t   nframe, capframe;
    uint8_t  depth;             /* [3FFA] */
    uint8_t  skip_amp;          /* [3FFC] */
    uint16_t rept_count;
    uint8_t  def_level;         /* [4005] */
    uint8_t  exitm;             /* [4006] */
    uint8_t *argmem;            /* argument lists grow downward */
    int      argptr;            /* [3FF8] */
    int      params;            /* [4007] */
    int      irp_args;          /* [4009] */
    int      args;              /* [400B] */
    uint8_t  comment_ch, irpc_bare;
    uint8_t  no_local;          /* [400F] */
    uint8_t  not_macro;         /* [4010] */
    int      locals, local_end;
    uint8_t  nlocal;
    uint16_t local_next, local_base;
    symref_t mac_sym;
    m80_body_t *def;            /* body being stored */
    m80_body_t *bodies;

    /* REL output */
    uint8_t  rel_byte;
    int      rel_bits;

    /* Files */
    m80_in_t  in, inc;
    cpm_out_t rel_out, prn_out;
    int       lst_col;
    const char *incdir[16];     /* searched after the source's directory */
    size_t    nincdir;

    jmp_buf   fatal;
} m80_t;

/* How a statement or processor finished. */
typedef enum {
    R_CHECK,                    /* rest of the line must be blank */
    R_DONE,                     /* list the line, ignore the rest */
    R_SKIP,                     /* do not list the line */
    R_END                       /* END statement */
} result_t;

/* m80_scan.c */
typedef enum { CC_ALPHA, CC_DIGIT, CC_OTHER } cc_t;
typedef enum { TK_NAME, TK_DIGIT, TK_OTHER } tk_t;
uint8_t m80_getc(m80_t *m, cc_t *cc);           /* [0AEA] */
uint8_t m80_getc_eol(m80_t *m);                 /* [0B29] */
uint8_t m80_peek(m80_t *m);                     /* [0B23] */
uint8_t m80_upper(m80_t *m, cc_t *cc);          /* [0B48] */
uint8_t m80_symc(m80_t *m, int *is_sym, int *neg);  /* [0BB1] */
uint8_t m80_skip(m80_t *m);                     /* [0BC8] */
tk_t    m80_token(m80_t *m, uint8_t *ch);       /* [0B55] */
void    m80_swap_tokens(m80_t *m);
void    m80_err(m80_t *m, char letter);         /* [04E8] */

/* m80_sym.c */
int      m80_find(m80_t *m, symref_t *table);   /* [0C27]; m->found */
symref_t m80_define(m80_t *m, int reference);   /* [0CFC] */
symref_t m80_define_macro(m80_t *m);            /* [0DD4] */
void     m80_cref(m80_t *m, int reference, symref_t s);
void     m80_set_symbol(m80_t *m, symref_t s, uint8_t flags, uint16_t v);
void     m80_unregister(m80_t *m, symref_t s);  /* [2D15] */
void     m80_load_registers(m80_t *m);

/* m80_tables.c */
typedef struct { const char *name; uint8_t pseudo, idx, val; } m80_op_t;
const m80_op_t *m80_lookup_op(m80_t *m);        /* [0515] */
enum { PF_COND = 8, PF_ENDC = 4, PF_MACRO = 2, PF_ENDM = 1 };

/* m80_expr.c */
void     m80_eval(m80_t *m);                    /* [2083] */
void     m80_value(m80_t *m);                   /* [2D6D] value required */
void     m80_const(m80_t *m);                   /* [28C4] known in pass 1 */

/* m80_insn.c */
void     m80_insn(m80_t *m, int cls, uint8_t code);
uint8_t  m80_byte_value(m80_t *m);              /* [0F5A] */
uint8_t  m80_chk_reg(m80_t *m, uint8_t a);
uint8_t  m80_chk_pair(m80_t *m, uint8_t a);
uint8_t  m80_chk_bd(m80_t *m, uint8_t a);

/* m80_emit.c */
void     m80_emit(m80_t *m, uint8_t b);         /* [164C] */
void     m80_emit_byte(m80_t *m, uint8_t b);    /* [16D9] */
void     m80_emit_word(m80_t *m, uint16_t v);   /* [17D5] */
void     m80_put_word(m80_t *m, uint16_t v);    /* [18C9] into the prefix */
void     m80_select_common(m80_t *m, uint8_t mode);     /* [1B83] */
void     m80_rel_item(m80_t *m, int code, uint8_t mode, uint16_t v,
                      const uint8_t *name, size_t len);
void     m80_rel_const(m80_t *m, uint8_t b);
void     m80_rel_finish(m80_t *m);
void     m80_rel_bits8(m80_t *m, uint8_t b);

/* m80_list.c */
void     m80_clear_prefix(m80_t *m);
void     m80_mark_addr(m80_t *m);               /* [1B31] */
void     m80_mark_value(m80_t *m, uint16_t v, uint8_t mode);
uint8_t  m80_here(m80_t *m, uint16_t *loc);     /* [1B6A] */
void     m80_list_line(m80_t *m);               /* [192B] */
void     m80_print_line(m80_t *m);              /* [197E] */
void     m80_count_error(m80_t *m);
void     m80_new_page(m80_t *m);
void     m80_newline(m80_t *m);
void     m80_formfeed(m80_t *m);
void     m80_print_str(m80_t *m, const char *s);
void     m80_print_num(m80_t *m, uint16_t v);
void     m80_print_symbols(m80_t *m, const symref_t *table, uint8_t per_line);

/* m80_pseudo.c */
result_t m80_pseudo(m80_t *m, uint8_t code);
result_t m80_db(m80_t *m);
result_t m80_equ(m80_t *m, symref_t s);         /* [2D44] */
result_t m80_set(m80_t *m, symref_t s);         /* [2D78] */
void     m80_begin_if(m80_t *m, int cond);      /* [2950] */
void     m80_end_if(m80_t *m);                  /* [28EA] */
void     m80_save_max(m80_t *m);                /* [2732] */
void     m80_flush_locate(m80_t *m);            /* [2768] */

/* m80_macro.c */
result_t m80_rept(m80_t *m);
result_t m80_irp(m80_t *m, int irp);
result_t m80_macro(m80_t *m);
result_t m80_call(m80_t *m, symref_t s);
result_t m80_exitm(m80_t *m);
result_t m80_local(m80_t *m);
result_t m80_comment(m80_t *m);
result_t m80_process(m80_t *m);                 /* current processor */
int      m80_expand_line(m80_t *m);             /* 0 when the macro ended */
int      m80_macro_lookup(m80_t *m);            /* [0C0E] */
void     m80_free_bodies(m80_t *m);

/* m80_asm.c */
result_t m80_statement(m80_t *m);               /* [02CC] */
int      m80_assemble(m80_t *m);                /* 0 ok, 1 errors, 2 fatal */
void     m80_init(m80_t *m);
void     m80_free(m80_t *m);

/* m80_io.c */
void     m80_con(m80_t *m, uint8_t c);
void     m80_con_str(m80_t *m, const char *s);
void     m80_prn(m80_t *m, uint8_t c);          /* [4C76] */
void     m80_rel_put(m80_t *m, uint8_t c);      /* [4CDD] */
int      m80_open_files(m80_t *m);
void     m80_rewind(m80_t *m);
void     m80_close_files(m80_t *m);
void     m80_abandon_files(m80_t *m);
int      m80_read(m80_t *m, uint8_t *c);        /* 0 at end of source */
int      m80_include(m80_t *m, const uint8_t *name);
int      m80_include_read(m80_t *m, uint8_t *c);

/* m80_cli.c */
int      m80_parse_command(m80_t *m, const char *text);
int      m80_main(int argc, char **argv);

#endif
