var Clay = require('@rebble/clay');
var clayConfig = require('./config');

// Runs inside the settings page. Puts every label, heading and text inside a section on the same
// left line (18 px from the section edge); Clay indents checkbox items, toggles and sliders by
// different amounts.
function customFn() {
  var css = [
    '.section .component { padding-left: 0 !important; padding-right: 0 !important; }',
    '.section .component-heading, .section .component-text, .section .component-checkbox' +
      ' { padding-left: 18px !important; padding-right: 18px !important; }',
    '.section .component-toggle > label, .section .component-slider > label' +
      ' { padding-left: 18px !important; padding-right: 18px !important; }',
    '.section .checkbox-group > label { padding-left: 0 !important; padding-right: 0 !important; }',
    '.section .label, .section h4, .section p { margin-left: 0 !important; padding-left: 0 !important; }'
  ].join('\n');
  var style = document.createElement('style');
  style.appendChild(document.createTextNode(css));
  document.head.appendChild(style);
}

// The phone is the only place for settings. Clay keeps them in the phone app and sends them to
// the watch when João saves.
var clay = new Clay(clayConfig, customFn);

// Backup of the watch's history and reps (see src/c/phone_sync.c). Uninstalling the app wipes
// the watch's storage, so the phone keeps the last copy and offers it every time the app opens.
// The watch only applies it while it has no sets of its own.
var BACKUP_KEY = 'gtg_backup';

Pebble.addEventListener('appmessage', function(e) {
  var data = e.payload && e.payload.Backup;
  if (data && data.length) {
    localStorage.setItem(BACKUP_KEY, JSON.stringify({ at: Date.now(), data: data }));
  }
});

Pebble.addEventListener('ready', function() {
  var saved = localStorage.getItem(BACKUP_KEY);
  if (!saved) {
    return;
  }
  try {
    Pebble.sendAppMessage({ Restore: JSON.parse(saved).data });
  } catch (err) {
    console.log('Backup not sent: ' + err);
  }
});
