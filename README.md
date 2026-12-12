# JMA Weather App

Pebble app showing the Japan Meteorological Agency (JMA) official 7-day weather forecast for all 142 forecast areas in Japan.

- Official JMA published forecast (not model data), fetched from the JMA bosai JSON endpoints
- All 142 forecast areas, grouped by prefecture; GPS or manual selection
- Japanese / English display, normal / inverted theme
- Today and tomorrow: weather, precipitation probability, min/max temperatures

Pebble appstore: https://apps.repebble.com/c4df17063f1c48c290b907af

## Building

```sh
pebble build
```

Builds for all seven Pebble platforms (aplite, basalt, chalk, diorite, emery, flint, gabbro) in a single .pbw.
