/*
 * ble_link_tests.cpp -- host tests for examples/cpp/esp32-arduino-ble/ble_link.h,
 * the BLE-to-owner-task handoff.  Run by tools/cpp-examples-check.sh.
 *
 * The property under test: a command that lost bytes never runs, partly or
 * glued to another, and the next complete command after the loss does.
 */
#include <stdio.h>
#include <string.h>
#include "XelpCLI.h"
#include "ble_link.h"

struct NoLock { static void lock() {} static void unlock() {} };
typedef BleLink<16, NoLock> Link;           /* tiny ring so overflows are easy */

static char gRan[512];
static void ranAdd(const char* s, int n) { size_t k = strlen(gRan); if (k + n + 2 < sizeof(gRan)) { memcpy(gRan + k, s, n); gRan[k + n] = '|'; gRan[k + n + 1] = 0; } }
static XELPRESULT rec(XELP*, const char* line, int len) { ranAdd(line, len); return XELP_S_OK; }
static const XelpCLI::Cmd kRec[] = { { &rec, "go", "" }, { &rec, "led", "" }, XELP_FUNC_ENTRY_LAST };
static XELPRESULT unk(XelpCLI&, const char* line, int len) { ranAdd("?", 1); ranAdd(line, len); return XELP_E_CMDNOTFOUND; }
static void out(XELP*, char) {}

static int gFails, gChecks;
static void check(bool ok, const char* what) { gChecks++; if (!ok) { gFails++; printf("  FAIL  %s  (ran: %s)\n", what, gRan); } }
static void push(Link& l, const char* s) { l.onData((const uint8_t*)s, (int)strlen(s)); }
static int gResets, gLosses;
static void onReset(void*) { gResets++; }
static void onLoss(void*) { gLosses++; }

static char gSent[256];
static bool gSendOk = true;
static bool sendRec(const uint8_t* d, int n, uint16_t handle)
{
    if (!gSendOk) return false;
    size_t k = strlen(gSent);
    k += (size_t)snprintf(gSent + k, sizeof(gSent) - k, "%u:", (unsigned)handle);
    for (int i = 0; i < n && k + 2 < sizeof(gSent); i++) gSent[k++] = (char)d[i];
    gSent[k++] = '|'; gSent[k] = 0;
    return true;
}

static void fresh(XelpCLI& c, Link& l) { c.init("t", &out); c.commands(kRec); c.onUnknown(&unk); l = Link(); l.onConnect(); gRan[0] = 0; gResets = gLosses = 0; }

