/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * XelpArduino.h -- xelp for Arduino: a console bound to a Stream, with full
 * Arduino Print (floats, String, Printable, printf where the core has it).
 *
 * This is the one platform layer.  It is a thin adapter over the portable
 * C++ wrapper in XelpCLI.h, which knows nothing about Arduino; ESP-IDF,
 * Pico SDK and POSIX builds never see this file.
 *
 *   #include <XelpArduino.h>
 *
 *   XelpArduino usb, ble;                        // any number of consoles
 *
 *   static void cmd_temp(XelpArduino& c, int, const char**) {
 *       c.println(readTemp(), 2);                // to the console that asked
 *   }
 *   XELP_CMD_TABLE(kCmds,
 *       XELP_CMD(cmd_temp, "temp", "read sensor")
 *   );
 *
 *   void setup() {
 *       Serial.begin(115200);
 *       usb.begin("My Device", Serial);    usb.commands(kCmds);
 *       ble.begin("My Device", bleStream); ble.commands(kCmds);   // same table
 *   }
 *   void loop() { usb.poll(); ble.poll(); }
 *
 * XELP_CMD accepts argv handlers taking XelpArduino& (Arduino printing) or
 * XelpCLI& (portable), and XELP_KEY the same for key handlers.  Plain C
 * handlers work too, and reach the adapter with XelpArduino::from(x).  A
 * table that uses XelpArduino& handlers belongs on an XelpArduino; on a
 * plain XelpCLI those entries return XELP_E_ERR instead of running and say
 * so on the error channel.  (The table is a plain array of XelpCLI::Cmd, so
 * this cannot be caught at compile time.)
 *
 * Settings: the library is compiled separately from the sketch, so a
 * #define of an xelp setting in the .ino does not reach it.  begin() checks
 * and reports a mismatch.  Set options for both with build flags (see
 * docs/quickstart.md).
 *
 * The XelpCLI& a portable handler receives is a view of the console for
 * that call, like raw() pointers: don't keep it beyond the adapter's life.
 * Platform printing may allocate (String, printf), so keep it out of ISRs.
 *
 * Copyright (C) 2005-2026  M. A. Chatterjee <deftio [at] deftio [dot] com>
 * BSD-2-Clause -- see xelp.h for full license text.
 */

#ifndef XELP_ARDUINO_H
#define XELP_ARDUINO_H

#include <Arduino.h>
#include "XelpCLI.h"

class XelpArduino : public Print {
public:
    typedef XelpCLI::Cmd Cmd;
    typedef XelpCLI::Key Key;
    typedef XELPRESULT (*UnknownFn)(XelpArduino& c, const char* line, int len);

    /* ---- Life cycle ------------------------------------------------------- */

    XelpArduino() : m_stream(nullptr), m_err(nullptr), m_unknown(nullptr), m_crlf(true), m_prevCR(false)
    {
        m_cli._bindAdapter(this);
    }

    /** Reset the console like XelpCLI::init() and bind it to a Stream for
        input (poll) and output.  Line endings go out as CR LF (crlf(true)).
        Attach setAppPtr() after this call.

        Returns XELP_E_LAYOUT, and prints why on the Stream, when the sketch
        and the xelp library were built with different settings, usually a
        #define of an xelp setting in the sketch (the library is compiled
        separately and never sees it).  The console then stays inert. */
    XELPRESULT begin(const char* about, Stream& s)
    {
        XELPRESULT r = m_cli.init(about, &_out);
        m_stream = &s;
        m_err = nullptr;
        m_unknown = nullptr;
        m_crlf = true;
        m_prevCR = false;
        m_cli._bindAdapter(this);
        if (r == XELP_E_LAYOUT)
            s.print("\r\nxelp: the sketch and the xelp library were built with different settings;"
                    " set them for both (see the Arduino quick start)\r\n");
        return r;
    }

    /** Start a new session, keeping the setup: see XelpCLI::restart().  The
        Stream and line-ending choice are kept. */
    XELPRESULT restart() { m_prevCR = false; return m_cli.restart(); }

