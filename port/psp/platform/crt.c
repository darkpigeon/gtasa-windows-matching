/* MSVC CRT functions that glibc doesn't have, as gtasa_linux_compat.h declares them. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

char *strupr(char *s)
{
    char *p;
    for (p = s; *p; p++)
        *p = (char)toupper((unsigned char)*p);
    return s;
}

char *strlwr(char *s)
{
    char *p;
    for (p = s; *p; p++)
        *p = (char)tolower((unsigned char)*p);
    return s;
}

char *_strupr(char *s) { return strupr(s); }
char *_strlwr(char *s) { return strlwr(s); }

char *itoa(int value, char *buffer, int radix)
{
    char digits[33];
    unsigned int magnitude = (radix == 10 && value < 0) ? 0u - (unsigned int)value : (unsigned int)value;
    int count = 0;
    char *out = buffer;
    if (radix < 2 || radix > 36) {
        *buffer = '\0';
        return buffer;
    }
    do {
        unsigned int digit = magnitude % (unsigned int)radix;
        digits[count++] = (char)(digit < 10 ? '0' + digit : 'a' + digit - 10);
        magnitude /= (unsigned int)radix;
    } while (magnitude);
    if (radix == 10 && value < 0)
        *out++ = '-';
    while (count)
        *out++ = digits[--count];
    *out = '\0';
    return buffer;
}

char *_itoa(int value, char *buffer, int radix) { return itoa(value, buffer, radix); }

/* MSVC's rand and srand (its multithreaded CRT's: a seed per thread, 1 until srand), as gtasa_linux_compat.h maps
   rand and srand to these: the same numbers, from 0 to 0x7fff */
static __thread unsigned int msvcRandSeed = 1;

int gtasa_rand(void)
{
    msvcRandSeed = msvcRandSeed * 214013u + 2531011u;
    return (int)((msvcRandSeed >> 16) & 0x7fff);
}

void gtasa_srand(unsigned int seed)
{
    msvcRandSeed = seed;
}
