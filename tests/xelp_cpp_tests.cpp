/*
 * xelp_cpp_tests.cpp -- unit tests for the C++ wrapper (XelpCLI.h) and the
 * Arduino layer (XelpArduino.h, against tests/cpp/arduino_stub).
 *
 * Built and run by `make tests-cpp` (tools/cpp-check.sh) with g++ and
 * clang++, -std=c++11 and -std=c++17, -Wall -Wextra -Wpedantic -Werror
 * -fno-exceptions -fno-rtti, linked against xelp.c compiled as C.
 * Every feature is exercised with at least two consoles.
 */

#include <Arduino.h>          /* tests/cpp/arduino_stub, first, as in a sketch (defines F()) */
#include "xelp.h"
#include "XelpCLI.h"
#include "XelpArduino.h"

#include "jumpbug_unit_test_fw.h"

#include <stdio.h>
#include <stddef.h>
#include <type_traits>        /* tests only: the headers themselves use no std library */

#ifndef XELP_CPP_TEST_LOG       /* -DXELP_CPP_TEST_LOG: each compiler and standard its own */
#define XELP_CPP_TEST_LOG "build/xelp-cpp-test-log.yaml"
#endif

/* ---- layout and type rules ------------------------------------------- */

static_assert(std::is_standard_layout<XelpCLI>::value, "XelpCLI must be standard-layout (from() relies on it)");
static_assert(sizeof(XelpCLI) <= sizeof(XELP) + 3 * sizeof(void*),
              "XelpCLI is the XELP plus two pointers (hook, adapter association), plus padding");
static_assert(!std::is_convertible<XelpArduino&, XelpCLI&>::value, "no implicit XelpArduino -> XelpCLI");
static_assert(!std::is_convertible<XelpArduino*, XelpCLI*>::value, "no implicit XelpArduino* -> XelpCLI*");
static_assert(std::is_same<XelpCLI::Cmd, XELPCLIFuncMapEntry>::value, "Cmd is the core table entry");
static_assert(std::is_same<XelpCLI::Key, XELPKeyFuncMapEntry>::value, "Key is the core table entry");

/* ---- JumpBug glue --------------------------------------------------------- */

int check(bool ok, const char* msg, int line)
{
    return JumpBug_LogTestF(ok ? JB_PASS : JB_FAIL, msg, __FILE__, line);
}
#define CHECK(cond, msg) check((cond), (msg), __LINE__)

/* ---- MemPort: one output function for every console --------------------- */

struct MemPort {
    char buf[2048];
    int  n;
    MemPort() : n(0) { buf[0] = 0; }
    void clear() { n = 0; buf[0] = 0; }
    void put(char c) { if (n < (int)sizeof(buf) - 1) { buf[n++] = c; buf[n] = 0; } }
    bool has(const char* s) const {
        int k = XelpStrLen(s);
        for (int i = 0; i + k <= n; i++) {
            int j = 0;
            while (j < k && buf[i + j] == s[j]) j++;
            if (j == k) return true;
        }
        return false;
    }
    bool empty() const { return n == 0; }
};

/* the port is the application's context for the console */
static void memOut(XELP* x, char c)
{
    MemPort* p = static_cast<MemPort*>(XelpCLI::from(x).appPtr());
    if (p) p->put(c);
}
static MemPort gErrPort;
static void memErr(XELP*, char c) { gErrPort.put(c); }

static void typeLine(XelpCLI& c, const char* s) { while (*s) c.parseKey(*s++); }

/* ---- handlers -------------------------------------------------------------- */

XELPRESULT c_raw(XELP* x, const char* args, int len)        /* C signature */
{
    XelpCLI& c = XelpCLI::from(x);
    c.print("[");
    c.print(args, len);
    c.print("]");
    return XELP_S_OK;
}
XELPRESULT c_fail(XELP*, const char*, int) { return XELP_E_ERR; }

XELPRESULT h_add(XelpCLI& c, int argc, const char** argv)
{
    XELPNUM a, b;
    if (argc != 3 || XelpCLI::argNum(argv, argc, 1, &a) != XELP_S_OK ||
        XelpCLI::argNum(argv, argc, 2, &b) != XELP_S_OK)
        return XELP_E_ERR;
    c.r1() = (XELPREG)(a + b);
    c.println(a + b);
    return XELP_S_OK;
}
void h_hello(XelpCLI& c, int, const char**) { c.println("hello"); }
XELPRESULT h_led(XelpCLI& c, int argc, const char** argv)
{
    XELPNUM n;
    if (argc < 3 || XelpCLI::argNum(argv, argc, 1, &n) != XELP_S_OK) return XELP_E_ERR;
    c.print("led");
    c.print((int)n);
    c.println(XelpCLI::argIs(argv, argc, 2, "on") ? " on" : " off");
    return XELP_S_OK;
}
XELPRESULT h_argc(XelpCLI& c, int argc, const char**) { c.r2() = argc; return XELP_S_OK; }
void k_star(XelpCLI& c, XELPKEYCODE) { c.print('*'); }

