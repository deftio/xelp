/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * XelpCLI.h -- C++ wrapper for xelp.  Pure, platform-ignorant C++11.
 *
 * It does what the C API does, with C++ syntax, and includes nothing but
 * xelp.h: no platform headers, no standard library, no heap, no exceptions,
 * no RTTI, no function-local statics.  The same header builds on Arduino,
 * ESP-IDF, the Pico SDK, POSIX and bare metal.  Binding a console to a port
 * (UART, USB, BLE, stdio) is a few lines of platform code; copy-ready
 * examples for each platform live in examples/cpp/<platform>/.
 * On Arduino, include XelpArduino.h instead for Stream and Print support.
 *
 *   #include "XelpCLI.h"
 *
 *   static void out(XELP* x, char c) { uart_write(XelpCLI::from(x).appPtr(), c); }
 *
 *   static XELPRESULT led(XelpCLI& c, int argc, const char** argv) {
 *       XELPNUM n;
 *       if (argc < 3 || XelpCLI::argNum(argv, argc, 1, &n) != XELP_S_OK) return XELP_E_ERR;
 *       led_set((int)n, XelpCLI::argIs(argv, argc, 2, "on"));
 *       return XELP_S_OK;
 *   }
 *   XELP_CMD_TABLE(kCmds,
 *       XELP_CMD(led, "led", "led <n> on|off")
 *   );
 *
 *   XelpCLI cli;
 *   cli.init("My Device", &out);
 *   cli.setAppPtr(&uart0);        // after init(): init() clears it
 *   cli.commands(kCmds);          // stores one pointer; any number of consoles can share kCmds
 *   cli.prompt();                 // the first prompt
 *   ... cli.parseKey(byte) for every received byte ...
 *
 * Contracts
 *   - init() returns XELP_E_LAYOUT when this file was compiled with other
 *     settings than xelp.c; the console then stays inert.
 *   - XELP_CMD_TABLE and XELP_KEY_TABLE declare named arrays with the
 *     XELP_FUNC_ENTRY_LAST terminator; the _EXTERN forms define one that
 *     other source files declare extern. XELP_CMD and XELP_KEY accept named
 *     wrapper and raw C handlers.
 *     The wrapper stores the table pointer only: no copies, no size limit.
 *   - A command's result lands in r0().  run() returns the parser's own
 *     status, which does not depend on any command's result.
 *   - Raw line spans (C handlers, onUnknown) are not NUL-terminated: they
 *     start at the command token, end at the logical command boundary
 *     (quotes, ';' and '#' already handled), point into the line buffer or
 *     the caller's script, and are valid only during the callback.
 *   - appPtr() is the application's: a borrowed pointer xelp never touches.
 *     The wrapper's own bookkeeping never uses it.
 *   - onUnknown takes an XelpCLI& or a C-signature handler; the last
 *     registration wins (setDefaultCommandHandler is the C-named alias).
 *   - Threading: serialize all calls on one instance (input, dispatch, copy,
 *     configuration, output).  Use interrupt-safe callbacks if you drive an
 *     instance from an ISR.  The wrapper has no locks and never blocks.
 *   - Static allocation: allowed are value semantics, constructors,
 *     templates, capture-less function pointers and static_assert.  Ruled
 *     out: std::function, containers, anything that allocates, function-local
 *     statics with run-time initialization (__cxa_guard: a mutex on ESP32,
 *     unsafe in an ISR), exceptions and RTTI.  `make tests-cpp` checks this.
 *
 * Copyright (C) 2005-2026  M. A. Chatterjee <deftio [at] deftio [dot] com>
 * BSD-2-Clause -- see xelp.h for full license text.
 */

#ifndef XELP_CLI_H
#define XELP_CLI_H

#include "xelp.h"

#if !defined(__cplusplus) || (__cplusplus < 201103L && !defined(_MSVC_LANG))
#error "XelpCLI.h needs C++11 or later (the C API in xelp.h works from any C or C++ compiler)"
#endif

/* Maximum argv entries the cmd<&fn> adapters split a line into.  Lines with
   more tokens give XELP_E_ERR to argv handlers; raw handlers and onUnknown
   always receive the whole line. */
