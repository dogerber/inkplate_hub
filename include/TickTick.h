#ifndef TICKTICK_H
#define TICKTICK_H

#include <time.h>

// One open TickTick task, already filtered to "no due date" or "due today / overdue"
struct Task
{
    char title[96];
    int priority;  // TickTick: 0 none, 1 low, 3 medium, 5 high
    bool hasDue;
    bool overdue;  // due before today (local time)
    struct tm due; // local time, only valid if hasDue
};

// Error codes returned by fetchTickTickTasks
const int TICKTICK_ERR_AUTH = -1;  // HTTP 401: token missing/expired
const int TICKTICK_ERR_OTHER = -2; // network, HTTP or JSON error

// Downloads the open tasks of one TickTick list (project) via the Open API.
// Keeps only tasks without due date or due today/overdue, sorted
// overdue -> today -> no date, then by priority.
// Requires WiFi to be connected and the TZ to be set (setTimezone()).
// Returns the number of tasks written to out, or a TICKTICK_ERR_* code.
int fetchTickTickTasks(const char *token, const char *projectId, Task *out, int maxTasks);

// Days from today (local time) until the token expiry date "YYYY-MM-DD".
// Returns TICKTICK_EXPIRY_UNKNOWN if the date is empty or malformed.
const int TICKTICK_EXPIRY_UNKNOWN = 100000;
int tickTickTokenDaysLeft(const char *expires);

#endif
