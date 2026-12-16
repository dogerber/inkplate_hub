/*
    Inkplate Hub by dogerber
    https://github.com/dogerber/inkplate_hub

    Displays weather and appointments for the current and three next days.

    Based on examples by Soldered.
*/

// Next 3 lines are a precaution, you can ignore those, and the example would also work without them
#if !defined(ARDUINO_INKPLATE10) && !defined(ARDUINO_INKPLATE10V2)
#error \
    "Wrong board selection for this example, please select e-radionica Inkplate10 or Soldered Inkplate10 in the boards menu."
#endif

// WiFi Connection required
#include <WiFi.h>

// Required libraries
#include "HTTPClient.h"
#include <ArduinoJson.h>        // v7.0.1
#include <TimeLib.h>            // v1.6.1
#include <OpenWeatherOneCall.h> // v4.0.3
#include "Inkplate.h"           // v10.0.0

#include "Network.h"
#include "TickTick.h"
#include "Calendar.h"
#include "Util.h"
#include <Arduino.h>
#include <algorithm>
#include <ctime>

#include "credentials.h"

// index of the calendar whose entries are always listed first on each day
// (set TOP_CALENDAR in credentials.h, -1 = sort only by time)
#ifndef TOP_CALENDAR
#define TOP_CALENDAR -1
#endif

// icons
#include "icons.h"

// Including fonts used (adafruit gfx fonts)
#include "Fonts/FreeSans24pt7b.h"
#include "Fonts/FreeSans12pt7b.h"
#include "Fonts/FreeSans18pt7b.h"
#include "Fonts/FreeSans9pt7b.h"
#include "Fonts/FreeSansBold12pt7b.h"
#include "Fonts/Roboto_Light_120.h"
#include "Fonts/Roboto_Light_36.h"
#include "Fonts/Roboto_Light_48.h"
#include "Fonts/moon_Phases20pt7b.h"
#include "Fonts/moon_Phases36pt7b.h"
#include "Fonts/FreeSerif12pt7b.h"

// ----- Settings -----

// Set to 3 to flip the screen 180 degrees
#define ROTATION 4

// Delay between API calls (between inkplate is sleeping)
#define DELAY_MS 7200e6 // 1h = 3600e6 in microseconds

// No updates at night: a wake-up that would fall between these hours (local time)
// is moved to QUIET_END_HOUR. The wake button still works at any time.
#define QUIET_START_HOUR 22
#define QUIET_END_HOUR 6

// metric or imperial
bool metric = true; // TRUE is METRIC, FALSE is IMPERIAL, BLANK is KELVIN

// Layout - fix points
// Inkplate has 825 x 1200 pixels
const int layout_XForecast = 540;                                 //  (horizontal) width of the today panel on the left side
const int layout_XForecastCalendarStart = layout_XForecast + 200; // (horizontal) width of each day in the coming days

const int layout_YForecastTopOffset = 40;                                          // (vertical) distance to top for the forecasts
const int layout_YForecastHeight = (E_INK_HEIGHT - layout_YForecastTopOffset) / 3; // size of each of the days in the forecast panel
const int layout_YDateBoxHeight = 100;                                             // (horizontal) size of box that shows todays date
const int layout_YTodayWeatherIcons = 150;                                         // (vertical) where the weather (and moon) for today starts
const int layout_YWeather = 150;                                                   // (vertical) distance from top to weather (numbers)
const int layout_YHourly = 400;                                                    // (vertical) distance from top to hourly forecast
const int layout_YCalendar = 450;                                                  // (vertical) where the calendar starts

// Layout - distances
const int layout_LineHeight = 20; // for normal font
const int layout_Margin = 10;

// Colors
const int color_Lines = 3;
const int color_textNormal = 1;
const int color_textImportant = 0;
const int color_textUnNormal = 4;
const int color_images = 3;

// ----- OpenWeather Settings -----
// char ONECALLKEY[] = """"; see credentials.h

// LOCATION

int myTimeZone = 2; //<--------- GMT OFFSET

// Location MODES are used to tell the program how you are delivering your coordinates:
//  1 LAT/LON  <----- Can be from GPS, manual as below, or whatever method gets you a latitude and longitude except IP location
//  2 CITYID   <----- From OpenWeatherMap City ID list. Not very accurate.
//  3 IP ADDRESS [NOT REALLY SUGGESTED CAN BE WILDLY OFFSET LOCATION IF HOTSPOT]

int locationMode = 1;

// For Latitude and Longitude Location MODE 1 setting if used
// float myLATITUDE = myLatitude; //<-----This is Toms River, NJ, see credentials.h
// float myLONGITUDE = myLongitude;

// // For City ID Location MODE setting if used
int myCITYID = 6295513; //<-----Toms River, NJ USA

// END LOCATION

// FLAGS
int myCURRENT = 1;                     //<-----0 is CURRENT off, 1 is on
int myAIRQUALITY = 0;                  //<-----0 is Air Quality off, 1 is on
int myTIMESTAMP = 0;                   //<-----0 is TIMESTAMP off, 1 is TIMESTAMP on
char timestampDate[11] = "03/03/2023"; //<-----MM/DD/YYYY right here limit is 4 days in future, past is 01/01/1979
int myOVERVIEW = 0;                    //<-----0 is OVERVIEW off, 1 is OVERVIEW on
char overviewDate[9] = "TOMORROW";     //<-----"TODAY" or "TOMORROW"
//***

//** EXCLUDES
// Excludes are EXCL_D, EXCL_H, EXCL_M, EXCL_A
// Those are DAILY, HOURLY, MINUTELY, and ALERTS
// You set them like this: myEXCLUDES = EXCL_D+EXCL_H+EXCL_M+EXCL_A
// If you leave them set to 0 as below you get a JSON file with ALL CURRENT WEATHER measurements which is a huge file

int myEXCLUDES = EXCL_M + EXCL_A; //<-----0 Excludes is default
//*

// UNITS OF MEASURMENT and DATE TIME FORMAT

int myUNITS = METRIC; //<-----METRIC, IMPERIAL, KELVIN (IMPERIAL is default)