#ifndef XELP_MAX_EASY_ARGV
#define XELP_MAX_EASY_ARGV XELP_ARGV_MAX
#endif

/* tiny type helpers (no <type_traits>: the wrapper builds with -nostdinc++) */
namespace xelp_detail {
    template <class A, class B> struct same      { enum { value = 0 }; };
    template <class A>          struct same<A,A> { enum { value = 1 }; };
    template <bool C, class T = void> struct enable_if {};
    template <class T>                struct enable_if<true, T> { typedef T type; };
}

class XelpCLI {
public:
    typedef XELPCLIFuncMapEntry Cmd;   /* CLI table entry: { fn, "name", "help" } */
    typedef XELPKeyFuncMapEntry Key;   /* KEY table entry: { fn, keycode, "help" } */
    typedef XELPRESULT (*UnknownFn)(XelpCLI& cli, const char* line, int len);

    /* ---- Life cycle ----------------------------------------------------- */

    /** A constructed console is initialized (no about text, no output).  If
        this file was built with other settings than xelp.c, the console is
        refused (see init()). */
    XelpCLI() : m_unknown(nullptr), m_adapter(nullptr) { XelpInit(&m_x, nullptr); }

    /**
     * Initialize, or fully reset, the console: core state, application
     * pointer, output and error functions, hooks and tables.  Named after
     * XelpInit().  On Arduino, begin() resets the console and binds a Stream.
     * Attach setAppPtr() after this call.
     *
     * @param about  about text shown by help (stored by pointer)
     * @param out    emits one character:   void out(XELP*, char)
     * @param err    optional diagnostics:  void err(XELP*, char)
     * @return XELP_S_OK, or XELP_E_LAYOUT when this file and xelp.c were
     *         built with different settings (XELP_CMDBUFSZ, a feature
     *         switch, ...).  A refused console stays inert: every call on it
     *         does nothing and input returns XELP_E_LAYOUT.
     */
    XELPRESULT init(const char* about, XelpOutFn out, XelpOutFn err = nullptr)
    {
        XELPRESULT r = XelpInit(&m_x, about);
        m_unknown = nullptr;
        if (r != XELP_S_OK) return r;
        m_x.mpfOut = out;
        m_x.mpfErr = err;
        return r;
    }

    /** Start a new session on this console, keeping its setup (XelpRestart):
        the line, history, key decoder, registers and an echo mask are
        cleared and the starting mode restored; tables, callbacks, prompt,
        hooks, appPtr(), mute and echo off are kept.  For a new user on the
        same transport, such as a BLE reconnect. */
    XELPRESULT restart() { return XelpRestart(&m_x); }

    /** Print this console's prompt, as Enter does (XelpPrompt): CLI mode
        only, obeys mute, nothing for a null or empty prompt.  Use it for
        the first prompt instead of feeding a fake Enter. */
    XELPRESULT prompt() { return XelpPrompt(&m_x); }

    /** Copies rebase the line buffer (XelpCopy).  Output, hooks, tables and
        the application pointer are copied as pointer values: bind a copy to
        its own output and context before driving a separate transport. */
    XelpCLI(const XelpCLI& o) : m_unknown(o.m_unknown), m_adapter(nullptr) { XelpCopy(&m_x, &o.m_x); }
    XelpCLI& operator=(const XelpCLI& o)
    {
        if (this != &o) {
            XelpCopy(&m_x, &o.m_x);
            m_unknown = o.m_unknown;
            m_adapter = nullptr;   /* a copy is a standalone console */
        }
        return *this;
    }

    /** Recover the console from the XELP* a callback receives.  XelpCLI is
        standard-layout with the XELP first, so this is a cast; the XELP must
        belong to a live XelpCLI (not a bare C instance). */
    static XelpCLI& from(XELP* x) { return *reinterpret_cast<XelpCLI*>(x); }

    /** The underlying C instance, for anything the wrapper does not cover. */
    XELP*       raw()       { return &m_x; }
    const XELP* raw() const { return &m_x; }

    /* ---- Application context -------------------------------------------- */

