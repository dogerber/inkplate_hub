#include "ICalParser.h"
#include "Util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum
{
    FREQ_UNSUPPORTED = -1, // RRULE present but not understood: only the first occurrence is shown
    FREQ_NONE = 0,
    FREQ_DAILY,
    FREQ_WEEKLY,
    FREQ_MONTHLY,
    FREQ_YEARLY
};

static uint32_t fnv1a(const char *s)
{
    uint32_t h = 2166136261u;
    while (*s)
    {
        h ^= (uint8_t)*s++;
        h *= 16777619u;
    }
    return h;
}

// Splits "NAME;PARAMS:VALUE" in place. Returns false if there is no value.
static bool splitProperty(char *line, char **name, char **params, char **value)
{
    *name = line;
    *params = nullptr;
    *value = nullptr;
    bool inQuotes = false;
    for (char *p = line; *p; p++)
    {
        if (*p == '"')
            inQuotes = !inQuotes;
        else if (!inQuotes && *p == ';' && !*params)
        {
            *p = '\0';
            *params = p + 1;
        }
        else if (!inQuotes && *p == ':')
        {
            *p = '\0';
            *value = p + 1;
            return true;
        }
    }
    return false;
}

// Undoes iCal text escaping in place: \, \; \\ and \n (newline becomes a space)
static void unescapeText(char *s)
{
    char *o = s;
    for (char *p = s; *p; p++)
    {
        if (*p == '\\' && p[1])
        {
            p++;
            *o++ = (*p == 'n' || *p == 'N') ? ' ' : *p;
        }
        else
        {
            *o++ = *p;
        }
    }
    *o = '\0';
}

// Parses "YYYYMMDD", "YYYYMMDDTHHMMSS" or "YYYYMMDDTHHMMSSZ".
// Dates and times without "Z" (floating or with TZID) are taken as device local time.
static bool parseDateTime(const char *v, bool dateParam, time_t *out, bool *isDate)
{
    int Y, M, D, h = 0, mi = 0, s = 0;
    size_t len = strlen(v);
    if (len < 8 || sscanf(v, "%4d%2d%2d", &Y, &M, &D) != 3)
        return false;
    long day = daysFromCivil(Y, M, D);

    if (dateParam || len < 13 || v[8] != 'T')
    {
        *isDate = true;
        *out = localTimeOf(day, 0, 0, 0);
        return true;
    }
    if (sscanf(v + 9, "%2d%2d%2d", &h, &mi, &s) < 2)
        return false;
    *isDate = false;
    if (len >= 16 && v[15] == 'Z')
        *out = (time_t)(day * 86400L + h * 3600L + mi * 60L + s);
    else
        *out = localTimeOf(day, h, mi, s);
    return true;
}

// RFC 5545 duration, e.g. "P1D", "PT1H30M", "P2W"; returns seconds
static long parseDuration(const char *v)
{
    long total = 0, num = 0;
    bool neg = false;
    for (const char *p = v; *p; p++)
    {
        char c = *p;
        if (c == '-')
            neg = true;
        else if (c >= '0' && c <= '9')
            num = num * 10 + (c - '0');
        else
        {
            switch (c)
            {
            case 'W': total += num * 604800L; break;
            case 'D': total += num * 86400L; break;
            case 'H': total += num * 3600L; break;
            case 'M': total += num * 60L; break;
            case 'S': total += num; break;
            }
            num = 0;
        }
    }
    return neg ? -total : total;
}

static int weekdayCode(const char *s)
{
    static const char *codes[7] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
    for (int i = 0; i < 7; i++)
        if (s[0] == codes[i][0] && s[1] == codes[i][1])
            return i;
    return -1;
}

ICalParser::ICalParser(entry *entries, int &count, int maxEntries, int calID, long firstDay, int numDays)
    : entries(entries), count(count), maxEntries(maxEntries), calID(calID), firstDay(firstDay),
      numDays(numDays), startCount(count)
{
    memset(&ev, 0, sizeof(ev));
}

void ICalParser::feed(const char *buf, size_t n)
{
    for (size_t i = 0; i < n; i++)
    {
        char c = buf[i];
        if (c == '\r')
            continue;
        if (afterNewline)
        {
            afterNewline = false;
            if (c == ' ' || c == '\t')
                continue; // folded line: continues the previous one
            line[lineLen] = '\0';
            processLine(line);
            lineLen = 0;
        }
        if (c == '\n')
        {
            afterNewline = true;
            // the last line can't be folded, handle it right away so complete() is true
            // without waiting for more data
            if (lineLen == 13 && memcmp(line, "END:VCALENDAR", 13) == 0)
            {
                line[lineLen] = '\0';
                processLine(line);
                lineLen = 0;
                afterNewline = false;
            }
            continue;
        }
        if (lineLen < sizeof(line) - 1)
            line[lineLen++] = c; // longer lines (long descriptions) are cut, we don't need them
    }
}

