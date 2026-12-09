/*
  fuzz_buf2argv.c — libFuzzer harness for XelpBuf2Argv

  Feeds raw fuzz input to XelpBuf2Argv and exercises the
  XelpArgvNum / XelpArgvStr accessors with fuzz-derived indices.
  Also calls with restricted maxargs values to exercise error paths, and
  re-splits one of its own tokens in place (input inside mArgvBuf), which
  must give the same tokens as splitting a copy from a separate buffer.

  Build (requires clang with libFuzzer):
    clang -fsanitize=fuzzer,address,undefined -g -O1 -Isrc \
          src/xelp.c tests/fuzz/fuzz_buf2argv.c -o build/fuzz_buf2argv

  Run:
    ./build/fuzz_buf2argv tests/fuzz/corpus_buf2argv -max_total_time=60
*/

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "xelp.h"

/* --- Null-sink callbacks ------------------------------------------------- */

static void fuzz_out(XELP *x, char c)     { (void)x; (void)c; }
static void fuzz_bksp(XELP *x)            { (void)x; }

static XELPRESULT fuzz_cli_fn(XELP *ths, const char *args, int max) {
    (void)ths; (void)args; (void)max;
    return XELP_S_OK;
}

static XELPCLIFuncMapEntry fuzz_cli_cmds[] = {
    { &fuzz_cli_fn, "echo", "echo" },
    { &fuzz_cli_fn, "set",  "set"  },
    XELP_FUNC_ENTRY_LAST
};

/* --- Harness ------------------------------------------------------------- */

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    XELP x;
    const char *argv[XELP_ARGV_MAX];
    int argc, slen;
    XELPNUM val;
    const char *s;
    signed char idx;

    XelpInit(&x, "fuzz");
    XELP_SET_FN_OUT(x, &fuzz_out);
    XELP_SET_FN_CLI(x, fuzz_cli_cmds);
    XELP_SET_FN_BKSP(x, &fuzz_bksp);

    if (size == 0) return 0;

    /* Use first byte as a fuzz-derived index (can be negative via signed char) */
    idx = (signed char)data[0];

    /* Full-capacity call */
    if (XelpBuf2Argv(&x, (const char *)data, (int)size, &argc, argv, XELP_ARGV_MAX) == XELP_S_OK) {
        /* Exercise accessor functions with fuzz-derived index */
        XelpArgvNum(argv, argc, (int)idx, &val);
        XelpArgvStr(argv, argc, (int)idx, &s, &slen);
        /* Also try valid range if argc > 0 */
        if (argc > 0) {
            XelpArgvNum(argv, argc, 0, &val);
            XelpArgvStr(argv, argc, argc - 1, &s, &slen);
        }
    }

    /* Re-split one token in place and compare with a split of a copy */
    if (XelpBuf2Argv(&x, (const char *)data, (int)size, &argc, argv, XELP_ARGV_MAX) == XELP_S_OK
        && argc > 0) {
        static XELP y;
        char copy[XELP_ARGVBUFSZ];
        const char *a2[XELP_ARGV_MAX], *b2[XELP_ARGV_MAX];
        const char *t = argv[data[0] % (unsigned)argc];
        int n = XelpStrLen(t), c2, d2, k, j;
        XELPRESULT ra, rb;
        for (k = 0; k < n; k++) copy[k] = t[k];
        XelpInit(&y, "ref");
        rb = XelpBuf2Argv(&y, copy, n, &d2, b2, XELP_ARGV_MAX);   /* separate buffer */
        ra = XelpBuf2Argv(&x, t, n, &c2, a2, XELP_ARGV_MAX);      /* inside mArgvBuf */
        if (ra != rb) abort();
        if (ra == XELP_S_OK) {
            if (c2 != d2) abort();
            for (k = 0; k < c2; k++)
                for (j = 0; a2[k][j] || b2[k][j]; j++)
                    if (a2[k][j] != b2[k][j]) abort();
        }
    }

    /* Exercise with maxargs=1 (error path if input has multiple tokens) */
    XelpBuf2Argv(&x, (const char *)data, (int)size, &argc, argv, 1);

    /* Exercise with maxargs=2 */
    XelpBuf2Argv(&x, (const char *)data, (int)size, &argc, argv, 2);

    return 0;
}
