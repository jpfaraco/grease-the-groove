# Grease the Groove

A Pebble Time 2 app that nudges you to do a small set of push-ups when you have been sitting for a while. Built on the "grease the groove" method (frequent, easy sets well below your max, never to failure) and BJ Fogg's behavior model (tiny behavior, well-timed prompt, small celebration).

## How it works

- A background worker checks your step count every minute.
- Between 9:00 and 19:00, if you took 30 steps or fewer in the last 45 minutes, it opens the app and the watch vibrates.
- The screen shows the number of push-ups. Up = done, Down = not now. No answer in 2 minutes counts as not now.
- At most 6 prompts a day, at least 60 minutes apart.
- Each Monday the number goes up by one if you did more than half of last week's prompts.
- Opening the app from the menu shows today's sets and lets you log a set yourself.

Settings live in `src/c/gtg_shared.h` for now.

## Requirements

- Pebble Time 2 (`emery`), firmware with Health, Pebble Health turned on in the phone app.
- The worker is the watch's single background app slot. If another app uses it, the watch asks which one to keep.

## Build and install

```sh
uv tool install pebble-tool --python 3.13
pebble sdk install latest
pebble build
pebble install --phone <phone-ip>   # phone app: Settings > Phone > Connectivity > LAN developer connection, then Dev Connection on the watch
```

The emulator needs glibc 2.38+ (Ubuntu 24.04 or newer). It does not run on the Raspberry Pi (Debian 12), but building and installing to the watch do.

See `AGENTS.md` for SDK notes.