    /** Print the prompt, as Enter does: see XelpCLI::prompt(). */
    XELPRESULT prompt() { return m_cli.prompt(); }

    /** Send diagnostics (err(), XelpErr) to a separate Stream, for example
        USB serial while this console streams data. */
    void errOutput(Stream& s) { m_err = &s; m_cli.setErrorOutput(&_errOut); }

    /** Read everything the Stream has and feed it to the console. */
    void poll()
    {
        if (!m_stream) return;
        while (m_stream->available() > 0)
            m_cli.parseKey((char)m_stream->read());
    }

    /** Copies get the same configuration, bound to the copy itself.  Streams
        and the application pointer still refer to the original objects until
        you rebind them. */
    XelpArduino(const XelpArduino& o)
        : Print(o), m_cli(o.m_cli), m_stream(o.m_stream), m_err(o.m_err), m_unknown(o.m_unknown),
          m_crlf(o.m_crlf), m_prevCR(false)
    {
        m_cli._bindAdapter(this);
    }
    XelpArduino& operator=(const XelpArduino& o)
    {
        if (this != &o) {
            m_cli = o.m_cli;
            m_stream = o.m_stream;
            m_err = o.m_err;
            m_unknown = o.m_unknown;
            m_crlf = o.m_crlf;
            m_prevCR = false;
            m_cli._bindAdapter(this);
        }
        return *this;
    }

    /** The adapter that owns the console behind x, or nullptr when x belongs
        to a plain XelpCLI.  x must come from a live C++ wrapper. */
    static XelpArduino* from(XELP* x)
    {
        return static_cast<XelpArduino*>(XelpCLI::from(x)._adapterPtr());
    }

    XELP*       raw()       { return m_cli.raw(); }
    const XELP* raw() const { return m_cli.raw(); }

    /* ---- Print ------------------------------------------------------------------ */

    /** Every Print overload ends here: one byte through the console's output
        path, so mute applies and output goes to this console's Stream. */
    size_t write(uint8_t c) override { XelpPutc(m_cli.raw(), (char)c); return 1; }
    using Print::write;

    /** Add a CR before bare LF on the normal output stream, so xelp's own
        output (Enter, help) matches Print::println(), which sends CR LF.  On
        by default and after begin(); turn it off for a peer that wants bare
        LF.  The error stream (errOutput) is not filtered. */
    void crlf(bool enabled)
    {
        if (m_crlf != enabled) m_prevCR = false;
        m_crlf = enabled;
    }
    bool crlfEnabled() const { return m_crlf; }

