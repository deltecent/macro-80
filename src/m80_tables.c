/* Mnemonics and pseudo-operations. */
#include "macro80/m80.h"

#include <string.h>

/* Machine instructions: the class (0 to 9 are 8080 mnemonics, 10 to 14 Z80)
 * and a base opcode or index. Pseudo-operations: PF_ flags and a code. */
static const m80_op_t ops[] = {
    {"ACI", 0, 5, 0xCE}, {"ADC", 0, 3, 0x88}, {"ADC", 0, 10, 0x00},
    {"ADD", 0, 3, 0x80}, {"ADD", 0, 10, 0x02}, {"ADI", 0, 5, 0xC6},
    {"ANA", 0, 3, 0xA0}, {"AND", 0, 10, 0x04}, {"ANI", 0, 5, 0xE6},
    {"ASEG", 1, 0, 0x00}, {"ASET", 1, 0, 0x22},
    {"BIT", 0, 11, 0x06}, {"BYTE", 1, 0, 0x3E},
    {"CALL", 0, 6, 0xCD}, {"CALL", 0, 10, 0x08}, {"CC", 0, 6, 0xDC},
    {"CCF", 0, 13, 0x3F}, {"CM", 0, 6, 0xFC}, {"CMA", 0, 0, 0x2F},
    {"CMC", 0, 0, 0x3F}, {"CMP", 0, 3, 0xB8}, {"CNC", 0, 6, 0xD4},
    {"CNZ", 0, 6, 0xC4}, {"COMMON", 1, 0, 0x01}, {"COND", 1, 8, 0x14},
    {"CP", 0, 6, 0xF4}, {"CP", 0, 10, 0x0A}, {"CPD", 0, 14, 0xA9},
    {"CPDR", 0, 14, 0xB9}, {"CPE", 0, 6, 0xEC}, {"CPI", 0, 5, 0xFE},
    {"CPI", 0, 14, 0xA1}, {"CPIR", 0, 14, 0xB1}, {"CPL", 0, 13, 0x2F},
    {"CPO", 0, 6, 0xE4}, {"CSEG", 1, 0, 0x02}, {"CZ", 0, 6, 0xCC},
    {"DAA", 0, 0, 0x27}, {"DAA", 0, 13, 0x27}, {"DAD", 0, 2, 0x09},
    {"DB", 1, 0, 0x03}, {"DC", 1, 0, 0x04}, {"DCR", 0, 4, 0x05},
    {"DCX", 0, 2, 0x0B}, {"DEC", 0, 10, 0x0C}, {"DEFB", 1, 0, 0x03},
    {"DEFL", 1, 0, 0x22}, {"DEFM", 1, 0, 0x03}, {"DEFS", 1, 0, 0x05},
    {"DEFW", 1, 0, 0x07}, {"DI", 0, 0, 0xF3}, {"DI", 0, 13, 0xF3},
    {"DJNZ", 0, 10, 0x0E}, {"DS", 1, 0, 0x05}, {"DSEG", 1, 0, 0x06},
    {"DW", 1, 0, 0x07},
    {"EI", 0, 0, 0xFB}, {"EI", 0, 13, 0xFB}, {"ELSE", 1, 8, 0x08},
    {"END", 1, 0, 0x09}, {"ENDC", 1, 4, 0x0A}, {"ENDIF", 1, 4, 0x0A},
    {"ENDM", 1, 1, 0x0B}, {"ENTRY", 1, 0, 0x0C}, {"EQU", 1, 0, 0x0D},
    {"EX", 0, 10, 0x10}, {"EXX", 0, 13, 0xD9}, {"EXITM", 1, 0, 0x0E},
    {"EXT", 1, 0, 0x0F}, {"EXTERNAL", 1, 0, 0x0F}, {"EXTRN", 1, 0, 0x10},
    {"GLOBAL", 1, 0, 0x20},
    {"HALT", 0, 13, 0x76}, {"HLT", 0, 0, 0x76},
    {"IF", 1, 8, 0x11}, {"IFB", 1, 8, 0x32}, {"IFDIF", 1, 8, 0x39},
    {"IFE", 1, 8, 0x12}, {"IFF", 1, 8, 0x13}, {"IFIDN", 1, 8, 0x3A},
    {"IFNB", 1, 8, 0x33}, {"IFT", 1, 8, 0x14}, {"IM", 0, 12, 0x12},
    {"IN", 0, 5, 0xDB}, {"IN", 0, 10, 0x14}, {"INC", 0, 10, 0x16},
    {"INCLUDE", 1, 0, 0x38}, {"IND", 0, 14, 0xAA}, {"INDR", 0, 14, 0xBA},
    {"INI", 0, 14, 0xA2}, {"INIR", 0, 14, 0xB2}, {"INR", 0, 4, 0x04},
    {"INX", 0, 2, 0x03}, {"IF1", 1, 8, 0x15}, {"IF2", 1, 8, 0x16},
    {"IFDEF", 1, 8, 0x17}, {"IFNDEF", 1, 8, 0x18}, {"IRP", 1, 2, 0x19},
    {"IRPC", 1, 2, 0x1A},
    {"JC", 0, 6, 0xDA}, {"JM", 0, 6, 0xFA}, {"JMP", 0, 6, 0xC3},
    {"JNC", 0, 6, 0xD2}, {"JNZ", 0, 6, 0xC2}, {"JP", 0, 6, 0xF2},
    {"JP", 0, 10, 0x18}, {"JPE", 0, 6, 0xEA}, {"JPO", 0, 6, 0xE2},
    {"JR", 0, 10, 0x1A}, {"JZ", 0, 6, 0xCA},
    {"LD", 0, 10, 0x1C}, {"LDA", 0, 6, 0x3A}, {"LDAX", 0, 1, 0x0A},
    {"LDD", 0, 14, 0xA8}, {"LDDR", 0, 14, 0xB8}, {"LDI", 0, 14, 0xA0},
    {"LDIR", 0, 14, 0xB0}, {"LHLD", 0, 6, 0x2A}, {"LOCAL", 1, 0, 0x1B},
    {"LXI", 0, 9, 0x01},
    {"MACLIB", 1, 0, 0x38}, {"MACRO", 1, 2, 0x1C}, {"MOV", 0, 7, 0x40},
    {"MVI", 0, 8, 0x06},
    {"NAME", 1, 0, 0x1D}, {"NEG", 0, 14, 0x44}, {"NOP", 0, 0, 0x00},
    {"NOP", 0, 13, 0x00},
    {"OR", 0, 10, 0x1E}, {"ORA", 0, 3, 0xB0}, {"ORG", 1, 0, 0x1E},
    {"ORI", 0, 5, 0xF6}, {"OTDR", 0, 14, 0xBB}, {"OTIR", 0, 14, 0xB3},
    {"OUT", 0, 5, 0xD3}, {"OUT", 0, 10, 0x20}, {"OUTD", 0, 14, 0xAB},
    {"OUTI", 0, 14, 0xA3},
    {"PAGE", 1, 0, 0x1F}, {"PCHL", 0, 0, 0xE9}, {"POP", 0, 2, 0xC1},
    {"POP", 0, 10, 0x22}, {"PUBLIC", 1, 0, 0x20}, {"PUSH", 0, 2, 0xC5},
    {"PUSH", 0, 10, 0x24},
    {"RAL", 0, 0, 0x17}, {"RAR", 0, 0, 0x1F}, {"RC", 0, 0, 0xD8},
    {"REPT", 1, 2, 0x21}, {"RES", 0, 11, 0x26}, {"RET", 0, 0, 0xC9},
    {"RET", 0, 10, 0x28}, {"RETI", 0, 14, 0x4D}, {"RETN", 0, 14, 0x45},
    {"RIM", 0, 0, 0x20}, {"RL", 0, 11, 0x2A}, {"RLA", 0, 13, 0x17},
    {"RLC", 0, 0, 0x07}, {"RLC", 0, 11, 0x2C}, {"RLCA", 0, 13, 0x07},
    {"RLD", 0, 14, 0x6F}, {"RM", 0, 0, 0xF8}, {"RNC", 0, 0, 0xD0},
    {"RNZ", 0, 0, 0xC0}, {"RP", 0, 0, 0xF0}, {"RPE", 0, 0, 0xE8},
    {"RPO", 0, 0, 0xE0}, {"RR", 0, 11, 0x2E}, {"RRA", 0, 13, 0x1F},
    {"RRC", 0, 0, 0x0F}, {"RRC", 0, 11, 0x30}, {"RRCA", 0, 13, 0x0F},
    {"RRD", 0, 14, 0x67}, {"RST", 0, 4, 0xC7}, {"RST", 0, 10, 0x32},
    {"RZ", 0, 0, 0xC8},
    {"SBB", 0, 3, 0x98}, {"SBI", 0, 5, 0xDE}, {"SBC", 0, 10, 0x34},
    {"SCF", 0, 13, 0x37}, {"SET", 0, 11, 0x36}, {"SET", 1, 0, 0x22},
    {"SHLD", 0, 6, 0x22}, {"SIM", 0, 0, 0x30}, {"SLA", 0, 11, 0x38},
    {"SPHL", 0, 0, 0xF9}, {"SRA", 0, 11, 0x3A}, {"SRL", 0, 11, 0x3C},
    {"STA", 0, 6, 0x32}, {"STAX", 0, 1, 0x02}, {"STC", 0, 0, 0x37},
    {"SUB", 0, 3, 0x90}, {"SUB", 0, 10, 0x3E}, {"SUBTTL", 1, 0, 0x23},
    {"SUI", 0, 5, 0xD6},
    {"TITLE", 1, 0, 0x24},
    {"XCHG", 0, 0, 0xEB}, {"XOR", 0, 10, 0x40}, {"XRA", 0, 3, 0xA8},
    {"XRI", 0, 5, 0xEE}, {"XTHL", 0, 0, 0xE3},
    {".8080", 1, 0, 0x36}, {".Z80", 1, 0, 0x37}, {".COMMENT", 1, 0, 0x25},
    {".CREF", 1, 0, 0x26}, {".DEPHASE", 1, 0, 0x27}, {".LALL", 1, 0, 0x28},
    {".LFCOND", 1, 0, 0x3B}, {".LIST", 1, 0, 0x29}, {".PASS2", 1, 0, 0x2A},
    {".PHASE", 1, 0, 0x2B}, {".PRINTX", 1, 0, 0x2C}, {".RADIX", 1, 0, 0x2D},
    {".REQUEST", 1, 0, 0x35}, {".SALL", 1, 0, 0x2E}, {".SFCOND", 1, 0, 0x3C},
    {".TFCOND", 1, 0, 0x3D}, {".XALL", 1, 0, 0x2F}, {".XCREF", 1, 0, 0x30},
    {".XLIST", 1, 0, 0x31},
    {"$EJECT", 1, 0, 0x1F}, {"$INCLUDE", 1, 0, 0x38}, {"$TITLE", 1, 0, 0x34},
};

const m80_op_t *m80_lookup_op(m80_t *m)
{
    size_t n = m->tok[0];
    for (size_t i = 0; i < sizeof ops / sizeof ops[0]; i++) {
        const m80_op_t *p = &ops[i];
        if (!p->pseudo && (p->idx < 10) != (m->intel != 0))
            continue;
        if (strlen(p->name) == n && memcmp(p->name, m->tok + 1, n) == 0)
            return p;
    }
    return NULL;
}
