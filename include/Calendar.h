#ifndef CALENDAR_H
#define CALENDAR_H

#include "ICalParser.h"

// Downloads one iCal calendar and parses it while it streams in.
// Occurrences overlapping the days [firstDay, firstDay + numDays) (day numbers, see Util.h)
// are appended to entries; count is increased accordingly.
// Returns false if the download failed or was incomplete: entries/count are then unchanged.
bool fetchCalendar(const char *url, int calID, long firstDay, int numDays, entry *entries, int &count,
                   int maxEntries);

#endif
