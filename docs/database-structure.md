# Firebase Realtime Database Structure

The ESP32 writes the current sensor snapshot to one Firebase path:

```text
/sensor/current
```

## Current Structure

```json
{
  "temperature": 25.6,
  "humidity": 48.2,
  "pm25": null,
  "light": null,
  "smoke": null,
  "comfortIndex": null,
  "humidifierStatus": "OFF",
  "deviceOnline": true,
  "lastUpdated": 1710000000
}
```

## Fields

| Field | Type | Status | Description |
| --- | --- | --- | --- |
| `temperature` | number | Active | DHT22 temperature in Celsius |
| `humidity` | number | Active | DHT22 relative humidity percentage |
| `pm25` | number or null | Reserved | Future PM2.5 concentration reading |
| `light` | number or null | Reserved | Future light intensity reading |
| `smoke` | number or null | Reserved | Future smoke concentration reading |
| `comfortIndex` | number or null | Reserved | Future calculated comfort index |
| `humidifierStatus` | string | Active | Local ESP32 control state, `ON` or `OFF` |
| `deviceOnline` | boolean | Active | Whether the ESP32 reported itself online |
| `lastUpdated` | number | Active | Unix timestamp in seconds |

## Notes

- Temperature and humidity are the only real sensor values used now.
- Reserved sensor fields use `null` until hardware and firmware support are added.
- The dashboard treats old `lastUpdated` values as stale data.
- Local automation decisions should be made on the ESP32 first, then reported to Firebase.