    /** Borrowed pointer to application data for this console (a port, a
        session).  Same slot as XELP_SET_APP_PTR / XELP_GET_APP_PTR.  Set
        nullptr to clear; init() clears it. */
    void  setAppPtr(void* p) { m_x.mpAppPtr = p; }
    void* appPtr() const     { return m_x.mpAppPtr; }

    /* ---- Tables ------------------------------------------------------------ */

#ifdef XELP_ENABLE_CLI
    /** CLI table, ended by XELP_FUNC_ENTRY_LAST; may be const and in flash. */
    void commands(const Cmd* table) { m_x.mpCLIModeFuncs = table; }
#endif
#ifdef XELP_ENABLE_KEY
    /** Single-key table, ended by XELP_FUNC_ENTRY_LAST. */
    void keys(const Key* table) { m_x.mpKeyModeFuncs = table; }
#endif

#if defined(XELP_ENABLE_CLI) && defined(XELP_ENABLE_ARGV)
    /** cmd<&fn>: adapt fn(XelpCLI&, int argc, const char** argv) to a table
        entry.  One trampoline per function, generated at compile time;
        nothing is stored per entry, so tables stay const.  fn may return
        XELPRESULT (lands in r0()) or void (reports XELP_S_OK). */
    template <XELPRESULT (*Fn)(XelpCLI&, int, const char**)>
    static XELPRESULT cmd(XELP* x, const char* line, int len)
    {
        const char* argv[XELP_MAX_EASY_ARGV];
        int argc = 0;
        if (XelpBuf2Argv(x, line, len, &argc, argv, XELP_MAX_EASY_ARGV) != XELP_S_OK)
            return XELP_E_ERR;
        return Fn(from(x), argc, argv);
    }
    template <void (*Fn)(XelpCLI&, int, const char**)>
    static XELPRESULT cmd(XELP* x, const char* line, int len)
    {
        const char* argv[XELP_MAX_EASY_ARGV];
        int argc = 0;
        if (XelpBuf2Argv(x, line, len, &argc, argv, XELP_MAX_EASY_ARGV) != XELP_S_OK)
            return XELP_E_ERR;
        Fn(from(x), argc, argv);
        return XELP_S_OK;
    }
#endif

#ifdef XELP_ENABLE_KEY
    /** key<&fn>: adapt fn(XelpCLI&, XELPKEYCODE) to a KEY table entry. */
    template <XELPRESULT (*Fn)(XelpCLI&, XELPKEYCODE)>
    static XELPRESULT key(XELP* x, XELPKEYCODE k) { return Fn(from(x), k); }
    template <void (*Fn)(XelpCLI&, XELPKEYCODE)>
    static XELPRESULT key(XELP* x, XELPKEYCODE k) { Fn(from(x), k); return XELP_S_OK; }
#endif

    /* ---- Unknown commands and defaults ------------------------------------ */

#ifdef XELP_ENABLE_CLI
    /** Called with the raw line when no command (and no built-in help)
        matched.  Its result lands in r0().  The handler takes XelpCLI& or
        has the C signature fn(XELP*, const char*, int); nullptr clears it.
        With no hook, an unknown command leaves XELP_E_CMDNOTFOUND in r0().
        The last registration wins. */
    void onUnknown(UnknownFn fn)
    {
        m_unknown = fn;
        m_x.mpfDefCLI = fn ? &_unknownThunk : nullptr;
    }
    void onUnknown(XELPRESULT (*fn)(XELP*, const char*, int))
    {
        m_unknown = nullptr;
        m_x.mpfDefCLI = fn;
    }
    void onUnknown(decltype(nullptr)) { m_unknown = nullptr; m_x.mpfDefCLI = nullptr; }
    /** The same as onUnknown() with a C-signature handler; the name matches
        XELP_SET_FN_DEF_CLI in C. */
    void setDefaultCommandHandler(XELPRESULT (*fn)(XELP*, const char*, int)) { onUnknown(fn); }
#endif
#ifdef XELP_ENABLE_KEY
    void setDefaultKeyHandler(XELPRESULT (*fn)(XELP*, XELPKEYCODE)) { m_x.mpfDefKey = fn; }
#endif

    /* ---- Other callbacks ------------------------------------------------------ */