// Date Time Format
int myDTF = 1; /*
                 1 M/D/Y 24H
                 2 D/M/Y 24H
                 3 M/D/Y 12H
                 4 D/M/Y 12H
                 5/6 TIME ONLY 24H
                 7/8 TIME ONLY 12H
                 9 DAY SHORTNAME
                 10 M/D/Y ONLY,
                 11 D/M/Y ONLY

                 ISO8601 options:
                 12 YYYY-MM-DD ONLY,
                 13 THH:MM:SS ONLY
                 14 YYYY-MM-DDTHH:MM:SSY 24H
                 */
//***

// ----- initiate variables -----

// Inkplate object
Inkplate display(INKPLATE_3BIT); // was 1 bit for weather example
Network network;
OpenWeatherOneCall OWOC; // Invoke OpenWeather Library
time_t t = now();

// ----- Calendar Variables

// calendar event occurrences are stored as "entry" (see ICalParser.h)

// Define an array of weekday names
const char *weekdays[] = {"Sunntig", "Maentig", "Zistig", "Mittwuch", "Dunnstig", "Fritig", "Samstig"};

struct tm time1, time2, time3, time4;
struct tm dates_to_do[4];

// Here we store calendar entries
int entriesNum = 0;
const int size_entriesNum = 96;
entry entries[size_entriesNum + 1];

// ----- TickTick Variables
const int size_tasks = 30;
Task tasks[size_tasks];
int tasksNum = 0; // >= 0: number of tasks, < 0: TICKTICK_ERR_* code

// ----- Weather Variables
enum alignment
{
    LEFT_BOT,
    CENTRE_BOT,
    RIGHT_BOT,
    LEFT,
    CENTRE,
    RIGHT,
    LEFT_TOP,
    CENTRE_TOP,
    RIGHT_TOP
};

const char *moonphasenames[29] = {
    "New Moon", "Waxing Crescent", "Waxing Crescent", "Waxing Crescent", "Waxing Crescent", "Waxing Crescent",
    "Waxing Crescent", "Quarter", "Waxing Gibbous", "Waxing Gibbous", "Waxing Gibbous", "Waxing Gibbous",
    "Waxing Gibbous", "Waxing Gibbous", "Full Moon", "Waning Gibbous", "Waning Gibbous", "Waning Gibbous",
    "Waning Gibbous", "Waning Gibbous", "Waning Gibbous", "Last Quarter", "Waning Crescent", "Waning Crescent",
    "Waning Crescent", "Waning Crescent", "Waning Crescent", "Waning Crescent", "Waning Crescent"};

// Contants used for drawing icons
const char abbrs[32][32] = {"01d", "02d", "03d", "04d", "09d", "10d", "11d", "13d", "50d",
                            "01n", "02n", "03n", "04n", "09n", "10n", "11n", "13n", "50n"};
const uint8_t *logos[18] = {
    icon_01d,
    icon_02d,
    icon_03d,
    icon_04d,
    icon_09d,
    icon_10d,
    icon_11d,
    icon_13d,
    icon_50d,
    icon_01n,
    icon_02n,
    icon_03n,
    icon_04n,
    icon_09n,
    icon_10n,
    icon_11n,
    icon_13n,
    icon_50n,
};

// functions defined below
void setTimezone(String timezone);
bool checkIfAPIKeyIsValid(char *ONECALLKEY);
void alignText(const char align, const char *text, int16_t x, int16_t y);
void drawTime();
void drawForecast();
void drawCurrent();
void drawHourly();
void drawMoon();
float getMoonPhase(time_t tdate);
void drawWeather(char WeatherAbbr[], int x, int y);

void drawCalendarforDate(struct tm targetDate, int x_start, int y_start, int max_height = layout_YForecastHeight - 120);
void drawTasks(int x_start, int y_start, int y_end);
void drawCalendarforForecastDays();
bool isDateInRange(struct tm checkDate, struct tm startDate, struct tm endDate);
bool isSameDay(const struct tm &time1, const struct tm &time2);
int cmp(const void *a, const void *b);
uint64_t sleepTimeUs();
int textWidth(const char *text);
void printClipped(const char *text, int x_max);

char Output[200] = {0}; // used for printing to serial

void setTimezone(String timezone)
{
    // see https://en.wikipedia.org/wiki/List_of_tz_database_time_zones
    // and https://randomnerdtutorials.com/esp32-ntp-timezones-daylight-saving/
    Serial.printf("  Setting Timezone to %s\n", timezone.c_str());
    setenv("TZ", timezone.c_str(), 1); //  Now adjust the TZ.  Clock settings are adjusted to show the new local time
    tzset();
}

void connectWifi()
{
    int ConnectCount = 20;
    if (WiFi.status() != WL_CONNECTED)
    {
        while (WiFi.status() != WL_CONNECTED)
        {
            if (ConnectCount++ == 20)
            {
                Serial.println("Connect WiFi");
                WiFi.begin(SSID, WLAN_PW);
                Serial.print("Connecting.");
                ConnectCount = 0;
            }
            Serial.print(".");
            delay(1000);
        }
        Serial.print("\nConnected to: ");
        Serial.println(SSID);
        Serial.println("IP address: ");
        Serial.println(WiFi.localIP());
        Serial.println("Connected WiFi");
    }
}

