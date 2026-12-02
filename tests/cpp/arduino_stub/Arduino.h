/*
 * Arduino.h -- minimal host stub of the Arduino Print/Stream API, enough to
 * compile and unit-test xelp's Arduino layer on a desktop compiler.
 * Test-only: never shipped, never included by the library itself.
 *
 * It mirrors the parts of the real cores xelp relies on: Print::write is
 * the single virtual sink, print/println overloads format through it, and
 * Stream adds available()/read().  Floats print with a fixed precision the
 * way the AVR core does (digits after the point, rounded).
 */
#ifndef XELP_TEST_ARDUINO_STUB_H
#define XELP_TEST_ARDUINO_STUB_H

#include <stddef.h>
#include <stdint.h>

#ifndef ARDUINO
#define ARDUINO 10819
#endif

#define DEC 10
/* The real cores define F() for flash strings; keep it here so a header
   that uses F as an identifier fails on the host too. */
#define F(string_literal) (string_literal)
#define HEX 16

class Print;

class Printable {
public:
    virtual size_t printTo(Print& p) const = 0;
protected:
    ~Printable() {}
};

class Print {
public:
    virtual size_t write(uint8_t c) = 0;
    virtual size_t write(const uint8_t* buf, size_t n) {
        size_t k = 0;
        while (n--) k += write(*buf++);
        return k;
    }
    size_t write(const char* s) { size_t k = 0; while (s && *s) k += write((uint8_t)*s++); return k; }
    size_t write(const char* b, size_t n) { return write((const uint8_t*)b, n); }

    size_t print(const char* s)        { return write(s); }
    size_t print(char c)               { return write((uint8_t)c); }
    size_t print(int n, int base = DEC)           { return printSigned((long)n, base); }
    size_t print(unsigned int n, int base = DEC)  { return printUnsigned((unsigned long)n, base); }
    size_t print(long n, int base = DEC)          { return printSigned(n, base); }
    size_t print(unsigned long n, int base = DEC) { return printUnsigned(n, base); }
    size_t print(double d, int digits = 2)        { return printFloat(d, digits); }
    size_t print(const Printable& x)              { return x.printTo(*this); }

    size_t println()                   { return write('\r') + write('\n'); }
    template <class T> size_t println(T v)               { size_t k = print(v); return k + println(); }
    template <class T> size_t println(T v, int fmt)      { size_t k = print(v, fmt); return k + println(); }

    virtual ~Print() {}

private:
    size_t printUnsigned(unsigned long n, int base) {
        char buf[8 * sizeof(long) + 1];
        char* p = &buf[sizeof(buf) - 1];
        *p = 0;
        if (base < 2) base = 10;
        do { unsigned long d = n % (unsigned long)base; n /= (unsigned long)base;
             *--p = (char)(d < 10 ? '0' + d : 'A' + d - 10); } while (n);
        return write(p);
    }
    size_t printSigned(long n, int base) {
        if (n < 0 && base == 10) { size_t k = write('-'); return k + printUnsigned(0UL - (unsigned long)n, 10); }
        return printUnsigned((unsigned long)n, base);
    }
    size_t printFloat(double d, int digits) {
        size_t k = 0;
        double r = 0.5;
        int i;
        if (d < 0) { k += write('-'); d = -d; }
        for (i = 0; i < digits; i++) r /= 10.0;
        d += r;
        unsigned long ip = (unsigned long)d;
        double rem = d - (double)ip;
        k += printUnsigned(ip, 10);
        if (digits > 0) k += write('.');
        while (digits-- > 0) { rem *= 10.0; int t = (int)rem; k += write((uint8_t)('0' + t)); rem -= t; }
        return k;
    }
};

class Stream : public Print {
public:
    virtual int available() = 0;
    virtual int read() = 0;
    virtual int peek() { return -1; }
};

#endif