    void setOutput(XelpOutFn fn)            { m_x.mpfOut = fn; }
    void setErrorOutput(XelpOutFn fn)       { m_x.mpfErr = fn; }
    void setModeChangeHandler(XelpModeFn fn){ m_x.mpfEditModeChg = fn; }
#ifdef XELP_ENABLE_CLI
    void setBackspace(XelpBkspFn fn)        { m_x.mpfBksp = fn; }
#endif
#ifdef XELP_ENABLE_THR
    void setPassThru(XelpThruFn fn)         { m_x.mpfPassThru = fn; }
#endif
#ifdef XELP_CLI_PROMPT
    /** This console's prompt, from the next prompt on (TIO-21).  init() sets the
        default XELP_CLI_PROMPT; nullptr or "" prints none.  Stored by pointer, so
        the string must outlive its use.  Absent in builds without a CLI prompt. */
    void setPrompt(const char* p)           { m_x.mpPrompt = p; }
#endif

    /* ---- Input -------------------------------------------------------------- */

    /** Feed one received byte (interactive input). */
    XELPRESULT parseKey(char c) { return XelpParseKey(&m_x, c); }
#ifdef XELP_ENABLE_CLI
    /** Run a script (read-only; may live in flash).  Returns the parser's
        status; each command's result is in r0(). */
    XELPRESULT run(const char* script)          { return XelpParse(&m_x, script, XelpStrLen(script)); }
    XELPRESULT run(const char* script, int len) { return XelpParse(&m_x, script, len); }
    /** Silently cancel a partial line or key sequence (see XelpDiscardInput). */
    void discardInput() { XelpDiscardInput(&m_x); }
#endif
#ifdef XELP_ENABLE_HELP
    XELPRESULT help() { return XelpHelp(&m_x); }
#endif

    /* ---- Echo, mute, errors ----------------------------------------------------- */

    /** XELP_ECHO_NORMAL, XELP_ECHO_OFF, or a mask character such as '*'. */
    void echo(char mode)        { m_x.mEchoChar = mode; }
    char echoMode() const       { return m_x.mEchoChar; }
    /** Gates all console output (echo, prompt, help, print).  The error
        channel is not muted. */
    void outputEnable(bool on)  { m_x.mOutEnable = on ? 1 : 0; }
    bool outputEnabled() const  { return m_x.mOutEnable != 0; }
    /** Text to the error channel (XelpErr). */
    void err(const char* s)     { XelpErr(&m_x, s, 0); }

    /* ---- Output ---------------------------------------------------------------- */

    void print(const char* s)        { XelpOut(&m_x, s, 0); }
    /** Exactly len bytes of a span (none when len <= 0); NULs are printed. */
    void print(const char* s, int len) { if (s) for (int i = 0; i < len; i++) XelpPutc(&m_x, s[i]); }
    void print(char c)               { XelpPutc(&m_x, c); }
    void println()                   { XelpPutc(&m_x, '\n'); }
    void println(const char* s)      { print(s); println(); }
    void println(const char* s, int len) { print(s, len); println(); }
    void println(char c)             { print(c); println(); }

#ifdef XELP_ENABLE_NUMOUT
    /* Integers print in decimal.  int and unsigned always work (println(42));
       XELPNUM / XELPUNUM work when they are wider.  A type wider than
       XELPNUM does not compile: convert it explicitly. */
    void print(int v)                { XelpOutNum(&m_x, (XELPNUM)v, 0); }
    void print(unsigned int v)       { XelpOutUNum(&m_x, (XELPUNUM)v, 0); }
    template <class T>
    typename xelp_detail::enable_if<xelp_detail::same<T, XELPNUM>::value &&
                                    !xelp_detail::same<T, int>::value>::type
    print(T v)                       { XelpOutNum(&m_x, v, 0); }
    template <class T>
    typename xelp_detail::enable_if<xelp_detail::same<T, XELPUNUM>::value &&
                                    !xelp_detail::same<T, unsigned int>::value>::type
    print(T v)                       { XelpOutUNum(&m_x, v, 0); }
    template <class T> void println(T v) { print(v); println(); }

