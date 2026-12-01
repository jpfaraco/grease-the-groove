var Clay = require('@rebble/clay');
var clayConfig = require('./config');

// The phone is the only place for settings. Clay keeps them in the phone app and sends them to
// the watch when João saves.
var clay = new Clay(clayConfig);
