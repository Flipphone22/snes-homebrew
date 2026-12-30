/* Small freestanding formatter for the game's integer/text console formats. */
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

size_t strlen(const char *s) {
    const char *end = s;
    while (*end) ++end;
    return (size_t)(end - s);
}

static void put(char *out, size_t capacity, size_t *used, char ch) {
    if (*used + 1 < capacity) out[*used] = ch;
    ++*used;
}
int vsnprintf(char *out, size_t capacity, const char *fmt, va_list ap) {
    size_t used = 0;
    while (*fmt) {
        if (*fmt != '%') { put(out, capacity, &used, *fmt++); continue; }
        ++fmt;
        char pad = ' ';
        unsigned width = 0;
        if (*fmt == '0') { pad = '0'; ++fmt; }
        while (*fmt >= '0' && *fmt <= '9') width = width*10 + (*fmt++ - '0');
        int wide = 0;
        if (*fmt == 'h') { ++fmt; if (*fmt == 'h') ++fmt; }
        else if (*fmt == 'l') { wide = 1; ++fmt; }
        char kind = *fmt;
        if (!kind) break;
        ++fmt;
        if (kind == 's') {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            while (*s) put(out, capacity, &used, *s++);
        } else if (kind == 'c') put(out, capacity, &used, (char)va_arg(ap, int));
        else if (kind == '%') put(out, capacity, &used, '%');
        else if (kind == 'd' || kind == 'i' || kind == 'u' || kind == 'x' || kind == 'X') {
            uint32_t value;
            int negative = 0;
            if (kind == 'd' || kind == 'i') {
                int32_t signed_value = wide ? va_arg(ap, long) : va_arg(ap, int);
                negative = signed_value < 0;
                value = negative ? 0UL - (uint32_t)signed_value : (uint32_t)signed_value;
            } else value = wide ? va_arg(ap, unsigned long) : va_arg(ap, unsigned int);
            unsigned base = (kind == 'x' || kind == 'X') ? 16 : 10;
            char digits[11];
            unsigned n = 0;
            do {
                unsigned digit = value % base;
                digits[n++] = digit < 10 ? '0'+digit : (kind == 'X' ? 'A' : 'a')+digit-10;
                value /= base;
            } while (value);
            unsigned length = n + negative;
            if (negative && pad == '0') put(out, capacity, &used, '-');
            while (width > length) { put(out, capacity, &used, pad); --width; }
            if (negative && pad != '0') put(out, capacity, &used, '-');
            while (n) put(out, capacity, &used, digits[--n]);
        } else { put(out, capacity, &used, '%'); put(out, capacity, &used, kind); }
    }
    if (capacity) out[used < capacity ? used : capacity-1] = 0;
    return (int)used;
}
int vsprintf(char *out, const char *fmt, va_list ap) {
    return vsnprintf(out, (size_t)-1, fmt, ap);
}
int sprintf(char *out, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int result = vsprintf(out, fmt, ap);
    va_end(ap);
    return result;
}
int snprintf(char *out, size_t capacity, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int result = vsnprintf(out, capacity, fmt, ap);
    va_end(ap);
    return result;
}
