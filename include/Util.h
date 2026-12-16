// Small date and text helpers shared by the calendar and TickTick code.
// Plain C++, no Arduino dependencies (so the parser can be tested on a PC).
#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>
#include <stdint.h>
#include <time.h>

// ----- Dates as "day numbers" (days since 1970-01-01), proleptic Gregorian.
// Algorithms from Howard Hinnant, http://howardhinnant.github.io/date_algorithms.html

inline long daysFromCivil(int y, unsigned m, unsigned d)
{
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long)doe - 719468;
}

inline void civilFromDays(long z, int &y, unsigned &m, unsigned &d)
{
    z += 719468;
    const long era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = (unsigned)(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long yy = (long)yoe + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
    y = (int)(yy + (m <= 2));
}

// 0 = Sunday ... 6 = Saturday
inline int weekdayFromDays(long z)
{
    return (int)(z >= -4 ? (z + 4) % 7 : (z + 5) % 7 + 6);
}

inline int daysInMonth(int y, unsigned m)
{
    return (int)(m == 12 ? daysFromCivil(y + 1, 1, 1) - daysFromCivil(y, 12, 1)
                         : daysFromCivil(y, m + 1, 1) - daysFromCivil(y, m, 1));
}

// day number of a broken-down (local) date
inline long dayNumber(const struct tm &t)
{
    return daysFromCivil(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
}

// local day number of a point in time (uses the TZ set with setenv/tzset)
inline long localDayNumber(time_t t)
{
    struct tm tm;
    localtime_r(&t, &tm);
    return dayNumber(tm);
}

// point in time of a local wall-clock time on a given day; daylight saving is handled by mktime
inline time_t localTimeOf(long day, int hour, int minute, int second)
{
    int y;
    unsigned m, d;
    civilFromDays(day, y, m, d);
    struct tm t = {};
    t.tm_year = y - 1900;
    t.tm_mon = (int)m - 1;
    t.tm_mday = (int)d;
    t.tm_hour = hour;
    t.tm_min = minute;
    t.tm_sec = second;
    t.tm_isdst = -1;
    return mktime(&t);
}

// ----- Text

// Copies UTF-8 text into an ASCII-only buffer (the GFX fonts only have ASCII glyphs).
// German umlauts become ae/oe/ue/ss, anything else outside ASCII (e.g. emoji) is dropped,
// control characters become spaces.
inline void sanitizeText(const char *in, char *out, size_t outSize)
{
    size_t o = 0;
    const unsigned char *p = (const unsigned char *)in;
    while (*p && o + 3 < outSize)
    {
        if (*p < 0x80)
        {
            out[o++] = (*p < 0x20) ? ' ' : (char)*p;
            p++;
            continue;
        }
        if (p[0] == 0xC3 && p[1])
        {
            const char *rep = nullptr;
            switch (p[1])
            {
            case 0xA4: rep = "ae"; break; // ä
            case 0xB6: rep = "oe"; break; // ö
            case 0xBC: rep = "ue"; break; // ü
            case 0x84: rep = "Ae"; break; // Ä
            case 0x96: rep = "Oe"; break; // Ö
            case 0x9C: rep = "Ue"; break; // Ü
            case 0x9F: rep = "ss"; break; // ß
            }
            if (rep)
            {
                out[o++] = rep[0];
                out[o++] = rep[1];
            }
            p += 2;
            continue;
        }
        // skip a whole multi-byte sequence
        p++;
        while ((*p & 0xC0) == 0x80)
            p++;
    }
    out[o] = '\0';
    // trim trailing spaces left over from dropped characters
    while (o > 0 && out[o - 1] == ' ')
        out[--o] = '\0';
}

#endif