XELP_CMD_TABLE(kCmds,
    XELP_CMD(c_raw,   "raw",   "echo the raw line"),
    { &c_fail,       "fail",  "always fails" },
    XELP_CMD(h_add,   "add",   "add <a> <b>"),
    XELP_CMD(h_hello, "hello", "void handler"),
    XELP_CMD(h_led,   "led",   "led <n> on|off"),
    XELP_CMD(h_argc,  "argc",  "count args")
);
XELPRESULT k_raw(XELP* x, XELPKEYCODE k) { XelpCLI::from(x).r1() = (XELPREG)(k == XELP_KEYCODE_UP ? 7 : 0); return XELP_W_WARN; }
XELPRESULT k_bang(XelpCLI& c, XELPKEYCODE) { c.r2() = 9; return XELP_S_OK; }
XELP_KEY_TABLE(kKeys,
    XELP_KEY(k_star, '*',             "print a star"),
    XELP_KEY(k_bang, '!',             "XELPRESULT handler"),
    XELP_KEY(k_raw,  XELP_KEYCODE_UP, "C key handler")
);

static int gHookHits;
XELPRESULT h_unknown(XelpCLI& c, const char* line, int len)
{
    gHookHits++;
    c.print("?");
    c.print(line, len);
    return XELP_W_WARN;
}

void setup2(XelpCLI& a, MemPort& pa, XelpCLI& b, MemPort& pb)
{
    pa.clear(); pb.clear();
    a.init("about-A", &memOut); a.setAppPtr(&pa); a.commands(kCmds); a.keys(kKeys);
    b.init("about-B", &memOut); b.setAppPtr(&pb); b.commands(kCmds); b.keys(kKeys);
}

/* ---- tests: portable wrapper ---------------------------------------------- */

int t_identity_and_layout()
{
    XelpCLI a, b;
    static MemPort pa, pb;     /* stored as app pointers below */
    setup2(a, pa, b, pb);
    CHECK(static_cast<void*>(&a) == static_cast<void*>(a.raw()), "the XELP is at offset 0");
    CHECK(&XelpCLI::from(a.raw()) == &a && &XelpCLI::from(b.raw()) == &b, "from() recovers each console");
    a.setAppPtr(nullptr);
    CHECK(&XelpCLI::from(a.raw()) == &a, "from() does not depend on appPtr");
    CHECK(XELP_GET_APP_PTR(*b.raw()) == static_cast<void*>(&pb), "C macro and C++ accessor share the slot");
    XELP_SET_APP_PTR(*b.raw(), &pa);
    CHECK(b.appPtr() == static_cast<void*>(&pa), "C macro write is visible to appPtr()");
    b.init("again", &memOut);
    CHECK(b.appPtr() == nullptr, "init() clears the application pointer");
    return JB_PASS;
}

