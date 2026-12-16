// Streaming iCalendar (.ics) parser.
// Bytes are fed in as they arrive from the network, so no buffer for the whole file is needed.
// Plain C++, no Arduino dependencies (so it can be tested on a PC).
//
// Supported:
//  - DTSTART / DTEND / DURATION as UTC ("...Z"), with TZID, floating or VALUE=DATE (all-day)
//    (times with TZID are interpreted in the device time zone, set via setTimezone())
//  - folded lines, escaped text (\, \; \n), parameters like SUMMARY;LANGUAGE=de:
//  - RRULE with FREQ=DAILY/WEEKLY/MONTHLY/YEARLY, INTERVAL, COUNT, UNTIL, BYDAY (incl. 2MO, -1FR),
//    BYMONTHDAY, BYMONTH; EXDATE; changed or cancelled single instances (RECURRENCE-ID)
//  - rules with other parts (BYSETPOS, BYWEEKNO, ...) only show their first occurrence
#ifndef ICALPARSER_H
#define ICALPARSER_H

#include <stddef.h>
#include <stdint.h>
#include <time.h>

// One occurrence of an event that falls into the displayed days
struct entry
{
    char name[128];
    char time[12];              // "HH:MM-HH:MM", only for events with a time
    time_t timeStamp;           // start, used for sorting
    struct tm time_element;     // start, local time
    struct tm time_element_end; // last day of the event (inclusive), local time
    int calID;
    bool isFullDay;

    // internal: to replace an occurrence of a series by a changed instance (RECURRENCE-ID)
    uint32_t uidHash;
    long occDay;
    bool fromSeries;
};

class ICalParser
{
  public:
    // Occurrences overlapping the days [firstDay, firstDay + numDays) (day numbers, see Util.h)
    // are appended to entries[count..maxEntries).
    ICalParser(entry *entries, int &count, int maxEntries, int calID, long firstDay, int numDays);

    void feed(const char *buf, size_t n);
    // call after the last byte: handles a last unterminated line and changed instances
    void finish();

    // true once END:VCALENDAR was seen, i.e. the file was received completely
    bool complete() const { return sawEnd; }
    int eventsParsed() const { return numEvents; }

  private:
    struct ByDay
    {
        int8_t ord; // 0 = every, 2 = second, -1 = last, ...
        int8_t wd;  // 0 = Sunday
    };
    struct Override
    {
        uint32_t uidHash;
        long day;
    };

    struct Event
    {
        char name[128];
        uint32_t uidHash;
        bool hasStart, hasEnd, hasDuration, allDay, cancelled, isOverride;
        time_t start, end;
        long duration;
        long recurrenceDay;

        int freq; // see FREQ_* in ICalParser.cpp
        int interval, count;
        bool hasUntil;
        time_t until;
        ByDay byDay[7];
        int numByDay;
        int8_t byMonthDay[8];
        int numByMonthDay;
        uint16_t byMonthMask; // bit 0 = January

        long exDays[32];
        int numExDays;
    };

    void processLine(char *line);
    void parseRRule(char *value);
    void endEvent();
    bool matches(long day, long startDay, const struct tm &st) const;
    bool dayInMonthMatches(int y, unsigned m, unsigned d, int wd, unsigned startMDay) const;
    void emit(long day, bool fromSeries, const struct tm &st, int durDays, long durSec);
    void applyOverrides();

    entry *entries;
    int &count;
    int maxEntries;
    int calID;
    long firstDay;
    int numDays;
    int startCount;

    char line[1024];
    size_t lineLen = 0;
    bool afterNewline = false;

    bool inEvent = false;
    int nested = 0; // depth of components inside VEVENT (e.g. VALARM)
    bool sawEnd = false;
    int numEvents = 0;
    Event ev;

    Override overrides[64];
    int numOverrides = 0;
};

#endif
