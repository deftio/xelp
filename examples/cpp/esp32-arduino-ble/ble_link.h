/*
 * ble_link.h -- ordered, bounded handoff of BLE receive data to the task
 * that owns a xelp console.  Platform-neutral; the sketch supplies the lock.
 *
 * The problem: NimBLE delivers writes in its own task.  xelp must be driven
 * by exactly one task (here Arduino's loop()), so the BLE callback may only
 * hand bytes over, never call xelp.  The handoff has to survive a full
 * buffer and a disconnect without ever letting part of one command run
 * glued to part of another.
 *
 * Producer side (BLE task), every call under the lock:
 *   onConnect()       - marks the link connected; the session starts on a
 *                       clean line.
 *   onData(bytes, n)  - while disconnected, the chunk is ignored: input that
 *                       arrives outside a session never reaches xelp.
 *                       Otherwise a whole chunk fits, or it is dropped whole.
 *                       A drop marks input lost and clears what is queued.
 *   onDisconnect()    - marks the link disconnected, drops queued bytes and
 *                       marks a session reset.
 * Consumer side (owner task):
 *   drain(console)    - takes everything queued under the lock, with the
 *                       connection state, then, with the lock released,
 *                       applies a pending loss or reset first
 *                       (console.discardInput()) and feeds the bytes.
 *   connected()       - the connection state as of the last drain().  Only
 *                       the owner reads it (its output path checks it), so
 *                       no state is shared across tasks outside the lock,
 *                       and a disconnect followed by a quick reconnect is
 *                       seen as a reset first, then the new session.
 *
 * After a loss, input is skipped through the next line ending (CR, LF or
 * CRLF), unless the dropped chunk itself ended on one: the next command
 * that reaches xelp always starts on a clean line.  Loss and reset are
 * flags beside the ring, so they are recorded even when the ring is full.
 *
 * Lock is a type with static lock() and unlock() (a short critical section:
 * portENTER_CRITICAL on ESP32, nothing in the host tests).
 */
#ifndef XELP_EXAMPLE_BLE_LINK_H
#define XELP_EXAMPLE_BLE_LINK_H

#include <stdint.h>

template <int SIZE, class Lock>
class BleLink {
public:
    BleLink() : m_head(0), m_count(0), m_lost(false), m_reset(false), m_skip(false), m_skipCR(false),
                m_conn(false), m_ownerConn(false), m_drops(0) {}

    /* ---- producer (BLE task) ----------------------------------------- */

    void onConnect()
    {
        Lock::lock();
        m_conn = true;
        m_skip = false;
        m_skipCR = false;
        Lock::unlock();
    }

    void onData(const uint8_t* d, int n)
    {
        Lock::lock();
        if (!m_conn) { Lock::unlock(); return; }   /* no session: never dispatched */
        int i = 0;
        /* still skipping the rest of a damaged command: drop through its line end */
        while (m_skip && i < n) {
            uint8_t c = d[i++];
            if (c == '\r' || c == '\n') { m_skip = false; m_skipCR = (c == '\r'); }
        }
        if (m_skipCR && i < n) {            /* CRLF: the LF belongs to the same line end */
            if (d[i] == '\n') i++;
            m_skipCR = false;
        }
        int rest = n - i;
        if (rest > 0) {
            if (rest <= SIZE - m_count) {
                for (; i < n; i++) m_buf[(m_head + m_count++) % SIZE] = d[i];
            } else {
                /* overflow: drop this chunk and everything queued, record the loss */
                uint8_t last = d[n - 1];
                m_count = 0;
                m_lost = true;
                m_drops++;
                m_skip = !(last == '\r' || last == '\n');
                m_skipCR = (last == '\r');
            }
        }
        Lock::unlock();
    }

    void onDisconnect()
    {
        Lock::lock();
        m_conn = false;
        m_count = 0;
        m_reset = true;
        m_skip = false;
        m_skipCR = false;
        Lock::unlock();
    }

    /* ---- consumer (the task that owns the console) ---------------------- */

    /* Console needs parseKey(char) and discardInput().  Returns bytes fed.
       resetFn(ctx) runs on a session reset, for the caller's own state (its
       TX buffer).  lossFn(ctx) runs when input was lost (for a diagnostic). */
    template <class Console>
    int drain(Console& con, void (*resetFn)(void*) = 0, void (*lossFn)(void*) = 0, void* ctx = 0)
    {
        uint8_t local[SIZE];
        int n;
        bool lost, reset;
        Lock::lock();
        n = m_count;
        for (int i = 0; i < n; i++) local[i] = m_buf[(m_head + i) % SIZE];
        m_head = (m_head + n) % SIZE;
        m_count = 0;
        lost = m_lost;   m_lost = false;
        reset = m_reset; m_reset = false;
        m_ownerConn = m_conn;
        Lock::unlock();

        if (reset) { con.discardInput(); if (resetFn) resetFn(ctx); }
        if (lost)  { con.discardInput(); if (lossFn) lossFn(ctx); }
        for (int i = 0; i < n; i++) con.parseKey((char)local[i]);
        return n;
    }

    /* owner task only: connection state as of the last drain() */
    bool connected() const { return m_ownerConn; }

    unsigned long drops() const { return m_drops; }

private:
    uint8_t m_buf[SIZE];
    int     m_head, m_count;
    bool    m_lost, m_reset, m_skip, m_skipCR;
    bool    m_conn;         /* producer's view, under the lock          */
    bool    m_ownerConn;    /* owner's snapshot, taken in drain()       */
    unsigned long m_drops;
};

#endif
