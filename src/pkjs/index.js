var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var clay = new Clay(clayConfig);

// The watch sends its current settings when the app opens, so the page shows
// what is really on the watch, including changes made on the watch itself.
Pebble.addEventListener('appmessage', function(e) {
  var p = e.payload;
  if (p.StartHour === undefined) {
    return;
  }
  var exercises = [];
  for (var i = 0; i < 5; i++) {
    var v = i === 0 ? p.Exercises : p['Exercises[' + i + ']'];
    if (v === undefined) { v = p['Exercises' + i]; }
    if (v === undefined && Array.isArray(p.Exercises)) { v = p.Exercises[i]; }
    exercises.push(!!v);
  }
  clay.setSettings({
    NudgesOn: !!p.NudgesOn,
    Exercises: exercises,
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
