// layout_app_cpp.cpp -- the C++ wrapper built with settings other than the
// library's (issue #36, item 1): init() reports XELP_E_LAYOUT and the
// console stays inert.  Built by tools/config-tests.sh.
#include <stdio.h>
#include "XelpCLI.h"

static int gOut;
static void out(XELP*, char) { gOut++; }

static XelpCLI cli;   // the constructor's XelpInit is refused too

int main()
{
    int fails = 0;
    XELPRESULT r = cli.init("app", &out);
#ifdef EXPECT_MATCH
    if (r != XELP_S_OK) { printf("  FAIL matching settings: init() succeeds\n"); fails++; }
#else
    if (r != XELP_E_LAYOUT) { printf("  FAIL init() returns XELP_E_LAYOUT (got %d)\n", r); fails++; }
    if (cli.parseKey('a') != XELP_E_LAYOUT) { printf("  FAIL parseKey() is refused\n"); fails++; }
    cli.print("hello");
    cli.println('x');
    cli.prompt();
    cli.restart();
    if (gOut != 0) { printf("  FAIL a refused console prints nothing (%d bytes)\n", gOut); fails++; }
#endif
    return fails ? 1 : 0;
}