int t_two_consoles_one_table()
{
    XelpCLI a, b;
    MemPort pa, pb;
    setup2(a, pa, b, pb);
    /* interleave typed input byte by byte */
    /* (each string is only indexed below its own length) */
    const char* la = "hello\n";
    const char* lb = "add 2 40\n";
    const int na = static_cast<int>(XelpStrLen(la));
    const int nb = static_cast<int>(XelpStrLen(lb));
    for (int i = 0; i < na || i < nb; i++) {
        if (i < na) a.parseKey(la[i]);
        if (i < nb) b.parseKey(lb[i]);
    }
    CHECK(pa.has("hello") && !pa.has("42"), "console A output stays on A");
    CHECK(pb.has("42") && !pb.has("hello"), "console B output stays on B");
    CHECK(b.r1() == 42 && a.r1() == 0, "registers are per console");
    pa.clear(); pb.clear();
    a.help();
    CHECK(pa.has("about-A") && pb.empty(), "help goes to the calling console");
    pa.clear();
    typeLine(a, "help\n");
    CHECK(pa.has("add <a> <b>") && pb.empty(), "built-in help from a C++ table");
#if XELP_HELP_PAD > 0 && defined(XELP_HELP_CMD)
    /* longest name is "hello" (5): descriptions start at column 7 */
    CHECK(pa.has("\nadd    add <a> <b>\n") && pa.has("\nhello  void handler\n") &&
          pa.has("\n" XELP_HELP_CMD "   " XELP_HELP_CMD_STR "\n"),
          "TIO-20: help aligns descriptions past the longest name");
#endif
    pa.clear();
    typeLine(a, "hello\n");
    CHECK(pa.has(XELP_CLI_PROMPT) && pb.empty(), "prompt on the right console");
#ifdef XELP_CLI_PROMPT
    /* per-console prompts in the default build, changed at run time */
    pa.clear(); pb.clear();
    a.setPrompt("ser1>");
    b.setPrompt("ble>");
    a.parseKey('\n');
    b.parseKey('\n');
    CHECK(pa.has("\nser1>") && !pa.has("ble>") && pb.has("\nble>") && !pb.has("ser1>"),
          "TIO-21: setPrompt gives each console its own prompt");
    pa.clear();
    a.setPrompt(nullptr);
    a.parseKey('\n');
    CHECK(pa.n == 1 && pa.has("\n"), "TIO-21: setPrompt(nullptr) prints no prompt");
    a.setPrompt(XELP_CLI_PROMPT);
    b.setPrompt(XELP_CLI_PROMPT);
#endif
    /* masked echo and cursor edits stay per console */
    pa.clear(); pb.clear();
    a.echo('*');
    typeLine(a, "abc");
    typeLine(b, "xyz");
    CHECK(pa.has("***") && !pa.has("abc") && pb.has("xyz"), "masked echo per console");
    a.parseKey(0x1B); a.parseKey('['); a.parseKey('D');
    a.parseKey('Q');
    CHECK(pb.has("xyz") && !pb.has("Q") && !pa.has("Q"), "cursor edits redraw masked, on their own console");
    a.discardInput(); b.discardInput();
    a.echo(XELP_ECHO_NORMAL);
#if defined(XELP_ENABLE_HISTORY) && defined(XELP_ENABLE_LINE_EDIT)
    typeLine(a, "hello\n");
    pa.clear(); pb.clear();
    a.parseKey(0x1B); a.parseKey('['); a.parseKey('A');
    CHECK(pa.has("hello") && pb.empty(), "history redraw on its own console");
    a.discardInput();
#endif
    pa.clear(); pb.clear();
    a.parseKey(XELPKEY_KEY);
    a.parseKey('*');
    CHECK(pa.has("*") && pb.empty(), "key<&fn> runs on the pressing console");
    a.r1() = 0; a.r2() = 0;
    a.parseKey('!');
    CHECK(a.r2() == 9 && a.r0() == XELP_S_OK, "XELP_KEY binds an XELPRESULT handler");
    a.parseKey(0x1B); a.parseKey('['); a.parseKey('A');
    CHECK(a.r1() == 7 && a.r0() == XELP_W_WARN, "XELP_KEY binds a C key handler and a multi-byte keycode");
    return JB_PASS;
}

int t_results_and_run()
{
    XelpCLI a, b;
    MemPort pa, pb;
    setup2(a, pa, b, pb);
    CHECK(a.run("fail") == XELP_S_OK && a.r0() == XELP_E_ERR, "run() returns the parse status; r0() the command's");
    CHECK(a.run("hello") == XELP_S_OK && a.r0() == XELP_S_OK, "void handler reports XELP_S_OK");
    a.run("add 1 2");
    CHECK(a.r0() == XELP_S_OK && a.r1() == 3, "XELPRESULT handler reaches r0()");
    a.run("add x y");
    CHECK(a.r0() == XELP_E_ERR, "an error result reaches r0()");
    a.run("hello; add 5 5");
    CHECK(a.r1() == 10 && pa.has("hello"), "two commands on one line");
    static const char kScript[] = "raw act {\"action\":\"pal-iron\",\"value\":0}";
    pa.clear();
    a.run(kScript);
    CHECK(pa.has("[raw act {\"action\":\"pal-iron\",\"value\":0}]"), "raw span from a const script");
    pa.clear();
    typeLine(a, "raw act {\"action\":\"pal-iron\",\"value\":0}\n");
    CHECK(pa.has("[raw act {\"action\":\"pal-iron\",\"value\":0}]"), "raw span from typed input");
    pa.clear();
    a.run("raw \"a;b#c\" tail; hello # comment");
    CHECK(pa.has("[raw \"a;b#c\" tail]") && pa.has("hello") && !pa.has("comment"), "quoted ; and # stay in the span");
    return JB_PASS;
}