    /* ---- Tables and handlers ----------------------------------------------- */

#ifdef XELP_ENABLE_CLI
    void commands(const Cmd* table) { m_cli.commands(table); }
#endif
#ifdef XELP_ENABLE_KEY
    void keys(const Key* table) { m_cli.keys(table); }
#endif

#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_ARGV)
    /* cmd<&fn> for handlers taking XelpArduino& ... */
    template <XELPRESULT (*Fn)(XelpArduino&, int, const char**)>
    static XELPRESULT cmd(XELP* x, const char* line, int len)
    {
        XelpArduino* a = from(x);
        const char* argv[XELP_MAX_EASY_ARGV];
        int argc = 0;
        if (!a) return _notAdapter(x);
        if (XelpBuf2Argv(x, line, len, &argc, argv, XELP_MAX_EASY_ARGV) != XELP_S_OK)
            return XELP_E_ERR;
        return Fn(*a, argc, argv);
    }
    template <void (*Fn)(XelpArduino&, int, const char**)>
    static XELPRESULT cmd(XELP* x, const char* line, int len)
    {
        XelpArduino* a = from(x);
        const char* argv[XELP_MAX_EASY_ARGV];
        int argc = 0;
        if (!a) return _notAdapter(x);
        if (XelpBuf2Argv(x, line, len, &argc, argv, XELP_MAX_EASY_ARGV) != XELP_S_OK)
            return XELP_E_ERR;
        Fn(*a, argc, argv);
        return XELP_S_OK;
    }
    /* ... and for portable handlers taking XelpCLI&, so one spelling serves both */
    template <XELPRESULT (*Fn)(XelpCLI&, int, const char**)>
    static XELPRESULT cmd(XELP* x, const char* line, int len) { return XelpCLI::cmd<Fn>(x, line, len); }
    template <void (*Fn)(XelpCLI&, int, const char**)>
    static XELPRESULT cmd(XELP* x, const char* line, int len) { return XelpCLI::cmd<Fn>(x, line, len); }
#endif

#ifdef XELP_ENABLE_KEY
    template <XELPRESULT (*Fn)(XelpArduino&, XELPKEYCODE)>
    static XELPRESULT key(XELP* x, XELPKEYCODE k) { XelpArduino* a = from(x); return a ? Fn(*a, k) : _notAdapter(x); }
    template <void (*Fn)(XelpArduino&, XELPKEYCODE)>
    static XELPRESULT key(XELP* x, XELPKEYCODE k) { XelpArduino* a = from(x); if (!a) return _notAdapter(x); Fn(*a, k); return XELP_S_OK; }
    template <XELPRESULT (*Fn)(XelpCLI&, XELPKEYCODE)>
    static XELPRESULT key(XELP* x, XELPKEYCODE k) { return XelpCLI::key<Fn>(x, k); }
    template <void (*Fn)(XelpCLI&, XELPKEYCODE)>
    static XELPRESULT key(XELP* x, XELPKEYCODE k) { return XelpCLI::key<Fn>(x, k); }
#endif

#ifdef XELP_ENABLE_CLI
    /** Unknown-command hook with the raw line; result lands in r0().  Either
        form; nullptr clears.  The last registration wins. */
    void onUnknown(UnknownFn fn)
    {
        m_unknown = fn;
        m_cli.setDefaultCommandHandler(fn ? &_unknownThunk : nullptr);
    }
    void onUnknown(XelpCLI::UnknownFn fn) { m_unknown = nullptr; m_cli.onUnknown(fn); }
    void onUnknown(XELPRESULT (*fn)(XELP*, const char*, int)) { m_unknown = nullptr; m_cli.onUnknown(fn); }
    void onUnknown(decltype(nullptr))     { m_unknown = nullptr; m_cli.onUnknown(nullptr); }
    /** The same as onUnknown() with a C-signature handler (the C name). */
    void setDefaultCommandHandler(XELPRESULT (*fn)(XELP*, const char*, int)) { onUnknown(fn); }
#endif
#ifdef XELP_ENABLE_KEY
    void setDefaultKeyHandler(XELPRESULT (*fn)(XELP*, XELPKEYCODE)) { m_cli.setDefaultKeyHandler(fn); }
#endif
    void setModeChangeHandler(XelpModeFn fn) { m_cli.setModeChangeHandler(fn); }
#ifdef XELP_ENABLE_THR
    void setPassThru(XelpThruFn fn) { m_cli.setPassThru(fn); }
#endif
#ifdef XELP_CLI_PROMPT
    void setPrompt(const char* p) { m_cli.setPrompt(p); }
#endif

    /* ---- Everything else forwards to the portable console --------------------- */

    void  setAppPtr(void* p) { m_cli.setAppPtr(p); }
    void* appPtr() const     { return m_cli.appPtr(); }

