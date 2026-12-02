/*
  fuzz_parse.c — libFuzzer harness for XelpParse

  Feeds the entire fuzz input as a command buffer to XelpParse.
  Exercises the PSM tokenizer, command dispatch, semicolon/newline
  splitting, argument parsing, and the number parsers/formatters
  (parse -> format -> reparse must give back the same value).

  Build (requires clang with libFuzzer):
    clang -fsanitize=fuzzer,address,undefined -g -O1 -Isrc \
          src/xelp.c tests/fuzz/fuzz_parse.c -o build/fuzz_parse

  Run:
    ./build/fuzz_parse tests/fuzz/corpus_parse -max_total_time=60
*/

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "xelp.h"

/* --- Null-sink callbacks ------------------------------------------------- */

static void fuzz_out(XELP *x, char c)     { (void)x; (void)c; }
static void fuzz_thr(XELP *x, char c)     { (void)x; (void)c; }
static void fuzz_bksp(XELP *x)            { (void)x; }
static void fuzz_emchg(XELP *x, int mode) { (void)x; (void)mode; }

static XELPRESULT fuzz_def_key(XELP *ths, XELPKEYCODE k) {
    (void)ths; (void)k;
    return XELP_S_OK;
}

static XELPRESULT fuzz_cli_fn(XELP *ths, const char *args, int max) {
    (void)ths; (void)args; (void)max;
    return XELP_S_OK;
}

static XELPRESULT fuzz_def_cli(XELP *ths, const char *args, int max) {
    (void)ths; (void)args; (void)max;
    return XELP_S_OK;
}

/* --- Command tables ------------------------------------------------------ */

static XELPKeyFuncMapEntry fuzz_key_cmds[] = {
    XELP_FUNC_ENTRY_LAST
};

static XELPCLIFuncMapEntry fuzz_cli_cmds[] = {
    { &fuzz_cli_fn, "echo", "echo" },
    { &fuzz_cli_fn, "help", "help" },
    { &fuzz_cli_fn, "ver",  "ver"  },
    { &fuzz_cli_fn, "foo",  "foo"  },
    { &fuzz_cli_fn, "bar",  "bar"  },
    XELP_FUNC_ENTRY_LAST
};

/* --- Number round trip ---------------------------------------------------- */

static char   fz_buf[96];
static int    fz_n;
static void fz_out(XELP *x, char c) { (void)x; if (fz_n < (int)sizeof(fz_buf)) fz_buf[fz_n++] = c; }

/* Any span that parses must format and reparse to the same value, in
   decimal and in prefixed hex.  A mismatch aborts so libFuzzer reports it. */
static void fuzz_numbers(const char *d, int n) {
    XELP x;
    XELPNUM v, w;
    XELPUNUM u, t;
    int k;
    static const int fmts[2] = { 0, XELP_NUM_HEX | XELP_NUM_PFX };
    XelpInit(&x, "num");
    XELP_SET_FN_OUT(x, &fz_out);
    if (XelpStrToNum(d, n, &v) == XELP_S_OK) {
        for (k = 0; k < 2; k++) {
            fz_n = 0; XelpOutNum(&x, v, fmts[k]);
            if (XelpStrToNum(fz_buf, fz_n, &w) != XELP_S_OK || w != v) __builtin_trap();
        }
    }
    if (XelpStrToUNum(d, n, &u) == XELP_S_OK) {
        for (k = 0; k < 2; k++) {
            fz_n = 0; XelpOutUNum(&x, u, fmts[k]);
            if (XelpStrToUNum(fz_buf, fz_n, &t) != XELP_S_OK || t != u) __builtin_trap();
        }
    }
}

/* --- Harness ------------------------------------------------------------- */

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    XELP x;
    XelpInit(&x, "fuzz");

    XELP_SET_FN_OUT(x, &fuzz_out);
    XELP_SET_FN_CLI(x, fuzz_cli_cmds);
    XELP_SET_FN_KEY(x, fuzz_key_cmds);
    XELP_SET_FN_THR(x, &fuzz_thr);
    XELP_SET_FN_BKSP(x, &fuzz_bksp);
    XELP_SET_FN_DEF_CLI(x, &fuzz_def_cli);
    XELP_SET_FN_DEF_KEY(x, &fuzz_def_key);
    XELP_SET_FN_EMCHG(x, &fuzz_emchg);

    XelpParse(&x, (const char *)data, (int)size);
    fuzz_numbers((const char *)data, (int)size);

    return 0;
}