void GetCurrentWeather()
{
    connectWifi();

    Serial.println("Getting weather");
    OWOC.parseWeather(); // API Keys, location etc, are given by the Constants ONECALLKEY, myLATITUDE etc.
    setTime(OWOC.current->dayTime);
    t = now();

    // print weather to serial (for debugging)
    if (true)
    {
        // Location info is available for ALL modes
        printf("\nLocation: % s, % s % s\n", OWOC.location.CITY, OWOC.location.STATE, OWOC.location.COUNTRY);

        // Verify all other values exist before using

        if (OWOC.current) // Check if data is in the struct for all variables before using them
        {
            // printf("\nCURRENT\n");
            // printf("Temp : % .0f\n", OWOC.current->temperature);
            // printf("Humidity : % .0f\n", OWOC.current->humidity);
        }
        else
            // printf("\nCURRENT IS OFF or EMPTY\n");

        // Forecast is part of CURRENT and has info for the 8 days future weather. See variables PDF
        //  The JSON holds this info in the DAILY section and EXCL_D turns this off
        if (OWOC.forecast)
        { // Check if data is in the struct for all variables before using them
            printf("\nFORECAST - Up to 8 days future forecast\n");
            for (int x = 0; x < 8; x++)
            {
                printf("Date: %s High Temperature: % .0f\n", OWOC.forecast[x].readableDateTime, OWOC.forecast[x].temperatureHigh);
            }
        }
        else
            printf("\nFORECAST IS OFF or EMPTY\n");

        // Hour is part of CURRENT and has info for 48 hours future weather. See variables PDF
        //  The JSON holds this info in the HOURLY section and EXCL_H turns this off
        if (OWOC.hour)
        { // Check if data is in the struct for all variables before using them
            printf("\nHOURLY   - Up to 48 hours forecast\n");

            for (int x = 0; x < 6; x++)
            {
                printf("%s Actual Temp: % .0f\n", OWOC.hour[x].readableTime, OWOC.hour[x].temperature);
                printf("%s Feels Like Temp: % .0f\n", OWOC.hour[x].readableTime, OWOC.hour[x].apparentTemperature);
            }
        }
        else
            printf("\nHOURLY IS OFF or EMPTY\n");

        // MINUTELY is part of CURRENT and has info for 60 minutes future weather. See variables PDF
        //  The JSON holds this info in the MINUTELY section and EXCL_M turns this off
        if (OWOC.minute)
        { // Check if data is in the struct for all variables before using them
            printf("\nMINUTELY   - Up to 60 minutes precipitation forecast\n");

            for (int x = 0; x < 30; x++)
            {
                printf("%s Precipitation: % .2f\n", OWOC.minute[x].readableTime, OWOC.minute[x].precipitation);
            }
        }
        else
            printf("\nHOURLY IS OFF or EMPTY\n");

        // ALERTS is part of CURRENT and has info for alerts in your area. See variables PDF
        //  The JSON holds this info in the ALERTS section and EXCL_A turns this off
        if (OWOC.alert) // Check if data is in the struct for all variables before using them
        {
            printf("\nALERT *** ALERT *** ALERT\n");
            printf("Sender : % s\n", OWOC.alert->senderName);
            printf("Event : % s\n", OWOC.alert->event);
            printf("ALERT : % s\n", OWOC.alert->summary);
        }
        else
        {
            printf("\nNo Alerts For Area, Alerts are EXCLUDED, or Alerts struct is empty\n");
        }
    }
}

void setup()
{
    // Begin serial and display
    Serial.begin(115200);
    while (!Serial)
    {
        ;
    }
    Serial.println("Serial Monitor Initialized");

    display.begin();
    display.setRotation(ROTATION);
    display.setTextWrap(false);
    display.setTextColor(0, 7); // 0 represents black, 7 represents white and numbers in between represents shades; 1 is lightest grey, 6 represents darkest grey.
    display.clearDisplay();
    // display.display();

    connectWifi();

    // ----- Calendar part -----
    network.begin(SSID, WLAN_PW);

    // set timezone (POSIX TZ string from credentials.h, handles daylight saving time)
    setTimezone(TIMEZONE);

    // targeted days
    time_t now; // allocate variable
    time(&now); // sets now to the current time in seconds since 1970
    struct tm *localTime = localtime(&now);
    Serial.println(asctime(localTime));

    // today and the next three days (by calendar date, so daylight saving changes can't skip a day)
    long today = dayNumber(*localTime);
    for (int i = 0; i < 4; ++i)
    {
        time_t noon = localTimeOf(today + i, 12, 0, 0);
        localtime_r(&noon, &dates_to_do[i]);
    }

    // ----- download and parse calendar data
    for (int cal_i = 0; cal_i < num_Calendars; cal_i++)
    {
        Serial.printf("Downloading calendar %d\n", cal_i);
        bool ok = false;
        for (int attempt = 1; attempt <= 3 && !ok; attempt++)
        {
            ok = fetchCalendar(calendarURL[cal_i], cal_i, today, 4, entries, entriesNum, size_entriesNum);
            if (!ok)
                delay(1000);
        }
        if (!ok)
            Serial.printf("Calendar %d skipped after 3 failed attempts\n", cal_i);
    }
    qsort(entries, entriesNum, sizeof(entry), cmp); // by start time

    // ----- download TickTick tasks (only if a token is configured)
    bool showTasks = TICKTICK_TOKEN[0] != '\0';
    if (showTasks)
    {
        Serial.println("Starting download TickTick tasks");
        tasksNum = fetchTickTickTasks(TICKTICK_TOKEN, tickTickProject, tasks, size_tasks);
    }

    // ----- drawing step

    // "today"
    int ytd1 = layout_YCalendar;
    display.drawLine(0, ytd1, layout_XForecast, ytd1, color_Lines);
    display.setCursor(layout_XForecast / 2 - 30, ytd1 + layout_LineHeight);
    display.setTextSize(1);
    display.setFont(&FreeSerif12pt7b);
    display.setTextColor(color_textNormal, 7);
    display.print("Heute");
    ytd1 += 35;
    display.drawLine(0, ytd1, layout_XForecast, ytd1, color_Lines);

    // fill calender info for today
    int yTodayEvents = layout_YCalendar + layout_LineHeight + 40;
    if (showTasks)
    {
        // events get 4 lines, the TickTick tasks get the rest of the column
        drawCalendarforDate(dates_to_do[0], 50, yTodayEvents, 75);
        drawTasks(20, yTodayEvents + 115, E_INK_HEIGHT);
    }
    else
    {
        drawCalendarforDate(dates_to_do[0], 50, yTodayEvents);
    }

    // ----- Weather part -----
    if (true)
    {
        // Check if we have a valid API key:
        Serial.println("Checking if API key is valid...");
        if (!checkIfAPIKeyIsValid(ONECALLKEY))
        {
            // If we don't, notify the user
            Serial.println("API key is invalid!");
            display.clearDisplay();
            display.setCursor(0, 0);
            display.setTextSize(2);
            display.println("Can't get data from OpenWeatherMaps! Check your API key!");
            display.println("Only older API keys for OneCall 2.5 work in free tier.");
            display.println("See the code comments the example for more info.");
            display.display();
            while (1)
            {
                delay(100);
            }
        }
        Serial.println("API key is valid!");

        // Clear display
        // t = now();

        // if ((minute(t) % 30) == 0) // Also returns 0 when time isn't set
        // {
        if (true)
        {
            GetCurrentWeather();
            Serial.println("GetCurrentWeather finished");
            drawForecast();
            Serial.println("drawForecast finished");
            drawCurrent();
            Serial.println("drawCurrent finished");
            drawMoon();
            Serial.println("drawMoon finished!");
            drawHourly();
        }

        // styling
        display.drawThickLine(layout_XForecast, 0, layout_XForecast, E_INK_HEIGHT, 2, 2); // vertical

        for (int li = 0; li < 3; li++)
        {
            int ytd = layout_YForecastTopOffset + layout_YForecastHeight * li + 4;
            display.drawThickLine(layout_XForecast, ytd, layout_XForecast + E_INK_WIDTH, ytd, color_Lines, 1); // horizontal, bottom line
            ytd -= 33;
            display.drawThickLine(layout_XForecast, ytd, layout_XForecast + E_INK_WIDTH, ytd, color_Lines, 1); // horizontal, top line
        }

        // display.drawLine(0, layout_YCalendar, E_INK_WIDTH, layout_YCalendar, BLACK); // horizontal
        // display.drawLine(0, layout_YCalendar+layout_LineHeight, E_INK_WIDTH, layout_YCalendar+layout_LineHeight, BLACK); // horizontal

        // write voltage to bottom right corner
        // float voltage = display.readBattery(); // Read battery voltage
        // display.setCursor(700, 1000);
        // display.setTextColor(color_textNormal,7);
        // display.setFont(&FreeSans9pt7b);
        // display.print(voltage, 2); // Print battery voltage
        // display.print('V');
    }

    // calendar and time information for forecast days
    drawCalendarforForecastDays();
    Serial.println("drawCalendarforForecastDays finished!");
    drawTime();
    Serial.println("drawTime finished!");

    display.display();

    // Go to sleep before checking again
    Serial.println("Going to deepsleep.");
    esp_sleep_enable_timer_wakeup(sleepTimeUs());
    esp_sleep_enable_ext0_wakeup(GPIO_NUM_36, LOW); // Enable wakeup from deep sleep on gpio 36 (wake button)
    (void)esp_deep_sleep_start();
}