    XELPRESULT parseKey(char c) { return m_cli.parseKey(c); }
#ifdef XELP_ENABLE_CLI
    XELPRESULT run(const char* script)          { return m_cli.run(script); }
    XELPRESULT run(const char* script, int len) { return m_cli.run(script, len); }
    void discardInput() { m_cli.discardInput(); }
#endif
#ifdef XELP_ENABLE_HELP
    XELPRESULT help() { return m_cli.help(); }
#endif
    void echo(char mode)       { m_cli.echo(mode); }
    char echoMode() const      { return m_cli.echoMode(); }
    void outputEnable(bool on) { m_cli.outputEnable(on); }
    bool outputEnabled() const { return m_cli.outputEnabled(); }
    void err(const char* s)    { m_cli.err(s); }
#ifdef XELP_ENABLE_NUMOUT
    void printNum(XELPNUM v, int fmt = 0)   { m_cli.printNum(v, fmt); }
    void printUNum(XELPUNUM v, int fmt = 0) { m_cli.printUNum(v, fmt); }
#endif
#ifdef XELP_ENABLE_ARGV
    static XELPRESULT argNum(const char** argv, int argc, int n, XELPNUM* v) { return XelpCLI::argNum(argv, argc, n, v); }
    static XELPRESULT argStr(const char** argv, int argc, int n, const char** s, int* len) { return XelpCLI::argStr(argv, argc, n, s, len); }
    static bool argIs(const char** argv, int argc, int n, const char* w) { return XelpCLI::argIs(argv, argc, n, w); }
#endif
    XELPREG  r0() const { return m_cli.r0(); }
    XELPREG  r1() const { return m_cli.r1(); }
    XELPREG  r2() const { return m_cli.r2(); }
    XELPREG  r3() const { return m_cli.r3(); }
    XELPREG& r1()       { return m_cli.r1(); }
    XELPREG& r2()       { return m_cli.r2(); }
    XELPREG& r3()       { return m_cli.r3(); }

private:
    XelpCLI    m_cli;       /* private: no conversion to XelpCLI, no shared state */
    Stream*    m_stream;
    Stream*    m_err;
    UnknownFn  m_unknown;
    bool       m_crlf;
    bool       m_prevCR;

    static void _out(XELP* x, char c)
    {
        XelpArduino* a = from(x);
        if (!a || !a->m_stream) return;
        if (a->m_crlf && c == '\n' && !a->m_prevCR) {
            if (!a->m_stream->write('\r')) return;
            a->m_prevCR = true;
        }
        if (a->m_stream->write((uint8_t)c)) a->m_prevCR = c == '\r';
    }
    /* An XelpArduino& handler ran on a plain XelpCLI: say so on the error
       channel (when one is set) and fail the command. */
    static XELPRESULT _notAdapter(XELP* x)
    {
        XelpErr(x, "xelp: this command needs an XelpArduino console\n", 0);
        return XELP_E_ERR;
    }
    static void _errOut(XELP* x, char c)
    {
        XelpArduino* a = from(x);
        if (a && a->m_err) a->m_err->write((uint8_t)c);
    }
#ifdef XELP_ENABLE_CLI
    static XELPRESULT _unknownThunk(XELP* x, const char* line, int len)
    {
        XelpArduino* a = from(x);
        return (a && a->m_unknown) ? a->m_unknown(*a, line, len) : XELP_E_CMDNOTFOUND;
    }
#endif
};

#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_ARGV)
namespace xelp_detail {
    template <XELPRESULT (*Fn)(XelpArduino&, int, const char**)>
    struct CommandBinding<XELPRESULT (*)(XelpArduino&, int, const char**), Fn> {
        static constexpr CommandFn get() { return &XelpArduino::cmd<Fn>; }
    };

    template <void (*Fn)(XelpArduino&, int, const char**)>
    struct CommandBinding<void (*)(XelpArduino&, int, const char**), Fn> {
        static constexpr CommandFn get() { return &XelpArduino::cmd<Fn>; }
    };
}
#endif

#ifdef XELP_ENABLE_KEY
namespace xelp_detail {
    template <XELPRESULT (*Fn)(XelpArduino&, XELPKEYCODE)>
    struct KeyBinding<XELPRESULT (*)(XelpArduino&, XELPKEYCODE), Fn> {
        static constexpr KeyFn get() { return &XelpArduino::key<Fn>; }
    };

    template <void (*Fn)(XelpArduino&, XELPKEYCODE)>
    struct KeyBinding<void (*)(XelpArduino&, XELPKEYCODE), Fn> {
        static constexpr KeyFn get() { return &XelpArduino::key<Fn>; }
    };
}
#endif

#endif /* XELP_ARDUINO_H */