void ICalParser::finish()
{
    if (lineLen > 0)
    {
        line[lineLen] = '\0';
        processLine(line);
        lineLen = 0;
    }
    afterNewline = false;
    applyOverrides();
}

void ICalParser::processLine(char *l)
{
    char *name, *params, *value;
    if (!splitProperty(l, &name, &params, &value))
        return;

    if (strcmp(name, "BEGIN") == 0)
    {
        if (inEvent)
            nested++;
        else if (strcmp(value, "VEVENT") == 0)
        {
            inEvent = true;
            nested = 0;
            memset(&ev, 0, sizeof(ev));
        }
        return;
    }
    if (strcmp(name, "END") == 0)
    {
        if (inEvent)
        {
            if (nested > 0)
                nested--;
            else if (strcmp(value, "VEVENT") == 0)
            {
                inEvent = false;
                numEvents++;
                endEvent();
            }
        }
        else if (strcmp(value, "VCALENDAR") == 0)
        {
            sawEnd = true;
        }
        return;
    }
    if (!inEvent || nested > 0)
        return;

    bool dateParam = params && strstr(params, "VALUE=DATE") && !strstr(params, "VALUE=DATE-TIME");

    if (strcmp(name, "SUMMARY") == 0)
    {
        unescapeText(value);
        sanitizeText(value, ev.name, sizeof(ev.name));
    }
    else if (strcmp(name, "DTSTART") == 0)
    {
        ev.hasStart = parseDateTime(value, dateParam, &ev.start, &ev.allDay);
    }
    else if (strcmp(name, "DTEND") == 0)
    {
        bool isDate;
        ev.hasEnd = parseDateTime(value, dateParam, &ev.end, &isDate);
    }
    else if (strcmp(name, "DURATION") == 0)
    {
        ev.duration = parseDuration(value);
        ev.hasDuration = true;
    }
    else if (strcmp(name, "RRULE") == 0)
    {
        parseRRule(value);
    }
    else if (strcmp(name, "EXDATE") == 0)
    {
        char *save;
        for (char *v = strtok_r(value, ",", &save); v; v = strtok_r(nullptr, ",", &save))
        {
            time_t t;
            bool isDate;
            if (ev.numExDays < (int)(sizeof(ev.exDays) / sizeof(ev.exDays[0])) &&
                parseDateTime(v, dateParam, &t, &isDate))
                ev.exDays[ev.numExDays++] = localDayNumber(t);
        }
    }
    else if (strcmp(name, "RECURRENCE-ID") == 0)
    {
        time_t t;
        bool isDate;
        if (parseDateTime(value, dateParam, &t, &isDate))
        {
            ev.isOverride = true;
            ev.recurrenceDay = localDayNumber(t);
        }
    }
    else if (strcmp(name, "UID") == 0)
    {
        ev.uidHash = fnv1a(value);
    }
    else if (strcmp(name, "STATUS") == 0)
    {
        ev.cancelled = strcmp(value, "CANCELLED") == 0;
    }
}