int main()
{
    XelpCLI c;
    Link l;

    /* plain delivery, split across chunks and drains */
    fresh(c, l);
    push(l, "go 1\nle"); l.drain(c); push(l, "d 2\n"); l.drain(c);
    check(!strcmp(gRan, "go 1|led 2|"), "commands split across chunks run in order");

    /* overflow mid-line: the damaged command never runs; the next complete one does */
    fresh(c, l);
    push(l, "led 1 o"); l.drain(c);               /* partial line now inside xelp */
    push(l, "n\nled 9 on now go");                /* 17 bytes > 16: dropped whole */
    push(l, "ne tail\n");                         /* rest of the damaged line: skipped */
    push(l, "go 2\n");
    l.drain(c, &onReset, &onLoss);
    check(!strcmp(gRan, "go 2|") && gLosses == 1, "overflow mid-line: partial never runs, next command does");

    /* overflow on a chunk that ends with a line end: next bytes start clean */
    fresh(c, l);
    push(l, "go 1 a");                            /* queued, not yet drained */
    push(l, "bcdefghijklmn\n");                   /* doesn't fit: drop, clear queue */
    push(l, "go 3\n");
    l.drain(c, &onReset, &onLoss);
    check(!strcmp(gRan, "go 3|") && gLosses == 1, "overflow at a terminator: no skipping needed");

    /* the drop is recorded even with a full ring, and skipping handles CRLF */
    fresh(c, l);
    push(l, "go 1234567890ab");                   /* 15 bytes: ring nearly full */
    push(l, "cd\r");                              /* doesn't fit: drop, ends on CR */
    push(l, "\ngo 4\r\n");                        /* LF of that CRLF swallowed, go 4 runs */
    l.drain(c, &onReset, &onLoss);
    check(!strcmp(gRan, "go 4|") && gLosses == 1, "loss with a full ring, CRLF consistent");

    /* loss is observed before any resumed byte reaches xelp */
    fresh(c, l);
    push(l, "go 5"); l.drain(c);
    push(l, "xxxxxxxxxxxxxxxxxxxx");              /* drop, mid-line */
    push(l, "\ngo 6\n");
    l.drain(c, &onReset, &onLoss);
    check(!strcmp(gRan, "go 6|"), "partial 'go 5' discarded before resumed bytes");

    /* disconnect with pending input, then a rapid reconnect */
    fresh(c, l);
    push(l, "go 7"); l.drain(c);                  /* partial inside xelp */
    push(l, " still old");                        /* queued old-session bytes */
    l.onDisconnect();
    l.onConnect();
    push(l, "go 8\n");                            /* new session */
    l.drain(c, &onReset, &onLoss);
    check(!strcmp(gRan, "go 8|") && gResets == 1, "disconnect drops old input; new session starts clean");

    /* connection state: the owner sees it only through drain(), in order */
    fresh(c, l); l = Link();                      /* a link that has never connected */
    check(!l.connected(), "starts disconnected");
    push(l, "go 0\n");                            /* before any connect: ignored */
    l.drain(c, &onReset, &onLoss);
    check(gRan[0] == 0 && !l.connected(), "input before the first connect never dispatches");
    l.onConnect();
    check(!l.connected(), "owner view changes only at drain()");
    l.drain(c, &onReset, &onLoss);
    check(l.connected() && gResets == 0, "connect seen at drain(), no reset");
    l.onDisconnect();
    l.drain(c, &onReset, &onLoss);
    check(!l.connected() && gResets == 1, "disconnect seen at drain(), with the reset");

    /* rapid reconnect between two drains: reset first, then the new session, connected */
    fresh(c, l);
    l.onConnect(); push(l, "go 9"); l.drain(c);  /* partial old-session line inside xelp */
    l.onDisconnect();
    l.onConnect();
    push(l, "go 10\n");
    l.drain(c, &onReset, &onLoss);
    check(l.connected() && gResets == 1 && !strcmp(gRan, "go 10|"),
          "rapid reconnect: old session reset, new session connected and clean");

    /* disconnect, then nothing: owner stays disconnected */
    fresh(c, l);
    l.onConnect(); l.drain(c);
    l.onDisconnect(); push(l, "go 11\n");        /* stray bytes after disconnect: ignored */
    l.drain(c, &onReset, &onLoss);
    check(!l.connected() && gResets == 1 && gRan[0] == 0,
          "disconnect without reconnect: stray input never dispatches");
    push(l, "go 12\n"); l.drain(c, &onReset, &onLoss);
    check(gRan[0] == 0, "still disconnected on a later drain: nothing dispatches");
    l.onConnect(); push(l, "go 13\n"); l.drain(c, &onReset, &onLoss);
    check(l.connected() && !strcmp(gRan, "go 13|"), "after reconnect, commands dispatch again");

    /* a reconnect while still skipping a damaged line starts clean */
    fresh(c, l);
    push(l, "xxxxxxxxxxxxxxxxxxxx");              /* drop mid-line: skipping */
    l.onDisconnect(); l.onConnect();
    push(l, "go 14\n"); l.drain(c, &onReset, &onLoss);
    check(!strcmp(gRan, "go 14|"), "new session does not inherit the old line skip");

    /* the same handoff feeding two consoles stays independent */
    XelpCLI usb;
    usb.init("usb", &out); usb.commands(kRec);
    fresh(c, l);
    push(l, "go b1\n");
    usb.parseKey('g'); usb.parseKey('o'); usb.parseKey('\n');
    l.drain(c);
    check(!strcmp(gRan, "go|go b1|"), "BLE handoff and USB input interleave");

    /* ---- transmit: queued output belongs to its session ---------------- */
    {
        typedef BleTx<64, Link> Tx;
        Link tl;
        Tx tx(tl);
        XelpCLI cc;
        cc.init("t", &out); cc.commands(kRec);

        check(tx.put('a') == 0 && tx.pending() == 0, "tx: nothing queued before any session");

        tl.onConnect(7); tl.drain(cc);
        for (const char* p = "old peer"; *p; p++) tx.put((uint8_t)*p);
        gSent[0] = 0;
        tx.drip(&sendRec, 4);
        check(!strcmp(gSent, "7:old |"), "tx: a chunk goes to its own connection handle");

        /* the peer leaves and another connects before the owner drains:
           the rest of the old batch must not reach the new peer */
        tl.onDisconnect(); tl.onConnect(9);
        gSent[0] = 0;
        tx.drip(&sendRec, 4);
        check(gSent[0] == 0 && tx.pending() == 0, "tx: old batch dropped after a reconnect between drains");

        /* writes before that drain still carry the old session, so they go too */
        tx.put('x');
        tx.drip(&sendRec, 4);
        check(gSent[0] == 0 && tx.pending() == 0, "tx: output written for the old session never sent");

        tl.drain(cc);                                 /* owner sees the new session */
        for (const char* p = "new"; *p; p++) tx.put((uint8_t)*p);
        tx.drip(&sendRec, 8);
        check(!strcmp(gSent, "9:new|"), "tx: new session's output goes to the new handle");

        /* a failed notification keeps the chunk for the next pass */
        gSent[0] = 0; gSendOk = false;
        tx.put('z'); tx.drip(&sendRec, 8);
        check(tx.pending() == 1, "tx: a refused notification keeps the chunk");
        gSendOk = true; tx.drip(&sendRec, 8);
        check(!strcmp(gSent, "9:z|") && tx.pending() == 0, "tx: and sends it on the next pass");

        /* disconnect seen at drain: nothing can be queued until a new session */
        tl.onDisconnect(); tl.drain(cc);
        check(tx.put('q') == 0, "tx: no output queued while disconnected");

        /* a full batch drops further bytes rather than overwriting */
        tl.onConnect(3); tl.drain(cc);
        int queued = 0;
        for (int i = 0; i < 70; i++) queued += tx.put('f');
        check(queued == 64 && tx.pending() == 64, "tx: a full batch drops, never overwrites");
    }

    printf("ble_link: %d/%d checks passed\n", gChecks - gFails, gChecks);
    return gFails ? 1 : 0;
}
