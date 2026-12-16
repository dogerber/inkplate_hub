#ifndef CREDENTIALS_H
#define CREDENTIALS_H

// Fill out with your information and rename file to credentials.h

// Change to your wifi ssid and password
char SSID[] = "";
char PASS[] = "";

// Openweather API key
char ONECALLKEY[] = "";

float myLATITUDE = 1.1; // I got this from Wikipedia
float myLONGITUDE = 2.1;

// time zone as POSIX TZ string (handles daylight saving time), see
// https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv
const char *TIMEZONE = "CET-1CEST,M3.5.0,M10.5.0/3"; // Central Europe

// google calendar (or any url that downloads an .ics (iCal) of the calendar)
// go to Calendar/Settings/Private adress in iCal format
char *calendarURL[] = {"url1", "url2", "url3"}; // seperate by comma for multiple
const int num_Calendars = 3;                    // how many of the above to be used

const char *calNames[] = {"cal1", "cal2", "cal3"}; // this will be displayed before the calendar entries in bold, can be empty
// calendar (index in calendarURL) whose entries are always listed first each day, -1 = none
#define TOP_CALENDAR -1 // e.g. 0 for the first one

// TickTick tasks (optional), see tools/ticktick_token.py and the Readme
// Leave the token empty to disable the "Aufgaben" section
char TICKTICK_TOKEN[] = "";
const char *tickTickProject = "inbox"; // id of the list to show ("inbox" or an id printed by the script)
const char *tickTickTokenExpires = "";  // "YYYY-MM-DD" printed by the script; the display warns 14 days before

#endif