void ICalParser::parseRRule(char *value)
{
    ev.freq = FREQ_UNSUPPORTED;
    ev.interval = 1;
    bool unsupported = false;

    char *save;
    for (char *tok = strtok_r(value, ";", &save); tok; tok = strtok_r(nullptr, ";", &save))
    {
        char *eq = strchr(tok, '=');
        if (!eq)
            continue;
        *eq = '\0';
        const char *key = tok;
        char *val = eq + 1;

        if (strcmp(key, "FREQ") == 0)
        {
            if (strcmp(val, "DAILY") == 0)
                ev.freq = FREQ_DAILY;
            else if (strcmp(val, "WEEKLY") == 0)
                ev.freq = FREQ_WEEKLY;
            else if (strcmp(val, "MONTHLY") == 0)
                ev.freq = FREQ_MONTHLY;
            else if (strcmp(val, "YEARLY") == 0)
                ev.freq = FREQ_YEARLY;
            else
                unsupported = true; // HOURLY, MINUTELY, ...
        }
        else if (strcmp(key, "INTERVAL") == 0)
        {
            ev.interval = atoi(val) > 0 ? atoi(val) : 1;
        }
        else if (strcmp(key, "COUNT") == 0)
        {
            ev.count = atoi(val);
        }
        else if (strcmp(key, "UNTIL") == 0)
        {
            bool isDate;
            if (parseDateTime(val, false, &ev.until, &isDate))
            {
                ev.hasUntil = true;
                if (isDate)
                    ev.until += 86399; // whole last day
            }
        }
        else if (strcmp(key, "BYDAY") == 0)
        {
            char *s2;
            for (char *d = strtok_r(val, ",", &s2); d; d = strtok_r(nullptr, ",", &s2))
            {
                char *end;
                long ord = strtol(d, &end, 10);
                int wd = weekdayCode(end);
                if (wd < 0 || ev.numByDay >= 7)
                {
                    unsupported = true;
                    continue;
                }
                ev.byDay[ev.numByDay].ord = (int8_t)ord;
                ev.byDay[ev.numByDay].wd = (int8_t)wd;
                ev.numByDay++;
            }
        }
        else if (strcmp(key, "BYMONTHDAY") == 0)
        {
            char *s2;
            for (char *d = strtok_r(val, ",", &s2); d; d = strtok_r(nullptr, ",", &s2))
                if (ev.numByMonthDay < 8)
                    ev.byMonthDay[ev.numByMonthDay++] = (int8_t)atoi(d);
        }
        else if (strcmp(key, "BYMONTH") == 0)
        {
            char *s2;
            for (char *d = strtok_r(val, ",", &s2); d; d = strtok_r(nullptr, ",", &s2))
            {
                int mo = atoi(d);
                if (mo >= 1 && mo <= 12)
                    ev.byMonthMask |= (uint16_t)(1u << (mo - 1));
            }
        }
        else if (strcmp(key, "WKST") == 0)
        {
            // weeks are assumed to start on Monday, the default
        }
        else
        {
            unsupported = true; // BYSETPOS, BYWEEKNO, BYYEARDAY, BYHOUR, ...
        }
    }

    // "BYDAY=20MO" in a yearly rule means the 20th Monday of the year: not supported
    if (ev.freq == FREQ_YEARLY && ev.numByDay > 0 && ev.byMonthMask == 0)
        unsupported = true;
    if (unsupported)
        ev.freq = FREQ_UNSUPPORTED;
}

bool ICalParser::dayInMonthMatches(int y, unsigned m, unsigned d, int wd, unsigned startMDay) const
{
    int dim = daysInMonth(y, m);
    if (ev.numByDay > 0)
    {
        for (int i = 0; i < ev.numByDay; i++)
        {
            if (ev.byDay[i].wd != wd)
                continue;
            int ord = ev.byDay[i].ord;
            if (ord == 0)
                return true;
            if (ord > 0 && (int)(d - 1) / 7 + 1 == ord)
                return true;
            if (ord < 0 && (dim - (int)d) / 7 + 1 == -ord)
                return true;
        }
        return false;
    }
    if (ev.numByMonthDay > 0)
    {
        for (int i = 0; i < ev.numByMonthDay; i++)
        {
            int v = ev.byMonthDay[i];
            if ((v > 0 && (int)d == v) || (v < 0 && (int)d == dim + v + 1))
                return true;
        }
        return false;
    }
    return d == startMDay; // e.g. the 31st: months without it are skipped (as in RFC 5545)
}

// does an occurrence of the current (recurring) event start on this day?
bool ICalParser::matches(long day, long startDay, const struct tm &st) const
{
    if (day < startDay)
        return false;

    int y;
    unsigned m, d;
    civilFromDays(day, y, m, d);
    int wd = weekdayFromDays(day);

    if (ev.byMonthMask && !(ev.byMonthMask & (1u << (m - 1))))
        return false;

    switch (ev.freq)
    {
    case FREQ_DAILY:
    {
        if ((day - startDay) % ev.interval != 0)
            return false;
        if (ev.numByDay == 0)
            return true;
        for (int i = 0; i < ev.numByDay; i++)
            if (ev.byDay[i].wd == wd)
                return true;
        return false;
    }
    case FREQ_WEEKLY:
    {
        bool dayOk = false;
        if (ev.numByDay == 0)
            dayOk = (wd == st.tm_wday);
        for (int i = 0; i < ev.numByDay; i++)
            if (ev.byDay[i].wd == wd)
                dayOk = true;
        if (!dayOk)
            return false;
        long weekStart = day - (wd + 6) % 7; // Monday
        long firstWeekStart = startDay - (st.tm_wday + 6) % 7;
        return ((weekStart - firstWeekStart) / 7) % ev.interval == 0;
    }
    case FREQ_MONTHLY:
    {
        long monthDiff = ((long)y * 12 + m) - ((long)(st.tm_year + 1900) * 12 + st.tm_mon + 1);
        if (monthDiff % ev.interval != 0)
            return false;
        return dayInMonthMatches(y, m, d, wd, st.tm_mday);
    }
    case FREQ_YEARLY:
    {
        if ((y - (st.tm_year + 1900)) % ev.interval != 0)
            return false;
        if (!ev.byMonthMask && (int)m != st.tm_mon + 1)
            return false;
        return dayInMonthMatches(y, m, d, wd, st.tm_mday);
    }
    }
    return false;
}

