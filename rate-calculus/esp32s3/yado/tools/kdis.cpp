// kdis.cpp  compile a KOTO file on the desk and print its bytecode (a tool for reading what the compiler made)
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#define HEAP_BYTES (64 * 1024)
static void serial_out(const char *, int) {}
#include "yado_core.h"
static void fl_read(uint32_t, void *, uint32_t) {} static void fl_write(uint32_t, const void *, uint32_t) {} static void fl_erase(uint32_t) {}
static const char *ON[] = {"HALT","NUM","STR","LGET","LSET","GGET","GSET","POP","DUP","ADD","SUB","MUL","DIV","MOD","NEG","NOT","EQ","NE","LT","LE","GT","GE","JMP","JZ","JZK","JNZK","LIST","INDEX","SETIDX","RDG","CALLN","CALLF","CALLB","RET","ITERPREP","ITERNEXT","INTERP","GLOB","RUN","SHOW","EMPTY","LINE","NOP"};
static Unit u; static uint8_t hm[HEAP_BYTES]; static uint8_t htab[HEAP_TABLE_BYTES];
int main(int argc, char **argv) { H_TABLES = htab; heap_init(hm); FILE *f = fopen(argv[1], "rb"); static char src[65536]; int n = (int)fread(src, 1, sizeof src, f); fclose(f);
  Comp c; int e = koto_compile(&u, src, n, &c); if (e < 0) { printf("error line %d: %s\n", c.err_line, c.msg); return 1; }
  for (int pc = 0; pc < u.ncode;) { int op = u.code[pc]; printf("%4d %s", pc, op < OP_COUNT ? ON[op] : "?");
    if (op == OP_NUM) { int64_t a, b; memcpy(&a, u.code + pc + 1, 8); memcpy(&b, u.code + pc + 9, 8); printf(" %lld/%lld", (long long)a, (long long)b); pc += 17; }
    else if (op == OP_STR) { int L = u.code[pc + 1] | u.code[pc + 2] << 8; printf(" \"%.*s\"", L, u.code + pc + 3); pc += 3 + L; }
    else if (op == OP_LGET || op == OP_LSET || op == OP_GGET || op == OP_GSET || op == OP_LIST || op == OP_INTERP) { printf(" %d", u.code[pc + 1]); pc += 2; }
    else if (op == OP_JMP || op == OP_JZ || op == OP_JZK || op == OP_JNZK || op == OP_LINE) { printf(" %d", u.code[pc + 1] | u.code[pc + 2] << 8); pc += 3; }
    else if (op == OP_CALLN) { int L = u.code[pc + 2] | u.code[pc + 3] << 8; printf(" argc %d %.*s", u.code[pc + 1], L, u.code + pc + 4); pc += 4 + L; }
    else if (op == OP_RUN) { printf(" stages %d flags %d", u.code[pc + 1], u.code[pc + 2]); pc += 3; }
    else if (op == OP_ITERNEXT) { printf(" %s %d exit %d", u.code[pc + 1] ? "local" : "global", u.code[pc + 2], u.code[pc + 3] | u.code[pc + 4] << 8); pc += 5; }
    else pc++;
    printf("\n"); }
  for (int i = 0; i < u.nfns; i++) printf("fn %s entry %d params %d locals %d\n", u.fns[i].name, u.fns[i].entry, u.fns[i].nparams, u.fns[i].nlocals); }