void loop()
{
    // never reached, because it goes to deep sleep at the end of setup().
}

// draw events for a speciefied date
void drawCalendarforDate(struct tm targetDate, int x_start, int y_start, int max_height)
{

    int counter_printed = 0; // keep track of how many were printed
    int line_height = 25;
    // max_height: stop writing when this is reached

    int xi = x_start, yi = y_start;
    // right border: the today column ends at the vertical line, the forecast column at the screen edge
    int x_max = (x_start < layout_XForecast ? layout_XForecast : display.width()) - layout_Margin;
    //    display.setFont(&FreeSans12pt7b);
    display.setFont(&FreeSerif12pt7b);
    display.setCursor(xi, yi);
    display.setTextColor(color_textNormal, 7);

    // go through all entries and plot the one with a fitting date
    for (int i = 0; i < entriesNum; i++) // was ++i
    {

        // check if wihtin timeframe (not earlier than today and not far in the furutre)
        // isDateInRange(targetDate, entries[i].time_element, entries[i].time_element_end)
        if (isDateInRange(targetDate, entries[i].time_element, entries[i].time_element_end)) // before: (isSameDay(entries[i].time_element, targetDate))
        {

            if (display.getCursorY() - y_start < max_height)
            {
                display.setCursor(xi, yi);

                if (entries[i].isFullDay)
                { // time only of not fullday event, I dont know why, but this works
                    // display.print("       ");

                    // for multi-day events
                    if (!(isSameDay(entries[i].time_element, entries[i].time_element_end)))
                    {
                        if (isSameDay(targetDate, entries[i].time_element))
                        {
                            display.print("["); // this is the first day
                        }
                        else
                        {
                            display.print("..."); // there where days before this
                        }
                    }
                }
                else
                {
                    // time as (12:10)
                    display.print("("); // tab in for not-fullday
                    display.print(entries[i].time);
                    display.print(") ");
                }

                // calender ID
                if (true)
                {
                    display.setFont(&FreeSansBold12pt7b);
                    display.print("");
                    display.print(calNames[entries[i].calID]);
                    display.print("");
                    display.setFont(&FreeSerif12pt7b);
                }

                // for multi-day events: "]" on the last day, "..." if there are more days to come
                const char *suffix = "";
                if (!(isSameDay(entries[i].time_element, entries[i].time_element_end)))
                {
                    suffix = isSameDay(targetDate, entries[i].time_element_end) ? "]" : "...";
                }

                // entry name, shortened so that it (and the suffix) fits into the column
                display.print(" ");
                printClipped(entries[i].name, x_max - textWidth(suffix));
                display.print(suffix);

                // update cursor
                yi = yi + line_height;
                counter_printed++;

                // debugging
                // char debug_output[100];
                // sprintf(debug_output, "name %s, start day %d, end day %d",
                //         entries[i].name, entries[i].time_element.tm_mday, entries[i].time_element_end.tm_mday);
                // Serial.println(debug_output);
            }
            else
            {
                display.setCursor(xi, yi);
                display.println("      (...)");
            }
        }
        else
        {
            // date not in range

            // debugging
            // char debug_output[100];
            // sprintf(debug_output, " NOT IN RANGE name %s, start day %d, end day %d",
            //         entries[i].name, entries[i].time_element.tm_mday, entries[i].time_element_end.tm_mday);
            // Serial.println(debug_output);
        }
    } // go through all entries

    if (counter_printed == 0)
    {
        display.println("--- keine Termine ---");
    }
}

