/*
 * esp32-arduino-ble.ino -- two xelp consoles on an ESP32: USB serial and
 * BLE (Nordic UART Service), one command table, one owner task.
 *
 * Everything platform-specific is in this file and ble_link.h; lines you
 * may need to change are marked PORT:.  The shared commands are in
 * commands.cpp (identical in every examples/cpp/ directory).
 *
 * What it shows, and why:
 *   - Two XelpArduino consoles share one const table.  Each command prints
 *     to the console that ran it, and reads that console's own context
 *     (setAppPtr) to know where it is: `whoami`, and `admin`, which the
 *     application only allows over USB.
 *   - One owner: loop() makes every xelp call.  NimBLE delivers writes in its
 *     own task, so the BLE callback only hands bytes to loop() through a
 *     bounded ring (ble_link.h).  A full ring or a disconnect drops input
 *     cleanly: a damaged command never runs, the next complete one does.
 *   - Paced output: BLE notifications go out one small chunk per loop() pass.
 *   - `stream on|off` (as in Firebrat): the console goes quiet (no echo, no
 *     prompt) while loop() writes JSON lines straight to the transport, and
 *     diagnostics go to USB serial through the error channel, never into
 *     the JSON stream.
 *
 * Board: any ESP32 with BLE (ESP32, -S3, -C3, -C6, -H2); Arduino ESP32 core
 * 2.x or 3.x.  Library: NimBLE-Arduino 2.x (Library Manager, by h2zero).
 * Connect with any Nordic UART app, or the Web Bluetooth terminal in
 * web/index.html (open it in Chrome or Edge).  USB serial: 115200 baud.
 */
#include <NimBLEDevice.h>
#include <XelpArduino.h>
#include "commands.h"
#include "ble_link.h"

/* ------------------------------------------------------------------ */
/* Per-console context: long-lived, attached with setAppPtr()          */
/* ------------------------------------------------------------------ */

struct Console {
    const char* name;
    bool        trusted;        /* application policy: admin allowed? */
    bool        streaming;      /* stream on: loop() writes JSON lines */
    Print*      out;            /* the transport, for the JSON lines */
};
static Console gUsbCtx = { "usb", true,  false, nullptr };
static Console gBleCtx = { "ble", false, false, nullptr };

static Console* ctxOf(XelpCLI& c) { return static_cast<Console*>(c.appPtr()); }

/* ------------------------------------------------------------------ */
/* BLE transport                                                       */
/* ------------------------------------------------------------------ */

#define NUS_SERVICE_UUID "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_RX_UUID      "6e400002-b5a3-f393-e0a9-e50e24dcca9e"
#define NUS_TX_UUID      "6e400003-b5a3-f393-e0a9-e50e24dcca9e"

/* receive: NimBLE task -> ring -> loop().  The lock is a short critical section. */
static portMUX_TYPE gMux = portMUX_INITIALIZER_UNLOCKED;
struct MuxLock {
    static void lock()   { portENTER_CRITICAL(&gMux); }
    static void unlock() { portEXIT_CRITICAL(&gMux); }
};
static BleLink<512, MuxLock> gLink;                 /* PORT: receive ring size */

static NimBLECharacteristic* gTx = nullptr;
/* Connection state lives in gLink, under the same lock as the receive ring;
   loop() reads gLink.connected(), its own snapshot taken in drain(). */

/* transmit: a Stream whose writes collect in a batch that loop() sends, one
   notification per pass, addressed to the connection the batch was written
   for.  If that peer disconnects first, the batch is dropped, so one
   client's output never reaches the next.  Only loop() touches it. */
static bool notifyTo(const uint8_t* d, int n, uint16_t handle)
{
    return gTx && gTx->notify(d, (size_t)n, handle);
}
class BleOut : public Stream {
public:
    size_t write(uint8_t c) override { return (size_t)m_tx.put(c); }   /* drops when away or full */
    using Print::write;
    int available() override { return 0; }      /* input arrives through gLink, not here */
    int read() override { return -1; }
    int peek() override { return -1; }
    void flush() override {}

    void drip() { m_tx.drip(&notifyTo, 20); }    /* PORT: chunk size for your MTU */
    void clear() { m_tx.clear(); }
private:
    BleTx<1024, BleLink<512, MuxLock> > m_tx{gLink};
};
static BleOut gBleOut;

class ServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer*, NimBLEConnInfo& info) override { gLink.onConnect(info.getConnHandle()); }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override
    {
        gLink.onDisconnect();                    /* state and data, ordered, under the lock */
        NimBLEDevice::startAdvertising();
    }
};
class RxCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* ch, NimBLEConnInfo&) override
    {
        NimBLEAttValue v = ch->getValue();      /* never call xelp here: hand the bytes over */
        gLink.onData(v.data(), (int)v.length());
    }
};

/* ------------------------------------------------------------------ */
/* Commands: the shared set plus three that use the console's context */
/* ------------------------------------------------------------------ */

/* PORT: map LED numbers to pins */
void led_set(int n, bool on)
{
#ifdef LED_BUILTIN
    if (n == 0) digitalWrite(LED_BUILTIN, on ? HIGH : LOW);
#else
    (void)n; (void)on;
#endif
}