int t_unknown_hook()
{
    XelpCLI a, b;
    MemPort pa, pb;
    setup2(a, pa, b, pb);
    a.run("nope");
    CHECK(a.r0() == XELP_E_CMDNOTFOUND, "no hook: XELP_E_CMDNOTFOUND");
    gHookHits = 0;
    a.onUnknown(&h_unknown);
    a.run("zap 1 2");
    CHECK(gHookHits == 1 && a.r0() == XELP_W_WARN && pa.has("?zap 1 2"), "hook gets the raw line, result in r0()");
    b.run("zap");
    CHECK(gHookHits == 1 && b.r0() == XELP_E_CMDNOTFOUND, "hooks are per console");
    a.commands(nullptr);
    a.run("zap");
    CHECK(gHookHits == 2, "hook runs with no table");
    a.onUnknown(nullptr);
    a.run("zap");
    CHECK(gHookHits == 2 && a.r0() == XELP_E_CMDNOTFOUND, "nullptr clears the hook");
    a.commands(kCmds);
    a.onUnknown(&h_unknown);
    pa.clear();
    a.run("raw 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20");
    CHECK(pa.has("20]"), "a C-signature handler gets the long line");
    a.run("argc 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20");
    CHECK(a.r0() == XELP_E_ERR, "an argv handler reports XELP_E_ERR past XELP_MAX_EASY_ARGV");
    pa.clear();
    a.run("zz 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20");
    CHECK(pa.has("20"), "the hook gets the long line");
    return JB_PASS;
}

XELPRESULT big(XelpCLI& c, int, const char**) { c.r3() = 7; return XELP_S_OK; }
int t_big_table()
{
    static const char* names[] = { "c00","c01","c02","c03","c04","c05","c06","c07","c08","c09",
                                   "c10","c11","c12","c13","c14","c15","c16","c17","c18","c19",
                                   "c20","c21","c22","c23","c24","c25","c26","c27","c28","c29",
                                   "c30","c31","c32","c33","c34","c35","c36","c37","c38","c39" };
    static XelpCLI::Cmd table[41];
    for (int i = 0; i < 40; i++) { table[i].mFunPtr = &XelpCLI::cmd<&big>; table[i].mpCmd = names[i]; table[i].mpHelpString = ""; }
    table[40].mFunPtr = nullptr; table[40].mpCmd = nullptr; table[40].mpHelpString = nullptr;
    XelpCLI a;
    MemPort pa;
    a.init("big", &memOut); a.setAppPtr(&pa); a.commands(table);
    a.run("c39");
    CHECK(a.r3() == 7 && a.r0() == XELP_S_OK, "40-entry table: no cap");
    return JB_PASS;
}

int t_echo_mute_print()
{
    XelpCLI a, b;
    MemPort pa, pb;
    setup2(a, pa, b, pb);
    a.echo('*');
    a.outputEnable(false);
    CHECK(!a.outputEnabled(), "mute reads back");
    a.println(42);
    a.printNum(-7, XELP_NUM_ZPAD | 4);
    CHECK(pa.empty(), "muted console prints nothing");
    a.outputEnable(true);
    CHECK(a.echoMode() == '*', "mask survives mute and unmute");
    a.println(42);
    a.printNum(-7, XELP_NUM_ZPAD | 4);
    a.printUNum(0xbeefu, XELP_NUM_HEX | XELP_NUM_PFX);
    b.println(43u);
    CHECK(pa.has("42\n-007") && pa.has("0xbeef") && pb.has("43\n") && !pa.has("43"), "numbers reach the right console");
    XELPNUM big = XELPNUM_MAX;
    pa.clear();
    a.print(big);
    CHECK(!pa.empty(), "XELPNUM prints through print()");
    pa.clear();
    a.print('c'); a.print("str"); a.print("spanXX", 4); a.print("zz", 0); a.println();
    CHECK(pa.has("cstrspan\n"), "char, string, exact span, empty span");
    gErrPort.clear();
    a.setErrorOutput(&memErr);
    a.outputEnable(false);
    a.err("diag");
    a.outputEnable(true);
    CHECK(gErrPort.has("diag") && !pa.has("diag"), "err() ignores mute and stays off the console");
    return JB_PASS;
}