    /** Formatted integers: fmt = XELP_NUM_* flags | width (see xelp.h). */
    void printNum(XELPNUM v, int fmt = 0)   { XelpOutNum(&m_x, v, fmt); }
    void printUNum(XELPUNUM v, int fmt = 0) { XelpOutUNum(&m_x, v, fmt); }
#else
    /* Without XELP_ENABLE_NUMOUT, numbers must not fall through to print(char). */
    void print(int) = delete;
    void print(unsigned int) = delete;
    void print(long) = delete;
    void print(unsigned long) = delete;
    void println(int) = delete;
    void println(unsigned int) = delete;
    void println(long) = delete;
    void println(unsigned long) = delete;
#endif
    /* Floating point is platform printing (Arduino Print, an application
       formatter, or fixed units such as tenths): rejected here, by name. */
    void print(float) = delete;
    void print(double) = delete;
    void print(long double) = delete;
    void println(float) = delete;
    void println(double) = delete;
    void println(long double) = delete;

    /* ---- Arguments ----------------------------------------------------------- */

#ifdef XELP_ENABLE_ARGV
    /** Split a raw span into argv (uses this console's scratch buffer). */
    XELPRESULT split(const char* line, int len, int* argc, const char** argv, int maxargs)
    {
        return XelpBuf2Argv(&m_x, line, len, argc, argv, maxargs);
    }
    /** argv[n] as a signed number (XelpStrToNum rules). */
    static XELPRESULT argNum(const char** argv, int argc, int n, XELPNUM* v)
    {
        return XelpArgvNum(argv, argc, n, v);
    }
    /** argv[n] as pointer + length. */
    static XELPRESULT argStr(const char** argv, int argc, int n, const char** s, int* len)
    {
        return XelpArgvStr(argv, argc, n, s, len);
    }
    /** true when argv[n] exists and equals word. */
    static bool argIs(const char** argv, int argc, int n, const char* word)
    {
        return n >= 0 && n < argc && word &&
               XelpStrEq(argv[n], XelpStrLen(argv[n]), word) == XELP_S_OK;
    }
#endif

    /* ---- Registers -------------------------------------------------------------- */

    XELPREG  r0() const { return m_x.mR[0]; }     /* last command result (engine-owned) */
    XELPREG  r1() const { return m_x.mR[1]; }
    XELPREG  r2() const { return m_x.mR[2]; }
    XELPREG  r3() const { return m_x.mR[3]; }
    XELPREG& r1()       { return m_x.mR[1]; }
    XELPREG& r2()       { return m_x.mR[2]; }
    XELPREG& r3()       { return m_x.mR[3]; }

    /* ---- Platform-adapter interface (for layers such as XelpArduino.h) -------
       A private, nullable association from this console to the adapter object
       that owns it.  Null on a standalone console and on every copy.  It is
       separate from appPtr(), which stays entirely the application's. */
    void  _bindAdapter(void* owner) { m_adapter = owner; }
    void* _adapterPtr() const       { return m_adapter; }

private:
    XELP      m_x;          /* must stay the first member: from() relies on it */
    UnknownFn m_unknown;
    void*     m_adapter;

#ifdef XELP_ENABLE_CLI
    static XELPRESULT _unknownThunk(XELP* x, const char* line, int len)
    {
        XelpCLI& c = from(x);
        return c.m_unknown ? c.m_unknown(c, line, len) : XELP_E_CMDNOTFOUND;
    }
#endif
};

#ifdef XELP_ENABLE_CLI
namespace xelp_detail {
    typedef decltype(XELPCLIFuncMapEntry::mFunPtr) CommandFn;

    template <class Handler, Handler Fn> struct CommandBinding {
#ifdef XELP_ENABLE_ARGV
        static_assert(!same<Handler, Handler>::value,
                      "XELP_CMD handler must be XELPRESULT fn(XELP*, const char*, int) or "
                      "XELPRESULT/void fn(XelpCLI&, int, const char**) "
                      "(use XelpArduino& with XelpArduino.h)");
#else
        static_assert(!same<Handler, Handler>::value,
                      "XELP_CMD requires XELPRESULT fn(XELP*, const char*, int) when argv is disabled");
#endif
        static constexpr CommandFn get() { return nullptr; }
    };

