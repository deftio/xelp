/*
 * freestanding_probe.cpp -- exercises the portable wrapper with no platform
 * and no C++ standard library (-ffreestanding -nostdinc++ -fno-exceptions
 * -fno-rtti).  tools/cpp-check.sh requires every undefined symbol in this
 * object to be xelp's own C API: no operator new/delete, no __cxa_guard_*,
 * no malloc, no exception or RTTI runtime.
 */
#include "XelpCLI.h"

static void out(XELP*, char) {}
static XELPRESULT h(XelpCLI& c, int argc, const char**) { c.println(argc); return XELP_S_OK; }
static void hv(XelpCLI& c, int, const char**) { c.printNum(-1, XELP_NUM_HEX | XELP_NUM_PFX); }
static XELPRESULT kk(XelpCLI& c, XELPKEYCODE) { c.r1() = 1; return XELP_S_OK; }
static XELPRESULT unk(XelpCLI& c, const char* l, int n) { c.print(l, n); return XELP_S_OK; }

XELP_CMD_TABLE(kCmds,
    XELP_CMD(h, "h", ""),
    { &XelpCLI::cmd<&hv>, "hv", "" }
);
XELP_KEY_TABLE(kKeys,
    XELP_KEY(kk, 'k', ""),
    { &XelpCLI::key<&kk>, 'K', "" }
);
static_assert(sizeof kCmds / sizeof kCmds[0] == 3 && kCmds[2].mFunPtr == nullptr,
              "XELP_CMD_TABLE appends one terminator");
static_assert(sizeof kKeys / sizeof kKeys[0] == 3 && kKeys[2].mFunPtr == nullptr,
              "XELP_KEY_TABLE appends one terminator");

XelpCLI gConsoles[2];      /* globals: constant-free construction, no guard */

int xelp_freestanding_probe(char c)
{
    for (int i = 0; i < 2; i++) {
        gConsoles[i].init("probe", &out);
        gConsoles[i].commands(kCmds);
        gConsoles[i].keys(kKeys);
        gConsoles[i].onUnknown(&unk);
    }
    XelpCLI copy(gConsoles[0]);
    gConsoles[1] = copy;
    gConsoles[0].run("h 1 2; hv");
    gConsoles[1].parseKey(c);
    gConsoles[1].println(42u);
    gConsoles[1].discardInput();
    return gConsoles[0].r0() + copy.r1();
}