int t_copy_and_reinit()
{
    XelpCLI a, b;
    MemPort pa, pb, pc;
    setup2(a, pa, b, pb);
    b.r1() = 11; b.r2() = 22; b.r3() = 33;
    typeLine(a, "add 4");
    XelpCLI c(a);                          /* copy mid-line */
    CHECK(c.appPtr() == static_cast<void*>(&pa), "copy shares the application pointer at first");
    c.setAppPtr(&pc);
    CHECK(a.appPtr() == static_cast<void*>(&pa), "rebinding the copy leaves the original alone");
    typeLine(a, " 1\n");
    typeLine(c, " 2\n");
    CHECK(a.r1() == 5 && c.r1() == 6, "each copy finishes its own line");
    CHECK(pa.has("\n5\n") && pc.has("\n6\n") && !pa.has("\n6\n"), "copy output goes to its own port");
    CHECK(&XelpCLI::from(c.raw()) == &c && &XelpCLI::from(a.raw()) == &a, "from() after copy");
    XelpCLI d;
    d = c;
    XelpCLI& dr = d;
    d = dr;                                /* self-assignment */
    d.setAppPtr(&pc);
    pc.clear();
    d.run("hello");
    CHECK(pc.has("hello") && &XelpCLI::from(d.raw()) == &d, "assignment and self-assignment");
    a.init("reset", &memOut);
    CHECK(a.appPtr() == nullptr && a.r0() == 0, "init() fully resets");
    CHECK(b.r1() == 11 && b.r2() == 22 && b.r3() == 33 && b.appPtr() == static_cast<void*>(&pb),
          "the other console is unaffected");
    b.run("hello");
    CHECK(pb.has("hello") && &XelpCLI::from(b.raw()) == &b, "and still works");
    b.setOutput(&memErr);
    gErrPort.clear(); pb.clear();
    b.run("hello");
    CHECK(gErrPort.has("hello") && pb.empty(), "rebinding output moves only that console");
    return JB_PASS;
}

/* ---- tests: Arduino layer ---------------------------------------------- */

struct StubStream : public Stream {
    MemPort out;
    const char* in;
    StubStream() : in("") {}
    size_t write(uint8_t c) override { out.put((char)c); return 1; }
    using Print::write;
    int available() override { return *in ? 1 : 0; }
    int read() override { return *in ? (unsigned char)*in++ : -1; }
};

struct Temp : public Printable {
    size_t printTo(Print& p) const override { return p.print("T=21"); }
};

static int t_arduino_crlf()
{
    StubStream normal, errors;
    XelpArduino cli;
    cli.begin("terminal", normal);
    cli.errOutput(errors);
    cli.parseKey('\n');
    cli.println("print");
    CHECK(cli.crlfEnabled() && normal.out.has("\r\nxelp>print\r\n") && !normal.out.has("\r\r"),
          "TIO-14: begin turns CR LF on, so Enter and println agree");

    normal.out.clear();
    cli.crlf(false);
    cli.parseKey('\n');
    cli.println("print");
    CHECK(!cli.crlfEnabled() && normal.out.has("\nxelp>print\r\n") && !normal.out.has("\r\nxelp"),
          "TIO-14: crlf(false) leaves xelp's output raw");

    normal.out.clear();
    cli.crlf(true);
    cli.parseKey('\n');
    XelpOut(cli.raw(), "one\r", 0);
    cli.write('\n');
    cli.println("two");
    cli.write('\n');
    const char* expected = "\r\nxelp>one\r\ntwo\r\n\r\n";
    CHECK(cli.crlfEnabled() && normal.out.n == XelpStrLen(expected) && normal.out.has(expected),
          "TIO-14: Enter, C, and Print agree across split writes");

    normal.out.clear();
    cli.write('\r');
    cli.outputEnable(false);
    cli.write('x');
    cli.err("raw\n");
    cli.outputEnable(true);
    cli.write('\n');
    CHECK(normal.out.n == 2 && normal.out.has("\r\n"), "TIO-14: mute preserves previous output byte");
    CHECK(errors.out.n == 4 && errors.out.has("raw\n"), "TIO-13: errors retain raw bytes");

    cli.write('\r');
    normal.out.clear();
    XelpArduino copy(cli), assigned;
    assigned = cli;
    copy.write('\n');
    assigned.write('\n');
    CHECK(copy.crlfEnabled() && assigned.crlfEnabled() && normal.out.n == 4 && normal.out.has("\r\n\r\n"),
          "TIO-15: copies retain policy with fresh previous-byte state");
    normal.out.clear();
    cli.crlf(false);
    cli.crlf(true);
    cli.write('\n');
    CHECK(normal.out.n == 2 && normal.out.has("\r\n"), "TIO-14: toggling policy resets previous byte");
    normal.out.clear();
    cli.crlf(false);
    cli.begin("new session", normal);
    CHECK(cli.crlfEnabled(), "TIO-14: begin restores the CR LF default");
    cli.crlf(false);
    const uint8_t raw[] = {0, 0xff, '\n'};
    CHECK(cli.write(raw, sizeof raw) == sizeof raw && normal.out.n == 3 &&
          normal.out.buf[0] == 0 && (unsigned char)normal.out.buf[1] == 0xff && normal.out.buf[2] == '\n',
          "TIO-14: with crlf(false), binary output stays raw");
#if XELP_HELP_PAD > 0 && defined(XELP_HELP_CMD)
    cli.crlf(true);
    normal.out.clear();
    cli.help();
    CHECK(normal.out.has("\r\n" XELP_HELP_CMD "  " XELP_HELP_CMD_STR "\r\n"),
          "TIO-20: help lines end in CR LF when crlf(true) is set");
#endif
#ifdef XELP_CLI_PROMPT
    normal.out.clear();
    cli.setPrompt("ble>");
    cli.parseKey('\n');
    CHECK(normal.out.has("\nble>") && !normal.out.has(XELP_CLI_PROMPT),
          "TIO-21: XelpArduino setPrompt works in the default build");
#endif
    return XELP_S_OK;
}

