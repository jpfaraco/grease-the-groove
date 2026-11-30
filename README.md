# Grease the Groove

A Pebble Time 2 app that nudges you to do a small set of push-ups when you have been sitting for a while. Built on the "grease the groove" method (frequent, easy sets well below your max, never to failure) and BJ Fogg's behavior model (tiny behavior, well-timed prompt, small celebration).

## How it works

- A background worker checks your step count every minute.
- Between 9:00 and 19:00, if you took 30 steps or fewer in the last 45 minutes, it opens the app and the watch vibrates.
- The screen shows the number of push-ups. Up = done, Down = not now. No answer in 2 minutes counts as not now.
- At most 6 prompts a day, at least 60 minutes apart.
- Each Monday the number goes up by one if you did more than half of last week's prompts.
- The prompt screen only appears when the worker calls it. Opening the app from the menu shows today's sets and reps, a 7-day chart, this week's total and the current rules.
- Down (or Select) on that screen opens settings (also on the phone: Pebble app > Apps > Grease the Groove > gear, a Clay page synced both ways): nudges on or paused, exercise, reps per set, start and end hour, minutes still, max nudges a day, min time between nudges. Settings are saved on the watch and the worker reads them every minute.

## Requirements

- Pebble Time 2 (`emery`), firmware with Health, Pebble Health turned on in the phone app.
- The worker is the watch's single background app slot. If another app uses it, the watch asks which one to keep.

## Build and install

The Sensor test screen (Settings > Sensor test) records accelerometer and heart rate to the app log for tuning the rep counter. It is only in development builds: `GTG_DEV=1 pebble build`. Capture with `pebble logs --phone <ip> > set.log`.


```sh
uv tool install pebble-tool --python 3.13
pebble sdk install latest
pebble build
pebble install --phone <phone-ip>   # phone app: Settings > Phone > Connectivity > LAN developer connection, then Dev Connection on the watch
```

The emulator needs glibc 2.38+ (Ubuntu 24.04 or newer). It does not run on the Raspberry Pi (Debian 12), but building and installing to the watch do.

See `AGENTS.md` for SDK notes.