// draw the TickTick tasks (see TickTick.cpp) in the today column between y_start and y_end
void drawTasks(int x_start, int y_start, int y_end)
{
    const int line_height = 25;
    const int box = 14;                           // checkbox size
    const int x_text = x_start + box + 10;        // where the title starts
    const int x_max = layout_XForecast - layout_Margin; // right border of the column

    // header, same style as "Heute"
    display.drawLine(0, y_start, layout_XForecast, y_start, color_Lines);
    display.setFont(&FreeSerif12pt7b);
    display.setTextColor(color_textNormal, 7);
    display.setCursor(layout_XForecast / 2 - 45, y_start + layout_LineHeight);
    display.print("Aufgaben");
    display.drawLine(0, y_start + 35, layout_XForecast, y_start + 35, color_Lines);

    int yi = y_start + 35 + 30; // baseline of the first task
    display.setCursor(x_start, yi);

    if (tasksNum == TICKTICK_ERR_AUTH)
    {
        display.print("TickTick Token abgelaufen");
        return;
    }

    // remind to renew the token (tools/ticktick_token.py) before it expires
    int daysLeft = tickTickTokenDaysLeft(tickTickTokenExpires);
    if (daysLeft <= 14)
    {
        display.setFont(&FreeSansBold12pt7b);
        if (daysLeft > 1)
            display.printf("Token laeuft in %d Tagen ab", daysLeft);
        else if (daysLeft == 1)
            display.print("Token laeuft morgen ab");
        else if (daysLeft == 0)
            display.print("Token laeuft heute ab");
        else
            display.print("Token abgelaufen?");
        display.setFont(&FreeSerif12pt7b);
        yi += line_height;
        display.setCursor(x_start, yi);
    }
    if (tasksNum < 0)
    {
        display.print("TickTick nicht erreichbar");
        return;
    }
    if (tasksNum == 0)
    {
        display.print("--- keine Aufgaben ---");
        return;
    }

    for (int i = 0; i < tasksNum; i++)
    {
        // keep the last line free for "(...)" if more tasks follow
        bool isLast = (i == tasksNum - 1);
        if (yi > y_end - 10 || (!isLast && yi + line_height > y_end - 10))
        {
            display.setFont(&FreeSerif12pt7b);
            display.setCursor(x_text, yi);
            display.printf("(... %d mehr)", tasksNum - i);
            break;
        }

        // checkbox
        display.drawRect(x_start, yi - box, box, box, color_textNormal);

        int x = x_text;

        // overdue: show due date in bold
        if (tasks[i].overdue)
        {
            char d[8];
            snprintf(d, sizeof(d), "%02d.%02d.", tasks[i].due.tm_mday, tasks[i].due.tm_mon + 1);
            display.setFont(&FreeSansBold12pt7b);
            display.setCursor(x, yi);
            display.print(d);
            x = display.getCursorX() + 8;
        }

        // high priority
        if (tasks[i].priority >= 5)
        {
            display.setFont(&FreeSansBold12pt7b);
            display.setCursor(x, yi);
            display.print("!");
            x = display.getCursorX() + 6;
        }

        // title, shortened to fit the column
        display.setFont(&FreeSerif12pt7b);
        display.setCursor(x, yi);
        printClipped(tasks[i].title, x_max);

        yi += line_height;
    }
}

bool isSameDay(const struct tm &time1, const struct tm &time2)
{
    return (time1.tm_year == time2.tm_year) &&
           (time1.tm_mon == time2.tm_mon) &&
           (time1.tm_mday == time2.tm_mday);
}

// is checkDate's day within [startDate's day, endDate's day]? (times of day are ignored)
bool isDateInRange(struct tm checkDate, struct tm startDate, struct tm endDate)
{
    long check = dayNumber(checkDate);
    return dayNumber(startDate) <= check && check <= dayNumber(endDate);
}

// How long to sleep: DELAY_MS, unless the next wake-up would fall into the night
// (QUIET_START_HOUR..QUIET_END_HOUR), then until QUIET_END_HOUR.
uint64_t sleepTimeUs()
{
    time_t now = time(nullptr);
    if (now < 1600000000) // clock not set (no NTP): use the normal interval
        return (uint64_t)DELAY_MS;

    time_t next = now + (time_t)(DELAY_MS / 1e6);
    struct tm nt;
    localtime_r(&next, &nt);

    time_t wake = next;
    if (nt.tm_hour >= QUIET_START_HOUR)
        wake = localTimeOf(dayNumber(nt) + 1, QUIET_END_HOUR, 0, 0); // tomorrow morning
    else if (nt.tm_hour < QUIET_END_HOUR)
        wake = localTimeOf(dayNumber(nt), QUIET_END_HOUR, 0, 0); // this morning

    if (wake != next)
    {
        struct tm wt;
        localtime_r(&wake, &wt);
        Serial.printf("Night: sleeping until %02d.%02d. %02d:%02d\n", wt.tm_mday, wt.tm_mon + 1, wt.tm_hour,
                      wt.tm_min);
    }
    return (uint64_t)(wake - now) * 1000000ULL;
}

// Struct event comparison function, used for qsort later on:
// entries of TOP_CALENDAR first, then by start time
int cmp(const void *a, const void *b)
{
    entry *entryA = (entry *)a;
    entry *entryB = (entry *)b;

    bool topA = entryA->calID == TOP_CALENDAR;
    bool topB = entryB->calID == TOP_CALENDAR;
    if (topA != topB)
        return topA ? -1 : 1;

    return (entryA->timeStamp > entryB->timeStamp) - (entryA->timeStamp < entryB->timeStamp);
}

// width in pixels of a text in the current font
int textWidth(const char *text)
{
    if (!text || !*text)
        return 0;
    int16_t bx, by;
    uint16_t bw, bh;
    display.getTextBounds(text, 0, 0, &bx, &by, &bw, &bh);
    return bx + bw; // include the left side bearing, like the cursor advance
}

// prints text at the cursor; if it would go past x_max it is shortened and ends with "..."
void printClipped(const char *text, int x_max)
{
    int x = display.getCursorX();
    if (x + textWidth(text) <= x_max)
    {
        display.print(text);
        return;
    }
    char buf[160];
    size_t len = strlen(text);
    if (len > sizeof(buf) - 4)
        len = sizeof(buf) - 4;
    while (len > 0)
    {
        memcpy(buf, text, len);
        while (len > 0 && buf[len - 1] == ' ') // no space before the dots
            len--;
        strcpy(buf + len, "...");
        if (x + textWidth(buf) <= x_max)
            break;
        len--;
    }
    display.print(buf);
}