void a_temp(XelpArduino& c, int, const char**) { c.println(36.5, 2); }
XELPRESULT a_who(XelpArduino& c, int, const char**) { c.print(static_cast<const char*>(c.appPtr())); return XELP_S_OK; }
XELPRESULT a_rawc(XELP* x, const char*, int)
{
    XelpArduino* a = XelpArduino::from(x);
    if (!a) return XELP_E_ERR;
    a->print(Temp());
    return XELP_S_OK;
}
static int gAUnknown;
XELPRESULT a_unknown(XelpArduino& c, const char* line, int len) { gAUnknown++; c.write(line, (size_t)len); return XELP_W_WARN; }

XELP_CMD_TABLE(kArduinoCmds,
    XELP_CMD(a_temp, "temp", "float via Print"),
    XELP_CMD(a_who,  "who",  "who am i"),
    XELP_CMD(h_add,  "add",  "portable handler"),
    XELP_CMD(a_rawc, "rawc", "C handler")
);

int t_arduino_two_consoles()
{
    StubStream s1, s2;
    XelpArduino usb, ble;
    char nUsb[] = "usb", nBle[] = "ble";
    usb.begin("My Device", s1); usb.commands(kArduinoCmds); usb.setAppPtr(nUsb);
    ble.begin("My Device", s2); ble.commands(kArduinoCmds); ble.setAppPtr(nBle);
    CHECK(XelpArduino::from(usb.raw()) == &usb && XelpArduino::from(ble.raw()) == &ble, "adapter identity");
    s1.in = "who\n";
    s2.in = "temp\nadd 1 1\n";
    usb.poll(); ble.poll();
    CHECK(s1.out.has("usb") && !s1.out.has("ble") && !s2.out.has("usb"), "who reports the invoking console");
    CHECK(s2.out.has("36.50") && s2.out.has("\r\n2\r\n") && !s1.out.has("36.50"), "Print float and portable handler on BLE only");
    s1.out.clear();
    usb.println(42);
    usb.print("str");
    usb.print(Temp());
    usb.write("buf", 3);
    CHECK(s1.out.has("42\r\nstrT=21buf") && !s2.out.has("strT"), "Print overloads go to this console");
    s1.out.clear();
    usb.outputEnable(false);
    usb.println(42);
    usb.println(36.5, 2);
    CHECK(s1.out.empty(), "muted Arduino console prints nothing");
    usb.outputEnable(true);
    s1.out.clear();
    usb.run("rawc");
    CHECK(s1.out.has("T=21"), "C handler reaches Print through XelpArduino::from");
    gAUnknown = 0;
    usb.onUnknown(&a_unknown);
    usb.run("zap 9");
    CHECK(gAUnknown == 1 && usb.r0() == XELP_W_WARN && s1.out.has("zap 9"), "Arduino onUnknown");
    usb.onUnknown(nullptr);
    usb.run("zap");
    CHECK(gAUnknown == 1 && usb.r0() == XELP_E_CMDNOTFOUND, "onUnknown(nullptr) clears");
    StubStream e;
    ble.errOutput(e);
    ble.outputEnable(false);
    ble.err("oops");
    CHECK(e.out.has("oops") && !s2.out.has("oops"), "errOutput gets diagnostics while muted");
    return JB_PASS;
}

void ak_print(XelpArduino& c, XELPKEYCODE) { c.print(36.5, 1); }
XELPRESULT ak_who(XelpArduino& c, XELPKEYCODE) { c.print((const char*)c.appPtr()); return XELP_W_WARN; }
XELP_KEY_TABLE(kArduinoKeys,
    XELP_KEY(ak_print, 't', "float via Print"),
    XELP_KEY(ak_who,   'w', "who am i"),
    XELP_KEY(k_bang,   '!', "portable handler")
);