static void cmd_whoami(XelpCLI& c, int, const char**)
{
    c.println(ctxOf(c)->name);
}

/* a harmless command the application allows only on a trusted console */
static XELPRESULT cmd_admin(XelpCLI& c, int, const char**)
{
    if (!ctxOf(c)->trusted) {
        c.println("admin: not allowed on this console");
        return XELP_E_ERR;
    }
    c.print("admin ok, uptime ");
    c.print((unsigned long)(millis() / 1000));
    c.println(" s");
    return XELP_S_OK;
}

static XELPRESULT cmd_stream(XelpCLI& c, int argc, const char** argv)
{
    Console* ctx = ctxOf(c);
    if (XelpCLI::argIs(argv, argc, 1, "on")) {
        c.echo(XELP_ECHO_OFF);                   /* the line protocol: no echo, no prompt */
        c.outputEnable(false);
        ctx->streaming = true;
        c.err(ctx->name); c.err(": stream on\r\n");  /* diagnostics: USB, never the stream.  The error
                                                       stream keeps its own line endings (crlf() covers
                                                       normal output), so write CR LF for the terminal */
        return XELP_S_OK;
    }
    if (XelpCLI::argIs(argv, argc, 1, "off")) {
        ctx->streaming = false;
        c.outputEnable(true);
        c.echo(XELP_ECHO_NORMAL);
        c.println("stream off");
        return XELP_S_OK;
    }
    c.println("usage: stream on|off");
    return XELP_E_ERR;
}

XELP_CMD_TABLE(kCmds,
    XELP_EXAMPLE_COMMANDS,
    XELP_CMD(cmd_whoami, "whoami", "which console am I"),
    XELP_CMD(cmd_admin,  "admin",  "USB only (application policy)"),
    XELP_CMD(cmd_stream, "stream", "stream on|off: JSON lines")
);

/* ------------------------------------------------------------------ */
/* Setup and the owner loop                                            */
/* ------------------------------------------------------------------ */

static XelpArduino usb, ble;

static void setupConsole(XelpArduino& c, Stream& s, Console& ctx)
{
    c.begin(kAbout, s);                          /* begin() resets everything ... */
    c.setAppPtr(&ctx);                           /* ... so attach the context after it */
    c.commands(kCmds);                           /* one table for both consoles */
    c.onUnknown(&unknown_command);
    c.errOutput(Serial);                         /* diagnostics from either console: USB */
    ctx.out = &s;
}

/* A new BLE peer gets a fresh session: restart() clears the draft, history,
   mask and mode and keeps the setup (table, hooks, context, stream).
   (discardInput() alone would keep history.)  Streaming is this sketch's own
   session state, so the sketch undoes it: its queue, flag, echo and mute. */
static void bleSessionReset(void*)
{
    gBleOut.clear();
    gBleCtx.streaming = false;
    ble.outputEnable(true);
    ble.echo(XELP_ECHO_NORMAL);
    ble.restart();
}
static void bleInputLost(void*)    { ble.err("ble: input lost, partial line discarded\r\n"); }

void setup()
{
    Serial.begin(115200);                        /* PORT: USB serial speed */
#ifdef LED_BUILTIN
    pinMode(LED_BUILTIN, OUTPUT);
#endif
    setupConsole(usb, Serial, gUsbCtx);          /* lines end in CR LF (the default) */
    setupConsole(ble, gBleOut, gBleCtx);

    NimBLEDevice::init("xelp-ble");              /* PORT: advertised name */
    NimBLEServer* server = NimBLEDevice::createServer();
    static ServerCallbacks serverCb;             /* static: nothing in this sketch allocates */
    static RxCallbacks rxCb;
    server->setCallbacks(&serverCb, false);      /* false: NimBLE must not delete a static */
    NimBLEService* nus = server->createService(NUS_SERVICE_UUID);
    gTx = nus->createCharacteristic(NUS_TX_UUID, NIMBLE_PROPERTY::NOTIFY);
    NimBLECharacteristic* rx = nus->createCharacteristic(NUS_RX_UUID,
                                   NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    rx->setCallbacks(&rxCb);
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->addServiceUUID(NUS_SERVICE_UUID);
    NimBLEDevice::startAdvertising();

    usb.prompt();                                /* first prompt */
}

void loop()
{
    /* loop() owns both consoles: every xelp call happens here */
    usb.poll();
    gLink.drain(ble, &bleSessionReset, &bleInputLost, nullptr);
    gBleOut.drip();

    static unsigned long last;                   /* constant-initialized: no guard */
    if (millis() - last >= 500) {
        last = millis();
        Console* all[2] = { &gUsbCtx, &gBleCtx };
        for (int i = 0; i < 2; i++) {
            if (!all[i]->streaming || !all[i]->out) continue;
            all[i]->out->print("{\"t\":");       /* straight to the transport, not the muted console */
            all[i]->out->print(millis());
            all[i]->out->print(",\"console\":\"");
            all[i]->out->print(all[i]->name);
            all[i]->out->println("\"}");
        }
    }
}
