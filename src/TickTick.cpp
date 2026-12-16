/*
    TickTick Open API client for Inkplate Hub.
    API docs: https://developer.ticktick.com/docs#/openapi
*/

#include "TickTick.h"
#include "Util.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// Parses TickTick's "2025-11-13T03:00:00+0000" into a UTC time_t; returns false if malformed
static bool parseDueDate(const char *s, time_t *out)
{
    int Y, M, D, h, m, sec;
    char sign = '+';
    int offH = 0, offM = 0;
    int n = sscanf(s, "%4d-%2d-%2dT%2d:%2d:%2d%c%2d%2d", &Y, &M, &D, &h, &m, &sec, &sign, &offH, &offM);
    if (n < 6)
        return false;
    long offset = (n >= 9) ? (offH * 3600L + offM * 60L) * (sign == '-' ? -1 : 1) : 0;
    *out = (time_t)(daysFromCivil(Y, M, D) * 86400L + h * 3600L + m * 60L + sec - offset);
    return true;
}

// date as comparable number yyyymmdd
static long dateKey(const struct tm &t)
{
    return (t.tm_year + 1900) * 10000L + (t.tm_mon + 1) * 100L + t.tm_mday;
}

// overdue -> due today; inside each group: high priority first, then earlier due
static int cmpTasks(const void *a, const void *b)
{
    const Task *x = (const Task *)a;
    const Task *y = (const Task *)b;
    if (x->overdue != y->overdue)
        return x->overdue ? -1 : 1;
    if (x->priority != y->priority)
        return y->priority - x->priority;
    time_t tx = mktime((struct tm *)&x->due);
    time_t ty = mktime((struct tm *)&y->due);
    return (tx > ty) - (tx < ty);
}

int tickTickTokenDaysLeft(const char *expires)
{
    int Y, M, D;
    if (!expires || sscanf(expires, "%4d-%2d-%2d", &Y, &M, &D) != 3)
        return TICKTICK_EXPIRY_UNKNOWN;

    time_t now = time(nullptr);
    struct tm today;
    localtime_r(&now, &today);
    return (int)(daysFromCivil(Y, M, D) - daysFromCivil(today.tm_year + 1900, today.tm_mon + 1, today.tm_mday));
}

int fetchTickTickTasks(const char *token, const char *projectId, Task *out, int maxTasks)
{
    char url[160];
    snprintf(url, sizeof(url), "https://api.ticktick.com/open/v1/project/%s/data", projectId);

    WiFiClientSecure client;
    client.setInsecure(); // no CA pinning, same trust level as the calendar download

    HTTPClient http;
    http.useHTTP10(true); // avoid chunked encoding so the JSON can be parsed straight from the stream
    if (!http.begin(client, url))
    {
        Serial.println("TickTick: http.begin failed");
        return TICKTICK_ERR_OTHER;
    }

    char auth[300];
    snprintf(auth, sizeof(auth), "Bearer %s", token);
    http.addHeader("Authorization", auth);

    int httpCode = http.GET();
    Serial.printf("TickTick: HTTP %d\n", httpCode);
    if (httpCode == 401 || httpCode == 403)
    {
        http.end();
        return TICKTICK_ERR_AUTH;
    }
    if (httpCode != 200)
    {
        http.end();
        return TICKTICK_ERR_OTHER;
    }

    // only keep the fields we need, the full response is much bigger
    JsonDocument filter;
    JsonObject f = filter["tasks"].add<JsonObject>();
    f["title"] = true;
    f["status"] = true;
    f["priority"] = true;
    f["dueDate"] = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();
    if (err)
    {
        Serial.printf("TickTick: JSON error %s\n", err.c_str());
        return TICKTICK_ERR_OTHER;
    }

    time_t now = time(nullptr);
    struct tm today;
    localtime_r(&now, &today);
    long todayKey = dateKey(today);

    int count = 0;
    for (JsonObject t : doc["tasks"].as<JsonArray>())
    {
        if ((t["status"] | 0) != 0) // 0 = open, 2 = completed
            continue;

        Task task = {};
        task.priority = t["priority"] | 0;

        // only tasks with a due date of today or earlier are shown
        const char *due = t["dueDate"] | (const char *)nullptr;
        time_t dueUtc;
        if (!due || !parseDueDate(due, &dueUtc))
            continue; // no due date: not shown
        localtime_r(&dueUtc, &task.due);
        long k = dateKey(task.due);
        if (k > todayKey)
            continue; // due in the future: not shown
        task.overdue = k < todayKey;

        sanitizeText(t["title"] | "", task.title, sizeof(task.title));
        if (task.title[0] == '\0')
            continue;

        if (count < maxTasks)
        {
            out[count++] = task;
        }
        else
        {
            // buffer full: replace the lowest ranked task if this one ranks higher
            int worst = 0;
            for (int i = 1; i < count; i++)
                if (cmpTasks(&out[i], &out[worst]) > 0)
                    worst = i;
            if (cmpTasks(&task, &out[worst]) >= 0)
                continue;
            out[worst] = task;
        }
        Serial.printf("TickTick: [%s] p%d %s\n", task.overdue ? "overdue" : "today", task.priority, task.title);
    }

    qsort(out, count, sizeof(Task), cmpTasks);
    Serial.printf("TickTick: %d tasks shown\n", count);
    return count;
}