int t_arduino_keys()
{
    StubStream s1, s2;
    XelpArduino usb, ble;
    char nUsb[] = "usb", nBle[] = "ble";
    usb.begin("k", s1); usb.keys(kArduinoKeys); usb.setAppPtr(nUsb);
    ble.begin("k", s2); ble.keys(kArduinoKeys); ble.setAppPtr(nBle);
    usb.parseKey(XELPKEY_KEY); ble.parseKey(XELPKEY_KEY);
    usb.parseKey('t'); ble.parseKey('w');
    CHECK(s1.out.has("36.5") && usb.r0() == XELP_S_OK && !s2.out.has("36.5"), "XELP_KEY binds a void XelpArduino& handler");
    CHECK(s2.out.has("ble") && ble.r0() == XELP_W_WARN && !s1.out.has("ble"), "XELP_KEY binds an XELPRESULT XelpArduino& handler");
    usb.r2() = 0;
    usb.parseKey('!');
    CHECK(usb.r2() == 9, "XELP_KEY binds a portable XelpCLI& handler on XelpArduino");
    return JB_PASS;
}

int t_arduino_common_table_and_copies()
{
    StubStream s1;
    XelpArduino ar;
    ar.begin("ar", s1); ar.commands(kCmds);
    XelpCLI pc;
    MemPort pp;
    pc.init("pc", &memOut); pc.setAppPtr(&pp); pc.commands(kCmds);
    ar.run("add 3 4"); pc.run("add 5 6");
    CHECK(ar.r1() == 7 && pc.r1() == 11 && s1.out.has("7") && pp.has("11"), "common table on both wrapper types");
    pc.commands(kArduinoCmds);
    pc.run("temp");
    CHECK(pc.r0() == XELP_E_ERR, "Arduino thunk on a standalone XelpCLI returns XELP_E_ERR");
    CHECK(XelpArduino::from(pc.raw()) == nullptr, "from() is nullptr for a plain XelpCLI");
    char nOrig[] = "orig", nCopy[] = "copy";
    ar.commands(kArduinoCmds);
    ar.setAppPtr(nOrig);
    XelpArduino cp(ar);
    CHECK(XelpArduino::from(cp.raw()) == &cp && XelpArduino::from(ar.raw()) == &ar, "copy binds to itself");
    StubStream s2;
    cp.begin("copy", s2);
    cp.commands(kArduinoCmds);
    cp.setAppPtr(nCopy);
    s1.out.clear(); s2.out.clear();
    s1.in = "who\n"; s2.in = "who\n";
    ar.poll(); cp.poll();
    CHECK(s1.out.has("orig") && s2.out.has("copy") && !s1.out.has("copy"), "copies interleave on their own streams");
    StubStream s3;
    XelpArduino tmp;
    tmp.begin("t", s3);
    XelpArduino as;
    as = tmp;
    XelpArduino& asr = as;
    as = asr;                                  /* self-assignment */
    CHECK(XelpArduino::from(as.raw()) == &as && XelpArduino::from(tmp.raw()) == &tmp, "assignment rebinds the association");
    as.print("x");
    CHECK(s3.out.has("x"), "assigned adapter writes to the assigned stream");
    return JB_PASS;
}

/* ---- 0.4.5: prompt, restart, one unknown hook, extern tables (issue #36) ---- */

/* what a header would declare; the definition below must match it */
extern const XelpCLI::Cmd kExternCmds[];
extern const XelpCLI::Key kExternKeys[];
XELP_CMD_TABLE_EXTERN(kExternCmds,
    XELP_CMD(h_add, "add", "add <a> <b>"),
    { &c_fail, "fail", "always fails" }
);
XELP_KEY_TABLE_EXTERN(kExternKeys,
    XELP_KEY(k_star, '*', "print a star")
);
static_assert(sizeof kExternCmds / sizeof kExternCmds[0] == 3 && kExternCmds[2].mFunPtr == nullptr,
              "XELP_CMD_TABLE_EXTERN appends one terminator");

static int gCUnknown;
XELPRESULT c_unknown(XELP* x, const char* line, int len) { gCUnknown++; XelpCLI::from(x).print(line, len); return XELP_W_WARN; }