// Function for drawing weather info
void alignText(const char align, const char *text, int16_t x, int16_t y)
{
    int16_t x1, y1;
    uint16_t w, h;
    display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
    switch (align)
    {
    case CENTRE_BOT:
    case CENTRE:
    case CENTRE_TOP:
        x1 = x - w / 2;
        break;
    case RIGHT_BOT:
    case RIGHT:
    case RIGHT_TOP:
        x1 = x - w;
        break;
    case LEFT_BOT:
    case LEFT:
    case LEFT_TOP:
    default:
        x1 = x;
        break;
    }
    switch (align)
    {
    case CENTRE_BOT:
    case RIGHT_BOT:
    case LEFT_BOT:
        y1 = y;
        break;
    case CENTRE:
    case RIGHT:
    case LEFT:
        y1 = y + h / 2;
        break;
    case CENTRE_TOP:
    case LEFT_TOP:
    case RIGHT_TOP:
    default:
        y1 = y + h;
        break;
    }
    display.setCursor(x1, y1);
    display.print(text);
}

void drawWeather(char WeatherAbbr[], int x, int y)
{
    // Searching for weather state abbreviation
    for (int i = 0; i < 18; ++i)
    {
        // If found draw specified icon
        if (strcmp(abbrs[i], WeatherAbbr) == 0)
            display.drawBitmap(x, y, logos[i], 152, 152, color_images); // was logos
    }
}

// Function for drawing weather info
void drawForecast()
{

    int xOffset = 10;
    int startDay = 1;
    int numOfDays = (sizeof(OWOC.forecast) / sizeof(OWOC.forecast[0]));

    for (int day_i = startDay; day_i < 4; day_i++) // 0 is today
    {
        // determine x-coordinates for displaying
        int textCentre = layout_XForecast + layout_Margin + 80;

        int dayOffset = layout_YForecastTopOffset + (day_i - startDay + 0.2) * layout_YForecastHeight; // vertical position

        // image of weather
        char icontd[8] = "10d";
        sprintf(icontd, "%s", OWOC.forecast[day_i].icon);
        drawWeather(icontd, textCentre - 71, dayOffset - 45);

        display.setFont(&FreeSans9pt7b);

        // min and max temperature
        sprintf(Output, "%02.0f / %02.0f C", OWOC.forecast[day_i].temperatureLow, OWOC.forecast[day_i].temperatureHigh);
        alignText(CENTRE_BOT, Output, textCentre, dayOffset + 100);

        // rain
        sprintf(Output, "%02.0f%%, %02.01f mm", OWOC.forecast[day_i].pop * 100, OWOC.forecast[day_i].rainVolume + OWOC.forecast[day_i].snowVolume);
        alignText(CENTRE_BOT, Output, textCentre, dayOffset + 120);

        // Weekday in short form
        display.setTextColor(color_textNormal, WHITE);
        display.setTextSize(1);
        display.setFont(&FreeSans12pt7b);
        sprintf(Output, "%s, %02d.%02d.%04d", dayShortStr(weekday(OWOC.forecast[day_i].dayTime)), dates_to_do[day_i].tm_mday, dates_to_do[day_i].tm_mon + 1, dates_to_do[day_i].tm_year + 1900); // careful months go from 0 to 11 !

        alignText(LEFT_BOT, Output, layout_XForecastCalendarStart, layout_YForecastTopOffset + (day_i - startDay) * layout_YForecastHeight - 5);
    }
}

void drawCalendarforForecastDays()
{
    int xOffset = 10;
    int startDay = 1;

    for (int day_i = startDay; day_i < 4; day_i++) // 0 is today
    {
        // determine x-coordinates for displaying
        int textCentre = layout_XForecast + layout_Margin + 80;

        int dayOffset = layout_YForecastTopOffset + (day_i - startDay + 0.2) * layout_YForecastHeight; // vertical position

        // Weekday in short form
        display.setTextColor(color_textNormal, WHITE);
        display.setTextSize(1);
        display.setFont(&FreeSans12pt7b);
        sprintf(Output, "%s, %02d.%02d.%04d", dayShortStr(weekday(OWOC.forecast[day_i].dayTime)), dates_to_do[day_i].tm_mday, dates_to_do[day_i].tm_mon + 1, dates_to_do[day_i].tm_year + 1900); // careful months go from 0 to 11 !

        alignText(LEFT_BOT, Output, layout_XForecastCalendarStart, layout_YForecastTopOffset + (day_i - startDay) * layout_YForecastHeight - 5);

        // draw calendar stuff
        drawCalendarforDate(dates_to_do[day_i], layout_XForecastCalendarStart, layout_YForecastTopOffset + (day_i - startDay) * layout_YForecastHeight + 40);
    }
}

// Function for drawing current time
void drawTime()
{
    int textWidth;
    char Output2[200] = {0};

    t = now();
    // Drawing current time

    display.setTextColor(7, 2);
    display.setFont(&Roboto_Light_120);
    display.setTextSize(1);

    // background color
    display.fillRect(0, 0, layout_XForecast, layout_YDateBoxHeight, 2);

    // time
    // sprintf(Output, "%02d:%02d", hour(t), minute(t));
    // alignText(CENTRE_BOT, Output, 840, 154);
    // Serial.print(Output);
    // Serial.print(" ");

    // date
    display.setFont(&Roboto_Light_48);
    sprintf(Output, "%s %02d ", dayShortStr(weekday(t)) + 0, day());
    sprintf(Output2, "%s %04d", monthShortStr(month(t)) + 0, year());
    strcat(Output, Output2);
    alignText(CENTRE_BOT, Output, layout_XForecast / 2, layout_YDateBoxHeight / 2 + 10);

    Serial.println(Output);
}

int sign(int x)
{
    if (x > 0)
    {
        return 1;
    }
    else if (x < 0)
    {
        return -1;
    }
    else
    {
        return 0;
    }
}

