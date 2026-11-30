var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var clay = new Clay(clayConfig);

// The watch sends its current settings when the app opens, so the page shows
// what is really on the watch, including changes made on the watch itself.
Pebble.addEventListener('appmessage', function(e) {
  var p = e.payload;
  if (p.Reps === undefined) {
    return;
  }
  clay.setSettings({
    NudgesOn: !!p.NudgesOn,
    Exercise: String(p.Exercise),
    Reps: p.Reps,
    StartHour: p.StartHour,
    EndHour: p.EndHour,
    SitMinutes: p.SitMinutes,
    MaxPerDay: p.MaxPerDay,
    GapMinutes: p.GapMinutes
  });
});

Pebble.addEventListener('ready', function() {
  Pebble.sendAppMessage({ Request: 1 });
});
