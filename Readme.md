![splash](img/splash.png)

# Inkplate Hub

Inkplate display that shows the appointments from a google Calendar and weather for the current and next three days. The temperature and rain for the next 24 h is displayed as well.

Data is fetched through Wifi from google and openweathermap.org, using the OneCall API.
The screen refreshes every 2 hours (not between 22:00 and 06:00) and then goes to sleep to save energy. Battery is expected to last several months.

![splash](img/info.png)

## Materials

- [Inkplate 10](https://soldered.com/product/inkplate-10-9-7-e-paper-board-copy/) by soldered.com

## How to build

This is a [PlatformIO](https://platformio.org/) project.

- Make an account at https://openweathermap.org/ and sign up to the [OneCall Subscription](https://openweathermap.org/api/one-call-3) (1000 Calls per day are for free, I suggest you limit the calls that are possible to 900, to be safe)
- Install PlatformIO (e.g. the VS Code extension)
- Copy `include/credentials_example.h` to `include/credentials.h` and fill in your information (Wifi password, location for weather, time zone, calendar urls)
- Build and upload with `pio run -t upload` (or the PlatformIO upload button). All libraries are listed in `platformio.ini` and installed automatically.

### TickTick tasks (optional)

Open tasks from one TickTick list can be shown in an "Aufgaben" section below today's appointments. Only tasks due today or overdue are shown, tasks without a due date are ignored (overdue ones with their date in bold, high priority marked with `!`).

- Register an app at https://developer.ticktick.com/manage and set its OAuth redirect URL to `http://localhost:8080/callback`
- Run `python tools/ticktick_token.py <client_id> <client_secret>` and log in when the browser opens
- Copy the printed `TICKTICK_TOKEN` and `tickTickTokenExpires` lines and the id of the list you want (`tickTickProject`) into `include/credentials.h`
- The token is valid for about 180 days. From 14 days before it expires the display shows "Token laeuft in N Tagen ab"; run the script again then.

Leave `TICKTICK_TOKEN` empty to hide the section.

## Project layout

- `src/` - firmware source (`main.cpp`, `Calendar.cpp` + `ICalParser.cpp` for the calendars, `TickTick.cpp`, `Network.cpp`)
- `include/` - headers, fonts and converted icons
- `icons/` - source PNG weather icons, convert them with `tools/iconConvert.py`
- `tools/` - helper scripts (icon conversion, TickTick token)
- `img/` - images for this readme

## Acknowledgement

This code heavily uses the two examples given by soldered.com:

- [Google Calendar](https://github.com/SolderedElectronics/Inkplate-Arduino-library/tree/master/examples/Inkplate10/Projects/Inkplate10_Google_Calendar)
- [Openweather Station](https://github.com/SolderedElectronics/Inkplate-Arduino-library/tree/master/examples/Inkplate10/Projects/Inkplate10_OpenWeather_Station)

Thanks for soldered.com for these educational examples and the support they offered by email.

The interpretation of the openweather API is done by the library by [Jessica Hersey](https://github.com/JHershey69) available [here](https://github.com/JHershey69/OpenWeatherOneCall).

The fonts used are given by [Adafruit GFX](https://github.com/adafruit/Adafruit-GFX-Library).

Inspration was taken from these awesome projects:

- [MagInkDash](https://github.com/speedyg0nz/MagInkDash) by speedyg0nz
- [Inkplate 10 Weather Calendar](https://github.com/chrisjtwomey/inkplate10-weather-cal) by chrisjtwomey
- [inkycal](https://github.com/aceinnolab/Inkycal) by aceisace

## Known problems

- The code is a mess, sorry
- Repeating events are supported for daily/weekly/monthly/yearly rules (incl. exceptions and moved instances); unusual rules (e.g. BYSETPOS, "last workday of the month") only show their first occurrence
- Times with a TZID are interpreted in the time zone of the display (`TIMEZONE` in credentials.h)
- Umlaute are written as ae/oe/ue, the ° symbol and emojis are not shown
- long entry names are shortened with "..." to fit their column

<a href="https://www.buymeacoffee.com/dogerber" target="_blank"><img src="https://www.buymeacoffee.com/assets/img/custom_images/orange_img.png" alt="Buy Me A Coffee" style="height: 41px !important;width: 174px !important;box-shadow: 0px 3px 2px 0px rgba(190, 190, 190, 0.5) !important;-webkit-box-shadow: 0px 3px 2px 0px rgba(190, 190, 190, 0.5) !important;" ></a>
