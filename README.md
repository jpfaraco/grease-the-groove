# Grease the Groove

A Pebble Time 2 app that nudges you to do a small set of push-ups when you have been sitting for a while. Built on the "grease the groove" method (frequent, easy sets well below your max, never to failure) and BJ Fogg's behavior model (tiny behavior, well-timed prompt, small celebration).

## Principles

- **Set and forget.** Configure once on the phone. After that the app finds the moment, picks the exercise and sizes the set by itself.
- **Don't make me think.** At the moment of a set there is one decision at most (start or not now). Counting, ending the set and adjusting reps are the watch's job.

Any new feature has to pass both.

## How it works

- A background worker checks your step count every minute.
- Between 9:00 and 19:00, if you took 30 steps or fewer in the last 45 minutes, it opens the app and the watch vibrates.
- The screen shows the number of push-ups. Up = done, Down = not now. No answer in 2 minutes counts as not now.
- At most 6 prompts a day, at least 60 minutes apart.
- Each Monday the number goes up by one if you did more than half of last week's prompts.
- Nudges come from the worker only. The nudge shows the exercise with an animated figure: Up starts, Down skips. After 4 s to get in position the watch counts reps live and ends the set when the movement stops (or on a button). If it counted nothing it asks how many.
- Reps adjust per exercise from the pace the watch sees. Each exercise starts untested and its first nudge is a test set; sets are half of it.
- Opening the app shows today's sets and reps, a 7-day chart, this week's total and the next nudge. Down (or Select) opens "set now": pick any exercise and do a set.
- All settings are on the phone: Pebble app > Apps > Grease the Groove > gear (nudges on/off, exercises in the rotation, hours, minutes still, max a day, min gap). The phone is the source of truth.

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

## Release

Pushing to the `release` branch publishes to the Pebble appstore through `.github/workflows/publish.yml` (GitHub OIDC, no stored credentials). Bump `version` in `package.json` on `main`, write its changelog in `store/release-notes/<version>.txt` (one or two plain sentences, shown in the Pebble app), then:

```sh
git push origin main:release
```

The store rejects runs from any other workflow file or branch.

## License

MIT, see `LICENSE`.
