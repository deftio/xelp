/* layout_app.c -- an application built with its own settings and linked
   against an xelp.o built with the defaults (issue #36, item 1).
   tools/config-tests.sh builds it several ways:

     EXPECT_MATCH      the settings agree: XelpInit works
     (otherwise)       they differ: XelpInit returns XELP_E_LAYOUT, writes
                       nothing past mLayout, and every later call is refused
     EXPECT_SAME_SIZE  the layouts differ but sizeof(XELP) is equal, so only
                       the signature can tell them apart

   The console sits in a union with guard bytes far past the library's
   sizeof(XELP), so a library that wrote with its own (larger) layout would
   show in the guard.  A heap copy of exactly the application's size runs
   the same calls, so a sanitizer build sees any out-of-bounds access. */
#include <stdio.h>
#include <stdlib.h>
#include "xelp.h"

size_t layout_lib_sizeof(void);

static union { XELP x; unsigned char b[sizeof(XELP) + 4096]; } g;
static int fails;

#define CHECK(ok, msg) do { if (!(ok)) { printf("  FAIL %s\n", msg); fails++; } } while (0)

static void out(XELP *x, char c) { (void)x; (void)c; }

/* every byte from 'from' on is still 0xA5 */
static int guard_intact(size_t from) {
    size_t i;
    for (i = from; i < sizeof(g.b); i++)
        if (g.b[i] != 0xA5) return 0;
    return 1;
}

static void drive(XELP *x) {
    XelpParseKey(x, 'a');
    XelpParseKey(x, '\n');
    XelpOut(x, "x", 0);
    XelpPutc(x, 'x');
    XelpPrompt(x);
    XelpRestart(x);
#ifdef XELP_ENABLE_CLI
    XelpParse(x, "a b c", 5);
    XelpDiscardInput(x);
#endif
}

int main(void)
{
    XELPRESULT r;
    size_t i;

    for (i = 0; i < sizeof(g.b); i++) g.b[i] = 0xA5;
    r = XelpInit(&g.x, "app");
    printf("  app sizeof(XELP)=%u, library sizeof(XELP)=%u, XelpInit=%d\n",
           (unsigned)sizeof(XELP), (unsigned)layout_lib_sizeof(), r);
#ifdef EXPECT_SAME_SIZE
    CHECK(sizeof(XELP) == layout_lib_sizeof(), "the test needs equal sizes (adjust its settings)");
#endif
#ifdef EXPECT_MATCH
    CHECK(r == XELP_S_OK, "matching settings: XelpInit succeeds");
    XELP_SET_FN_OUT(g.x, &out);
    CHECK(XelpParseKey(&g.x, 'a') == XELP_S_OK, "matching settings: input works");
    drive(&g.x);
    CHECK(guard_intact(sizeof(XELP)), "matching settings: nothing written past the console");
#else
    CHECK(r == XELP_E_LAYOUT, "different settings: XelpInit returns XELP_E_LAYOUT");
    CHECK(g.x.mLayout == 0, "different settings: the console is marked refused");
    CHECK(guard_intact(sizeof(g.x.mLayout)), "different settings: XelpInit writes nothing past mLayout");
    /* the application keeps going as if it had worked */
    XELP_SET_FN_OUT(g.x, &out);
    for (i = sizeof(g.x.mLayout); i < sizeof(g.b); i++) g.b[i] = 0xA5;
    CHECK(XelpParseKey(&g.x, 'a') == XELP_E_LAYOUT, "different settings: input is refused");
    drive(&g.x);
    CHECK(guard_intact(sizeof(g.x.mLayout)), "different settings: no call touches the console");

    {
        XELP *heap = (XELP *)malloc(sizeof(XELP));   /* exactly the application's size */
        if (heap) {
            CHECK(XelpInit(heap, "heap") == XELP_E_LAYOUT, "different settings: a heap console is refused");
            drive(heap);
            free(heap);
        }
    }
#endif
    return fails ? 1 : 0;
}
