/* COM, HEX, SYM and overlay files. */
#include "macro80/l80.h"
#include "macro80/host.h"

#include <stdlib.h>
#include <string.h>

static const char write_error[] = "?Can't save object file";

static void write_record(l80_t *l)
{
    if (fwrite(l->buf, 1, L80_RECORD, l->out) != L80_RECORD)
        l80_fail(l, write_error);
    l->buf_pos = 0;
}

/* [2445] Create the file in out_name, or out_path with that extension. */
void l80_create(l80_t *l)
{
    char name[16], *path = NULL;
    if (l->out)
        fclose(l->out);
    l80_name_path(l->out_name, name);
    if (l->out_path && memcmp(l->out_name + 8, "SYM", 3) == 0)
        path = host_with_ext(l->out_path, ".SYM");
    l->out = fopen(path ? path : l->out_path ? l->out_path : name, "wb");
    free(path);
    if (!l->out)
        l80_fail(l, write_error);
    l->buf_pos = 0;
}

void l80_put(l80_t *l, uint8_t c)
{
    l->buf[l->buf_pos++] = c;
    if (l->buf_pos == L80_RECORD)
        write_record(l);
}

void l80_put_line(l80_t *l)
{
    l80_put(l, '\r');
    l80_put(l, '\n');
}

static uint8_t put_byte(l80_t *l, uint8_t v)
{
    static const char digits[] = "0123456789ABCDEF";
    l80_put(l, (uint8_t)digits[v >> 4]);
    l80_put(l, (uint8_t)digits[v & 15]);
    return v;
}

void l80_put_hex(l80_t *l, uint16_t v)
{
    put_byte(l, (uint8_t)(v >> 8));
    put_byte(l, (uint8_t)v);
}

/* [2518] The last record keeps what the buffer held before. */
void l80_close(l80_t *l)
{
    if (l->buf_pos)
        write_record(l);
    FILE *fp = l->out;
    l->out = NULL;
    if (fclose(fp) != 0)
        l80_fail(l, write_error);
}

/* ---- COM ---- */

/* With a common runtime header the file starts at the start address. */
static uint16_t first_target(const l80_t *l, int area)
{
    return l->hdr_exec ? l->exec : l->org[area];
}

static void put_zeros(l80_t *l, int area, uint16_t from)
{
    for (; from < l->org[area]; from++)
        l80_put(l, 0);
}

static void put_area(l80_t *l, int area)
{
    uint16_t at = l->hdr_exec ? l80_to_buffer(l, l->exec) : l->start[area];
    while (at != l->end[area])
        l80_put(l, l->mem[at++]);
}

static void put_jump(l80_t *l)
{
    l80_put(l, 0xC3);
    l80_put(l, (uint8_t)l->exec);
    l80_put(l, (uint8_t)(l->exec >> 8));
}

/* [2594] A program that starts at 180H or above follows a record with code
 * that moves it there. */
static void put_mover(l80_t *l, int area)
{
    uint16_t to = first_target(l, area);
    uint16_t n = (uint16_t)(l80_org_top(l, area ^ 1) - to + 1);
    const uint8_t code[] = {
        0x21, (uint8_t)to, (uint8_t)(to >> 8),  /* LXI H,to */
        0x01, (uint8_t)n, (uint8_t)(n >> 8),    /* LXI B,n */
        0x11, 0x80, 0x01,                       /* LXI D,180H */
        0x09, 0xEB, 0x09, 0x03,                 /* DAD B; XCHG; DAD B; INX B */
        0x7E, 0x12, 0x2B, 0x1B, 0x0B,           /* L: MOV A,M; STAX D; DCX .. */
        0x78, 0xB1, 0xC2, 0x0D, 0x01            /* MOV A,B; ORA C; JNZ L */
    };
    for (size_t i = 0; i < sizeof code; i++)
        l80_put(l, code[i]);
    put_jump(l);
    for (size_t i = sizeof code + 3; i < L80_RECORD; i++)
        l80_put(l, 0);
}

/* [24C8] */
static void write_com(l80_t *l, int area)
{
    uint16_t first = first_target(l, area);
    if (l->exec == 0 || l->exec == 0x100 || first < 0x103) {
        put_zeros(l, area, 0x100);
    } else if (first < 0x180) {
        put_jump(l);
        put_zeros(l, area, 0x103);
    } else {
        put_mover(l, area);
    }
    put_area(l, area);
    if (l->split) {
        uint16_t top = l80_org_top(l, area);
        area ^= 1;
        if (l80_amount(l, area)) {
            put_zeros(l, area, top);
            put_area(l, area);
        }
    }
}

