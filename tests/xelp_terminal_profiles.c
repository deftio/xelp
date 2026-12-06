/* Terminal conformance tests for builds that cannot run the full CLI suite. */
#include <assert.h>
#include "xelp.h"

typedef struct {
    char bytes[16];
    int count;
} Capture;

static void put(XELP *x, char c)
{
    Capture *out = (Capture *)XELP_GET_APP_PTR(*x);
    assert(out->count < (int)sizeof(out->bytes));
    out->bytes[out->count++] = c;
}

#ifdef XELP_ENABLE_KEY
static XELPRESULT key(XELP *x, XELPKEYCODE k)
{
    put(x, (char)k);
    return XELP_W_WARN;
}
#endif

/* TIO-03, TIO-04, TIO-05, TIO-06, TIO-17, TIO-18 */
int main(void)
{
    XELP x;
    Capture out = {{0}, 0};
    XelpInit(&x, "terminal profiles");
    XELP_SET_APP_PTR(x, &out);
    XELP_SET_FN_OUT(x, &put);
#ifdef XELP_ENABLE_KEY
    XELP_SET_FN_DEF_KEY(x, &key);
#endif
#ifdef XELP_ENABLE_THR
    XELP_SET_FN_THR(x, &put);
#endif

#ifdef XELP_ENABLE_CLI
    XelpParseKey(&x, 'a');
    assert(out.count == 1 && out.bytes[0] == 'a');
    out.count = 0;
    XelpParseKey(&x, '\r');
#ifdef XELP_ENTER_CR
    assert(out.count != 0 && out.bytes[0] == '\n');
#else
    assert(out.count == 0);
#endif
    out.count = 0;
    XelpParseKey(&x, '\n');
#ifdef XELP_ENTER_CR
    assert(out.count == 0);
#else
    assert(out.count != 0 && out.bytes[0] == '\n');
#endif
#elif defined(XELP_ENABLE_KEY)
    XelpParseKey(&x, 'a');
    assert(out.count == 1 && out.bytes[0] == 'a' && XELP_R0(x) == XELP_W_WARN);
#else
    XelpParseKey(&x, 'a');
    assert(out.count == 1 && out.bytes[0] == 'a' && XELP_R0(x) == XELP_S_OK);
#endif

#ifdef XELP_ENABLE_THR
#if defined(XELP_ENABLE_CLI) || defined(XELP_ENABLE_KEY)
    XelpParseKey(&x, XELPKEY_THR);
#endif
    out.count = 0;
    XelpParseKey(&x, '\r');
    XelpParseKey(&x, '\n');
    assert(out.count == 2 && out.bytes[0] == '\r' && out.bytes[1] == '\n');
#endif
#ifdef XELP_ENABLE_KEY
    XelpParseKey(&x, XELPKEY_KEY);
    out.count = 0;
    XelpParseKey(&x, 'b');
#if !defined(XELP_ENABLE_CLI) && !defined(XELP_ENABLE_THR)
    /* Esc is an ordinary key when KEY is already active. */
    assert(out.count == 2 && (unsigned char)out.bytes[0] == XELPKEY_ESC && out.bytes[1] == 'b');
#else
    assert(out.count == 1 && out.bytes[0] == 'b');
#endif
#endif
#ifndef XELP_ENABLE_CLI
    XelpParseKey(&x, XELPKEY_ESC);
    XelpParseKey(&x, '[');
    XelpInit(&x, "fresh session");
    out.count = 0;
    XELP_SET_APP_PTR(x, &out);
#ifdef XELP_ENABLE_KEY
    XELP_SET_FN_DEF_KEY(x, &key);
#else
    XELP_SET_FN_THR(x, &put);
#endif
    XelpParseKey(&x, 'A');
    assert(out.count == 1 && out.bytes[0] == 'A');
#endif
    return 0;
}