void ICalParser::emit(long day, bool fromSeries, const struct tm &st, int durDays, long durSec)
{
    time_t start, endIncl;
    long lastDay;
    if (ev.allDay)
    {
        start = localTimeOf(day, 0, 0, 0);
        lastDay = day + durDays - 1;
        endIncl = localTimeOf(lastDay, 12, 0, 0);
    }
    else
    {
        start = localTimeOf(day, st.tm_hour, st.tm_min, st.tm_sec);
        endIncl = start + (durSec > 0 ? durSec - 1 : 0); // an event ending at 00:00 ends the day before
        lastDay = localDayNumber(endIncl);
    }

    // only keep occurrences that overlap the displayed days
    if (day > firstDay + numDays - 1 || lastDay < firstDay)
        return;
    if (count >= maxEntries)
        return;

    entry &e = entries[count++];
    memset(&e, 0, sizeof(e));
    strncpy(e.name, ev.name, sizeof(e.name) - 1);
    e.calID = calID;
    e.isFullDay = ev.allDay;
    e.timeStamp = start;
    localtime_r(&start, &e.time_element);
    localtime_r(&endIncl, &e.time_element_end);
    if (!ev.allDay)
    {
        time_t end = start + durSec;
        struct tm et;
        localtime_r(&end, &et);
        snprintf(e.time, sizeof(e.time), "%02d:%02d-%02d:%02d", e.time_element.tm_hour, e.time_element.tm_min,
                 et.tm_hour, et.tm_min);
    }
    e.uidHash = ev.uidHash;
    e.occDay = day;
    e.fromSeries = fromSeries;
}

void ICalParser::endEvent()
{
    // a changed instance replaces the occurrence of its series on that day (also when cancelled)
    if (ev.isOverride && numOverrides < (int)(sizeof(overrides) / sizeof(overrides[0])))
    {
        overrides[numOverrides].uidHash = ev.uidHash;
        overrides[numOverrides].day = ev.recurrenceDay;
        numOverrides++;
    }

    if (!ev.hasStart || ev.cancelled || ev.name[0] == '\0')
        return;

    struct tm st;
    localtime_r(&ev.start, &st);
    long startDay = dayNumber(st);

    // length of one occurrence
    int durDays = 1;
    long durSec = 0;
    if (ev.allDay)
    {
        if (ev.hasEnd)
            durDays = (int)(localDayNumber(ev.end) - startDay); // DTEND of all-day events is exclusive
        else if (ev.hasDuration)
            durDays = (int)(ev.duration / 86400);
        if (durDays < 1)
            durDays = 1;
    }
    else
    {
        if (ev.hasEnd)
            durSec = (long)(ev.end - ev.start);
        else if (ev.hasDuration)
            durSec = ev.duration;
        if (durSec < 0)
            durSec = 0;
    }

    if (ev.freq <= FREQ_NONE)
    {
        emit(startDay, false, st, durDays, durSec);
        return;
    }

    // recurring: test every day that could start an occurrence overlapping the displayed days
    long span = ev.allDay ? durDays - 1 : durSec / 86400 + 1;
    long lastDay = firstDay + numDays - 1;
    // with COUNT, occurrences have to be counted from the beginning of the series
    long from = ev.count > 0 ? startDay : (startDay > firstDay - span ? startDay : firstDay - span);
    int n = 0;
    for (long day = from; day <= lastDay; day++)
    {
        if (!matches(day, startDay, st))
            continue;
        n++;
        if (ev.count > 0 && n > ev.count)
            break;
        if (ev.hasUntil)
        {
            time_t occStart = ev.allDay ? localTimeOf(day, 0, 0, 0) : localTimeOf(day, st.tm_hour, st.tm_min, st.tm_sec);
            if (occStart > ev.until)
                break;
        }
        if (day < firstDay - span)
            continue;

        bool excluded = false;
        for (int i = 0; i < ev.numExDays; i++)
            if (ev.exDays[i] == day)
                excluded = true;
        if (!excluded)
            emit(day, true, st, durDays, durSec);
    }
}

void ICalParser::applyOverrides()
{
    for (int o = 0; o < numOverrides; o++)
    {
        for (int i = startCount; i < count; i++)
        {
            if (entries[i].fromSeries && entries[i].uidHash == overrides[o].uidHash &&
                entries[i].occDay == overrides[o].day)
            {
                memmove(&entries[i], &entries[i + 1], (count - i - 1) * sizeof(entry));
                count--;
                i--;
            }
        }
    }
}