/* ---- HEX ---- */

/* [25FF] */
static void hex_area(l80_t *l, int area)
{
    uint16_t addr = l->org[area], at = l->start[area];
    uint16_t left = l80_amount(l, area);
    while (left) {
        uint8_t n = left < 32 ? (uint8_t)left : 32;
        unsigned sum = n + (addr >> 8) + (addr & 0xFFu);
        l80_put(l, ':');
        put_byte(l, n);
        l80_put_hex(l, addr);
        put_byte(l, 0);
        for (int i = 0; i < n; i++)
            sum += put_byte(l, l->mem[at++]);
        put_byte(l, (uint8_t)-sum);
        l80_put_line(l);
        addr = (uint16_t)(addr + n);
        left = (uint16_t)(left - n);
    }
}

/* [2495] The last record has the start address and type 1. */
static void write_hex(l80_t *l, int area)
{
    if (l->prog_only && !l->split) {
        /* Without /D this means: from the start address on. */
        l->start[0] = l80_to_buffer(l, l->exec);
        l->org[0] = l->exec;
    }
    if (l->prog_only && l->split)
        area = AREA_DATA;
    else
        hex_area(l, area);
    if (l->split)
        hex_area(l, area ^ 1);
    unsigned sum = (l->exec >> 8) + (l->exec & 0xFFu) + 1;
    l80_put(l, ':');
    put_byte(l, 0);
    l80_put_hex(l, l->exec);
    put_byte(l, 1);
    put_byte(l, (uint8_t)-sum);
    l80_put_line(l);
    l80_put(l, 0x1A);
}

/* [2401] */
void l80_write_program(l80_t *l)
{
    int area = AREA_DATA;
    if (memcmp(l->out_name + 8, "REL", 3) == 0)
        memcpy(l->out_name + 8, l->opts & OPT_HEX ? "HEX" : "COM", 3);
    l80_create(l);
    if (l->split && (!l80_amount(l, AREA_DATA) || l->org[0] >= l->org[1]))
        area = AREA_PROG;       /* the lower one goes first */
    if (l->opts & OPT_HEX)
        write_hex(l, area);
    else
        write_com(l, area);
    l80_close(l);
    if (l->opts & OPT_SYM)
        l80_write_symbols(l);
}

/* ---- COBOL overlay segments ---- */

static void overlay_name(const l80_t *l, uint8_t number, char *path)
{
    char name[12];
    memcpy(name, "         V00", 12);
    snprintf(name, sizeof name, "%-7.7s V%02X", l->module, number);
    l80_name_path(name, path);
}

static _Noreturn void overlay_error(l80_t *l, uint8_t number, const char *msg)
{
    char text[24];
    snprintf(text, sizeof text, "?Segment %02X , ", number);
    l80_puts(l, text);
    l80_fail(l, msg);
}

/* [286C] */
void l80_save_overlay(l80_t *l, uint16_t at, uint16_t n, uint8_t number)
{
    char path[16];
    overlay_name(l, number, path);
    FILE *fp = fopen(path, "wb");
    if (!fp)
        overlay_error(l, number, "can't create file");
    int ok = 1;
    for (unsigned left = (n + 127u) & 0xFF80u; left; left--)
        ok = ok && putc(l->mem[at++], fp) != EOF;
    if (fclose(fp) != 0 || !ok)
        overlay_error(l, number, "Disk is full");
}

/* [28A5] Returns the end of the segment. */
uint16_t l80_load_overlay(l80_t *l, uint16_t at, uint8_t number)
{
    char path[16];
    overlay_name(l, number, path);
    FILE *fp = host_open("", 0, path);
    if (!fp)
        overlay_error(l, number, "file not found");
    int hi = getc(fp), lo = getc(fp), ok = lo != EOF;
    unsigned n = ok ? (unsigned)(hi << 8 | lo) : 0;
    rewind(fp);
    while (n-- && ok) {
        int c = getc(fp);
        ok = c != EOF;
        if (ok)
            l->mem[at++] = (uint8_t)c;
    }
    fclose(fp);
    if (!ok)
        overlay_error(l, number, "read error");
    return at;
}
