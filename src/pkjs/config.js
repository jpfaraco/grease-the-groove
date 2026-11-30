module.exports = [
  {
    "type": "heading",
    "defaultValue": "Grease the Groove"
  },
  {
    "type": "text",
    "defaultValue": "Small sets through the day, well below your max, never to failure. The watch nudges you when you have been still for a while."
  },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "Exercises" },
      { "type": "toggle", "messageKey": "NudgesOn", "label": "Nudges on", "defaultValue": true },
      {
        "type": "checkboxgroup",
        "messageKey": "Exercises",
        "label": "Exercises in the rotation",
        "defaultValue": [true, true, false, false, false],
        "options": ["Push-ups", "Squats", "Sit-ups", "Pull-ups", "Dips (on a chair)"]
      },
      {
        "type": "text",
        "defaultValue": "The watch alternates between them. Reps adjust by themselves from the pace it sees: slower at the end means one less next time, three easy sets in a row means one more."
      }
    ]
  },
  {
    "type": "section",
    "items": [
      { "type": "heading", "defaultValue": "When to nudge" },
      { "type": "slider", "messageKey": "StartHour", "label": "Start (hour)", "defaultValue": 9, "min": 5, "max": 12, "step": 1 },
      { "type": "slider", "messageKey": "EndHour", "label": "End (hour)", "defaultValue": 19, "min": 13, "max": 23, "step": 1 },
      { "type": "slider", "messageKey": "SitMinutes", "label": "After being still for (minutes)", "defaultValue": 45, "min": 15, "max": 120, "step": 5 },
      { "type": "slider", "messageKey": "MaxPerDay", "label": "Max nudges a day", "defaultValue": 6, "min": 1, "max": 12, "step": 1 },
      { "type": "slider", "messageKey": "GapMinutes", "label": "Min time between nudges (minutes)", "defaultValue": 60, "min": 30, "max": 180, "step": 15 }
    ]
  },
  {
    "type": "submit",
    "defaultValue": "Save"
  }
];
