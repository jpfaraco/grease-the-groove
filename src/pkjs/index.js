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
