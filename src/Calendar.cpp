#include "Calendar.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

// give up if no data arrives for this long
static const unsigned long READ_TIMEOUT_MS = 10000;

static bool ensureWifi()
{
    if (WiFi.status() == WL_CONNECTED)
        return true;
    Serial.println("WiFi lost, reconnecting...");
    WiFi.reconnect();
    for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++)
        delay(500);
    return WiFi.status() == WL_CONNECTED;
}

bool fetchCalendar(const char *url, int calID, long firstDay, int numDays, entry *entries, int &count,
                   int maxEntries)
{
    if (!ensureWifi())
        return false;

    WiFiClientSecure client;
    client.setInsecure(); // no certificate check, same as before

    HTTPClient http;
    http.useHTTP10(true); // no chunked transfer encoding, so the stream is the plain file
    http.setTimeout(READ_TIMEOUT_MS);
    if (!http.begin(client, url))
    {
        Serial.printf("Calendar %d: http.begin failed\n", calID);
        return false;
    }

    int httpCode = http.GET();
    if (httpCode != 200)
    {
        Serial.printf("Calendar %d: HTTP %d\n", calID, httpCode);
        http.end();
        return false;
    }

    const int startCount = count;
    ICalParser *parser = new ICalParser(entries, count, maxEntries, calID, firstDay, numDays);

    int remaining = http.getSize(); // -1 if the server did not send a length
    WiFiClient *stream = http.getStreamPtr();
    static char buf[1024];
    size_t total = 0;
    unsigned long lastData = millis();

    // read until the calendar is complete, the server closes the connection or nothing arrives anymore
    while (!parser->complete() && remaining != 0)
    {
        int avail = stream->available();
        if (avail > 0)
        {
            int n = stream->read((uint8_t *)buf, avail < (int)sizeof(buf) ? avail : (int)sizeof(buf));
            if (n > 0)
            {
                parser->feed(buf, n);
                total += n;
                if (remaining > 0)
                    remaining -= n;
                lastData = millis();
            }
            continue;
        }
        if (!stream->connected())
            break;
        if (millis() - lastData > READ_TIMEOUT_MS)
        {
            Serial.printf("Calendar %d: timeout\n", calID);
            break;
        }
        delay(5);
    }
    http.end();

    parser->finish();
    bool ok = parser->complete();
    Serial.printf("Calendar %d: %u bytes, %d events, %d occurrences shown%s\n", calID, (unsigned)total,
                  parser->eventsParsed(), count - startCount, ok ? "" : " - INCOMPLETE, discarded");
    delete parser;

    if (!ok)
        count = startCount;
    return ok;
}