// hourly forecast in plot
void drawHourly()
{
    const int yTop = 251;
    const int yHeight = 150;
    int xMargin = 55;
    const int xLeft = 0 + xMargin;
    int xWidth = layout_XForecast - xMargin * 2;
    const int hoursDisplay = 24; // how many hours in the forecast
    const int hourPitch = xWidth / hoursDisplay;

    xWidth = hoursDisplay * hourPitch;              // update for nice fit
    xMargin = (layout_XForecast - xWidth) / 2 + 10; // should put it nicely in the middle
    const float minPrec = 0;
    float maxPrec = 5; // this sets the minimum max value of the rain axis
    float maxTemp = 25;
    float minTemp = 0;

    display.setFont(&FreeSans9pt7b);

    // determine max and min values of rain and temperature
    for (int Houry = 0; Houry < hoursDisplay; Houry++)
    {
        float thisPrec = OWOC.hour[Houry].rainVolume + OWOC.hour[Houry].snowVolume;
        if (maxPrec < thisPrec)
            maxPrec = thisPrec;
        if (maxTemp < OWOC.hour[Houry].temperature)
            maxTemp = OWOC.hour[Houry].temperature;
        if (minTemp > OWOC.hour[Houry].temperature)
            minTemp = OWOC.hour[Houry].temperature;
    }

    // shade for the  (not current!) night
    for (int day_td = 0; day_td < 2; day_td++)
    {

        int relHourSunset = difftime(OWOC.forecast[day_td + 0].sunsetTime, OWOC.current->dayTime) / (3600);
        int relHourSunrise = difftime(OWOC.forecast[day_td + 1].sunriseTime, OWOC.current->dayTime) / (3600);

        // cap to bounds
        if (relHourSunset < 0)
        {
            relHourSunset = 0;
        }
        if (relHourSunset > hoursDisplay)
        {
            relHourSunset = hoursDisplay;
        }
        if (relHourSunrise < 0)
        {
            relHourSunrise = 0;
        }
        if (relHourSunrise > hoursDisplay)
        {
            relHourSunrise = hoursDisplay;
        }

        if (relHourSunrise != relHourSunset) // check if not both are out-of-bounds
        {
            display.fillRect(xLeft + (relHourSunset * hourPitch),          // x start
                             yTop,                                         // y start
                             (relHourSunrise - relHourSunset) * hourPitch, // width
                             yHeight,                                      // height
                             0xf7be);                                      // color, RGB565 https://rgbcolorpicker.com/565
        }
    }

    //  make grid and hour labels
    for (int Houry = 0; Houry <= hoursDisplay; Houry++)
    {
        long time_Houry = hour(OWOC.hour[Houry].dayTime + (2) * 3600L); // .dayTime is in GMT time (-1 for current hour???)

        // display.drawLine(xLeft + (Houry * hourPitch), yTop, xLeft + (Houry * hourPitch), yTop + yHeight, BLACK); // vertical tick lines

        if (time_Houry == 0) // ? change of day, vertical
        {
            display.drawLine(xLeft + (Houry * hourPitch), yTop, xLeft + (Houry * hourPitch), yTop + yHeight, color_textNormal); // vertical tick lines
        }

        if (!(Houry % 4))
        {
            display.setTextColor(color_textUnNormal);
            sprintf(Output, "%2d", time_Houry);
            alignText(CENTRE_TOP, Output, xLeft + (Houry * hourPitch), yTop + yHeight + 2);
        }
    }

    // (?) draw box
    display.setTextColor(color_textNormal);
    display.drawLine(xLeft, yTop + yHeight, xLeft + xWidth, yTop + yHeight, color_textNormal); // bottom line
    //  display.drawLine(xLeft, yTop, xLeft + xWidth, yTop, color_textNormal);

    // sprintf(Output, "%02.0f", minPrec);
    // alignText(LEFT, Output, xLeft + xWidth + 5, yTop + yHeight);
    display.setTextColor(color_textUnNormal);
    sprintf(Output, "%02.0f", (maxPrec + .499));
    alignText(LEFT, Output, xLeft + xWidth + 5, yTop);
    sprintf(Output, "mm/h");
    alignText(LEFT, Output, xLeft + xWidth + 5, yTop + 20);

    // horizontal guide lines
    float yTempScale = (yHeight / (round(maxTemp + 0.499) - round(minTemp - 0.5)));

    int dTemperature_lines = 5; // °C
    // int num_temperature_lines = (round(maxTemp + 0.499) - round(minTemp - 0.5)) / dTemperature_lines;
    // float yTempScale_lines = (yHeight/num_temperature_lines);

    // for (int Houry = 0; Houry <= num_temperature_lines; Houry++)
    // {
    //     display.drawLine(xLeft, yTop + (Houry * yTempScale_lines), xLeft + xWidth, // was xLeft + xWidth,
    //      yTop + (Houry * yTempScale_lines), color_textNormal);
    // }

    // decide tempertures to draw a line for
    int yTempScale_temperautres[20];
    // yTempScale_temperautres[0] = maxTemp; // start at the top, because thats the way its plotted
    int dT_counter = 0;

    for (int dT_i = floor(maxTemp / dTemperature_lines) * dTemperature_lines; dT_i >= minTemp; dT_i = dT_i - dTemperature_lines)
    {
        yTempScale_temperautres[dT_counter] = dT_i;
        dT_counter++;
    }

    // draw the horizontal temperature guide lines
    for (int line_i = 0; line_i < dT_counter; line_i++)
    {

        float yPixel_Temp_guide = yTop + (int)(yTempScale * (round(maxTemp + 0.499) - yTempScale_temperautres[line_i]));
        display.drawLine(xLeft, yPixel_Temp_guide, xLeft + xWidth, // was xLeft + xWidth,
                         yPixel_Temp_guide, color_textNormal);

        // add labels
        if (yTempScale_temperautres[line_i] % 10 == 0)
        {
            display.setTextColor(color_textUnNormal);
            // if (maxTemp-yTempScale_temperautres[line_i]>10 && yTempScale_temperautres[line_i]-minTemp>10){ // make sure its not to
            sprintf(Output, "%02.0f", (yTempScale_temperautres[line_i] + 0.499));
            alignText(RIGHT, Output, xLeft - 5, yPixel_Temp_guide);
            // }
        }
    }

    // draw temperature and rain line/bars
    for (int Houry = 0; Houry <= (hoursDisplay - 1); Houry++)
    {
        display.drawThickLine(xLeft + (Houry * hourPitch),
                              yTop + (int)(yTempScale * (round(maxTemp + 0.499) - (OWOC.hour[Houry].temperature))),
                              xLeft + ((Houry + 1) * hourPitch),
                              yTop + (int)(yTempScale * (round(maxTemp + 0.499) - (OWOC.hour[Houry + 1].temperature))),
                              color_textNormal + 1, 2);
        float yPrecScale = (yHeight / (round(maxPrec + 0.499)));
        float thisPrec = OWOC.hour[Houry].rainVolume + OWOC.hour[Houry].snowVolume; // this depends on the implementation of this change: https://github.com/JHershey69/OpenWeatherOneCall/pull/67
        display.fillRect(xLeft + (Houry * hourPitch) + round(hourPitch / 3),
                         yTop + (int)(yPrecScale * (round(maxPrec + .499) - thisPrec)), round(hourPitch / 3),
                         (int)(yPrecScale * thisPrec), color_textNormal + 1);
    }
}