    template <CommandFn Fn> struct CommandBinding<CommandFn, Fn> {
        static constexpr CommandFn get() { return Fn; }
    };

#ifdef XELP_ENABLE_ARGV
    template <XELPRESULT (*Fn)(XelpCLI&, int, const char**)>
    struct CommandBinding<XELPRESULT (*)(XelpCLI&, int, const char**), Fn> {
        static constexpr CommandFn get() { return &XelpCLI::cmd<Fn>; }
    };

    template <void (*Fn)(XelpCLI&, int, const char**)>
    struct CommandBinding<void (*)(XelpCLI&, int, const char**), Fn> {
        static constexpr CommandFn get() { return &XelpCLI::cmd<Fn>; }
    };
#endif
}

/** Since 0.4.4. Table entry for a named, non-overloaded handler, eligible for constant initialization. */
#define XELP_CMD(handler, name, help) \
    { ::xelp_detail::CommandBinding<decltype(&handler), &handler>::get(), (name), (help) }

/** Since 0.4.4. Declare a static constexpr CLI table from one or more entries. */
#define XELP_CMD_TABLE(table, ...) \
    static constexpr ::XelpCLI::Cmd table[] = { __VA_ARGS__, XELP_FUNC_ENTRY_LAST }

/** Since 0.4.5. Define a CLI table other source files can use: write this in
    one .cpp file, and declare the table in a header as
        extern const XelpCLI::Cmd table[];
    The table is constexpr, so it is still built at compile time (flash on
    most targets). */
#define XELP_CMD_TABLE_EXTERN(table, ...) \
    extern constexpr ::XelpCLI::Cmd table[] = { __VA_ARGS__, XELP_FUNC_ENTRY_LAST }
#endif

#ifdef XELP_ENABLE_KEY
namespace xelp_detail {
    typedef decltype(XELPKeyFuncMapEntry::mFunPtr) KeyFn;

    template <class Handler, Handler Fn> struct KeyBinding {
        static_assert(!same<Handler, Handler>::value,
                      "XELP_KEY handler must be XELPRESULT fn(XELP*, XELPKEYCODE) or "
                      "XELPRESULT/void fn(XelpCLI&, XELPKEYCODE) "
                      "(use XelpArduino& with XelpArduino.h)");
        static constexpr KeyFn get() { return nullptr; }
    };

    template <KeyFn Fn> struct KeyBinding<KeyFn, Fn> {
        static constexpr KeyFn get() { return Fn; }
    };

    template <XELPRESULT (*Fn)(XelpCLI&, XELPKEYCODE)>
    struct KeyBinding<XELPRESULT (*)(XelpCLI&, XELPKEYCODE), Fn> {
        static constexpr KeyFn get() { return &XelpCLI::key<Fn>; }
    };

    template <void (*Fn)(XelpCLI&, XELPKEYCODE)>
    struct KeyBinding<void (*)(XelpCLI&, XELPKEYCODE), Fn> {
        static constexpr KeyFn get() { return &XelpCLI::key<Fn>; }
    };
}

/** Since 0.4.4. KEY table entry for a named, non-overloaded handler, eligible for constant initialization. */
#define XELP_KEY(handler, keycode, help) \
    { ::xelp_detail::KeyBinding<decltype(&handler), &handler>::get(), (XELPKEYCODE)(keycode), (help) }

/** Since 0.4.4. Declare a static constexpr KEY table from one or more entries. */
#define XELP_KEY_TABLE(table, ...) \
    static constexpr ::XelpCLI::Key table[] = { __VA_ARGS__, XELP_FUNC_ENTRY_LAST }

/** Since 0.4.5. Define a KEY table other source files can use; declare it in
    a header as  extern const XelpCLI::Key table[];  (see XELP_CMD_TABLE_EXTERN). */
#define XELP_KEY_TABLE_EXTERN(table, ...) \
    extern constexpr ::XelpCLI::Key table[] = { __VA_ARGS__, XELP_FUNC_ENTRY_LAST }
#endif

#endif /* XELP_CLI_H */