int t_session_045()
{
    XelpCLI c;
    MemPort p;
    CHECK(c.init("s", &memOut) == XELP_S_OK, "init() returns XELP_S_OK with matching settings");
    c.setAppPtr(&p);
    c.commands(kExternCmds);
    c.keys(kExternKeys);

    /* prompt() */
    CHECK(c.prompt() == XELP_S_OK, "prompt() returns XELP_S_OK");
#ifdef XELP_CLI_PROMPT
    CHECK(p.n == XelpStrLen(XELP_CLI_PROMPT) && p.has(XELP_CLI_PROMPT), "TIO-21: prompt() prints the prompt only");
#endif
    c.run("add 2 3");
    CHECK(c.r0() == XELP_S_OK && c.r1() == 5, "an extern table defined with XELP_CMD_TABLE_EXTERN runs");

    /* restart(): session state cleared, setup kept */
    typeLine(c, "add 1 1\n");
    typeLine(c, "half");
    c.echo('*');
    c.r1() = 9;
    CHECK(c.restart() == XELP_S_OK, "restart() returns XELP_S_OK");
    CHECK(c.r1() == 0 && c.echoMode() == XELP_ECHO_NORMAL && c.appPtr() == &p, "restart() clears registers and the mask, keeps appPtr");
    p.clear();
    typeLine(c, "add 4 4\n");
    CHECK(c.r1() == 8, "restart() keeps the table, and the pending line is gone");

    /* one hook name, two handler forms, nullptr clears, last one wins */
    gCUnknown = 0; gHookHits = 0;
    c.onUnknown(&c_unknown);
    c.run("zap");
    CHECK(gCUnknown == 1 && c.r0() == XELP_W_WARN, "onUnknown() takes a C-signature handler");
    c.onUnknown(&h_unknown);
    c.run("zap");
    CHECK(gCUnknown == 1 && gHookHits == 1, "the last onUnknown() wins");
    c.setDefaultCommandHandler(&c_unknown);
    c.run("zap");
    CHECK(gCUnknown == 2 && gHookHits == 1, "setDefaultCommandHandler() is the same hook");
    c.onUnknown(nullptr);
    c.run("zap");
    CHECK(gCUnknown == 2 && c.r0() == XELP_E_CMDNOTFOUND, "onUnknown(nullptr) clears either form");

    /* the Arduino layer: prompt, restart, C hook, and the wrong-wrapper message */
    StubStream s;
    XelpArduino a;
    CHECK(a.begin("a", s) == XELP_S_OK && a.crlfEnabled(), "begin() returns XELP_S_OK and turns CR LF on");
    a.prompt();
#ifdef XELP_CLI_PROMPT
    CHECK(s.out.has(XELP_CLI_PROMPT) && !s.out.has("\n"), "TIO-21: XelpArduino prompt() prints the prompt only");
#endif
    a.onUnknown(&c_unknown);
    a.run("zip");
    CHECK(gCUnknown == 3, "XelpArduino onUnknown() takes a C-signature handler");
    a.crlf(false);
    a.echo('*');
    a.restart();
    CHECK(!a.crlfEnabled() && a.echoMode() == XELP_ECHO_NORMAL, "XelpArduino restart() keeps crlf and clears the mask");

    XelpCLI plain;
    MemPort pp;
    plain.init("p", &memOut, &memErr);
    plain.setAppPtr(&pp);
    plain.commands(kArduinoCmds);
    gErrPort.clear();
    plain.run("temp");
    CHECK(plain.r0() == XELP_E_ERR && gErrPort.has("needs an XelpArduino"),
          "an XelpArduino& command on a plain XelpCLI fails and says why on the error channel");
    return JB_PASS;
}

/* ---- runner ------------------------------------------------------------------- */

static FILE* gLog;
int putcon(char c) { return putchar(c); }
int putlog(char c) { if (gLog) fputc(c, gLog); return 0; }

int main()
{
    gLog = fopen(XELP_CPP_TEST_LOG, "w");   /* tools/cpp-check.sh: one per build */
    JumpBug_InitGlobal("XelpCPP", putcon, putlog);
    JumpBug_SetWarnAsError(1);
    JumpBug_RunUnit(t_identity_and_layout,             "identity and layout");
    JumpBug_RunUnit(t_two_consoles_one_table,          "two consoles, one table");
    JumpBug_RunUnit(t_results_and_run,                 "results and run");
    JumpBug_RunUnit(t_unknown_hook,                    "unknown hook");
    JumpBug_RunUnit(t_big_table,                       "40-entry table");
    JumpBug_RunUnit(t_echo_mute_print,                 "echo, mute, print");
    JumpBug_RunUnit(t_copy_and_reinit,                 "copy and reinit");
    JumpBug_RunUnit(t_arduino_two_consoles,            "Arduino: two consoles");
    JumpBug_RunUnit(t_arduino_crlf,                    "TIO Arduino output");
    JumpBug_RunUnit(t_arduino_keys, "Arduino: XELP_KEY");
    JumpBug_RunUnit(t_arduino_common_table_and_copies, "Arduino: common table, copies");
    JumpBug_RunUnit(t_session_045,                     "prompt, restart, hooks, extern tables");
    JumpBug_PrintResults();
    int r = JumpBug_BuildPass();
    if (gLog) fclose(gLog);
    printf(JB_NOTFAIL(r) ? "C++ tests passed ++++\n" : "C++ tests failed\n");
    return JB_NOTFAIL(r) ? 0 : 1;
}
