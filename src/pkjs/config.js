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
      { "type": "heading", "defaultValue": "Exercise" },
      { "type": "toggle", "messageKey": "NudgesOn", "label": "Nudges on", "defaultValue": true },
      {
        "type": "select",
        "messageKey": "Exercise",
        "label": "Exercise",
        "defaultValue": "0",
        "options": [
          { "label": "Push-ups", "value": "0" },
          { "label": "Squats", "value": "1" },
          { "label": "Sit-ups", "value": "2" },
          { "label": "Pull-ups", "value": "3" },
          { "label": "Dips (on a chair)", "value": "4" }
        ]
      },
      { "type": "slider", "messageKey": "Reps", "label": "Reps per set", "defaultValue": 5, "min": 1, "max": 50, "step": 1 }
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