// Current weather drawing function
void drawCurrent()
{

    // image of current weather
    char icontd[8] = "10d";
    sprintf(icontd, "%s", OWOC.current->icon);
    Serial.print("Icon to print: ");
    Serial.println(icontd);
    drawWeather(icontd, 6, layout_YTodayWeatherIcons - 63);

    // current temperature and max min of the day
    display.setFont(&FreeSans24pt7b);
    // display.setTextSize(2);
    display.setTextColor(color_textNormal, 7);
    sprintf(Output, "%02.01f 'C", OWOC.current->temperature);
    alignText(CENTRE_BOT, Output, layout_XForecast / 2 - 20, layout_YWeather);

    // display.setFont(&Roboto_Light_36);
    display.setFont(&FreeSans18pt7b);
    sprintf(Output, "(%02.0f / %02.0f 'C) ", OWOC.forecast[0].temperatureLow, OWOC.forecast[0].temperatureHigh);
    alignText(CENTRE_BOT, Output, layout_XForecast / 2 - 20, layout_YWeather + layout_LineHeight * 2);

    // display.setFont(&FreeSans12pt7b);
    // sprintf(Output, "%02d:%02d-%02d:%02d", hour(OWOC.current.sunrise), minute(OWOC.current.sunrise),
    //         hour(OWOC.current.sunset), minute(OWOC.current.sunset));
    // alignText(CENTRE_BOT, Output, 150, 340);

    // sprintf(Output, "%04.0fhPa", OWOC.current.pressure);
    // alignText(CENTRE_BOT, Output, 150, 405);

    // sprintf(Output, "%03.0f%% Rh", OWOC.current.humidity);
    // alignText(CENTRE_BOT, Output, 150, 446);
}

/*
  return value is percent of moon cycle ( from 0.0 to 0.999999), i.e.:

  0.0: New Moon
  0.125: Waxing Crescent Moon
  0.25: Quarter Moon
  0.375: Waxing Gibbous Moon
  0.5: Full Moon
  0.625: Waning Gibbous Moon
  0.75: Last Quarter Moon
  0.875: Waning Crescent Moon

*/
float getMoonPhase(time_t tdate)
{
    time_t newmoonref = 1263539460; // known new moon date (2010-01-15 07:11)
    // moon phase is 29.5305882 days, which is 2551442.82048 seconds
    float phase = abs(tdate - newmoonref) / (double)2551442.82048;
    phase -= (int)phase; // leave only the remainder
    if (newmoonref > tdate)
        phase = 1 - phase;
    return phase;
}

// Function for drawing the moon
void drawMoon()
{
    const int MoonCentreX = 3.2 * layout_XForecast / 4;
    const int MoonCentreY = layout_YTodayWeatherIcons;
    const int MoonBox = 35;
    float moonphase = getMoonPhase(now());
    int moonage = 29.5305882 * moonphase;
    // Serial.println("moon age: " + String(moonage));
    // convert to appropriate icon
    display.setFont(&moon_Phases36pt7b);
    sprintf(Output, "%c", (char)((int)'A' + (int)(moonage * 25. / 30)));
    display.setTextColor(color_images, 7);
    alignText(CENTRE, Output, MoonCentreX, MoonCentreY);

    display.setFont(&FreeSans12pt7b);
    sprintf(Output, "%02d days old", moonage);
    display.setTextColor(color_images, 7);
    alignText(CENTRE_TOP, Output, MoonCentreX, MoonCentreY + MoonBox - 5);
    // int currentphase = moonphase * 28. + .5;
    // alignText(CENTRE_TOP, moonphasenames[currentphase], MoonCentreX, MoonCentreY + MoonBox + 20);
}

/**
 * Make a test API call to see if we have a valid API key
 *
 * Older keys made for OpenWeather 2.5 OneCall API work, while newer ones won't work, due to the service becoming
 * deprecated.
 */
bool checkIfAPIKeyIsValid(char *ONECALLKEY)
{
    bool failed = false;

    // Create the buffer for holding the API response, make it large enough just in case
    char *data_api;
    Serial.println("checkIfAPIKeyIsValid before malloc");
    data_api = (char *)ps_malloc(100000LL); // was 50000LL
    Serial.println("checkIfAPIKeyIsValid after malloc");

    // Http object used to make GET request
    HTTPClient http;
    http.getStream().setTimeout(10);
    http.getStream().flush();
    http.getStream().setNoDelay(true);
    Serial.println("checkIfAPIKeyIsValid after GET request");

    // Combine the base URL and the API key to do a test call
    char *baseURL = "https://api.openweathermap.org/data/3.0/onecall?lat=45.560001&lon=18.675880&units=metric&appid=";
    char apiTestURL[200];
    sprintf(apiTestURL, "%s%s", baseURL, ONECALLKEY);

    // Begin http by passing url to it
    if (!http.begin(apiTestURL)) {
    Serial.println("http.begin(apiTestURL) failed");
    return true;
}

    delay(300);
    Serial.println("checkIfAPIKeyIsValid after delay");

    // Download data until it's a verified complete download
    // Actually do request
    int httpCode = http.GET();
    Serial.println("checkIfAPIKeyIsValid after httpCode");
    Serial.println(httpCode);

    if (httpCode == 200)
    {
        long n = 0;

        long now = millis();

        while (millis() - now < 1000)
        {
            while (http.getStream().available())
            {
                data_api[n++] = http.getStream().read();
                now = millis();
            }
        }

        data_api[n++] = 0;

        // If the reply constains this string - it's invalid
        if (strstr(data_api, "Invalid API key.") != NULL)
            failed = true;
    }
    else
    {
        // In case there was another HTTP code, it failed
        Serial.print("Error! HTTP Code: ");
        Serial.println(httpCode);
        failed = true;
    }

    // End http
    http.end();
    Serial.println("checkIfAPIKeyIsValid after http.end");

    // Free the memory
    free(data_api);
    Serial.println("checkIfAPIKeyIsValid after free data");

    return !failed;
}
