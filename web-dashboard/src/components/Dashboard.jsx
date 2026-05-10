import { useEffect, useMemo, useState } from 'react';
import { onValue, ref } from 'firebase/database';
import {
  Activity,
  CloudSun,
  Droplets,
  Gauge,
  Lightbulb,
  Power,
  ShieldAlert,
  Thermometer,
  Wind,
  Fan,
  Bell,
  CircleDot
} from 'lucide-react';
import { database, firebaseConfigReady } from '../firebase.js';
import SensorCard from './SensorCard.jsx';
import StatusBadge from './StatusBadge.jsx';

const STALE_AFTER_SECONDS = 60;

const defaultSensorData = {
  temperature: null,
  humidity: null,
  pm25: null,
  light: null,
  smoke: null,
  comfortIndex: null,
  humidifierStatus: 'OFF',
  pmFanStatus: '--',
  temperatureFanStatus: '--',
  mistMode: 'AUTO',
  ringStatus: '--',
  gasAlarm: false,
  deviceOnline: false,
  lastUpdated: null
};

function formatNumber(value, digits = 1) {
  return typeof value === 'number' && Number.isFinite(value) ? value.toFixed(digits) : '--';
}

function formatInteger(value) {
  return typeof value === 'number' && Number.isFinite(value) ? Math.round(value).toString() : '--';
}

function formatTimestamp(seconds) {
  if (!seconds) {
    return 'No updates yet';
  }

  return new Intl.DateTimeFormat(undefined, {
    month: 'short',
    day: 'numeric',
    hour: '2-digit',
    minute: '2-digit',
    second: '2-digit'
  }).format(new Date(seconds * 1000));
}

function getAgeSeconds(seconds) {
  if (!seconds) {
    return Number.POSITIVE_INFINITY;
  }

  return Math.floor(Date.now() / 1000) - seconds;
}

function getHumidityTone(humidity) {
  if (typeof humidity !== 'number') {
    return 'muted';
  }

  if (humidity < 30 || humidity > 70) {
    return 'danger';
  }

  if (humidity < 40 || humidity > 65) {
    return 'warning';
  }

  return 'normal';
}

function getTemperatureTone(temperature) {
  if (typeof temperature !== 'number') {
    return 'muted';
  }

  if (temperature < 10 || temperature > 35) {
    return 'danger';
  }

  if (temperature < 15 || temperature >= 29) {
    return 'warning';
  }

  return 'normal';
}

function getPm25Tone(pm25) {
  if (typeof pm25 !== 'number') {
    return 'muted';
  }

  if (pm25 >= 50) {
    return 'danger';
  }

  if (pm25 >= 15) {
    return 'warning';
  }

  return 'normal';
}

function getLightTone(light) {
  if (typeof light !== 'number') {
    return 'muted';
  }

  if (light <= 300) {
    return 'warning';
  }

  if (light >= 500) {
    return 'normal';
  }

  return 'muted';
}

function getSmokeTone(smoke, gasAlarm) {
  if (typeof smoke !== 'number') {
    return 'muted';
  }

  if (gasAlarm || smoke >= 1500) {
    return 'danger';
  }

  return 'normal';
}

function getStatusText(value, fallback = '--') {
  if (value === null || value === undefined || value === '') {
    return fallback;
  }

  if (typeof value === 'boolean') {
    return value ? 'ON' : 'OFF';
  }

  return String(value);
}

export default function Dashboard() {
  const [sensorData, setSensorData] = useState(defaultSensorData);
  const [firebaseError, setFirebaseError] = useState('');
  const [now, setNow] = useState(Date.now());

  useEffect(() => {
    if (!firebaseConfigReady || !database) {
      setFirebaseError('Firebase environment variables are not configured.');
      return undefined;
    }

    const sensorRef = ref(database, '/sensor/current');

    const unsubscribe = onValue(
      sensorRef,
      (snapshot) => {
        setSensorData({ ...defaultSensorData, ...snapshot.val() });
        setFirebaseError('');
      },
      (error) => {
        setFirebaseError(error.message);
      }
    );

    return () => unsubscribe();
  }, []);

  useEffect(() => {
    const timer = window.setInterval(() => setNow(Date.now()), 10000);
    return () => window.clearInterval(timer);
  }, []);

  const deviceState = useMemo(() => {
    const ageSeconds = getAgeSeconds(sensorData.lastUpdated);
    const stale = ageSeconds > STALE_AFTER_SECONDS;
    const online = sensorData.deviceOnline === true && !stale;

    return {
      ageSeconds,
      stale,
      online,
      label: online ? 'Online' : 'Offline',
      tone: online ? 'online' : 'offline'
    };
  }, [sensorData.deviceOnline, sensorData.lastUpdated, now]);

  const humidifierOn = sensorData.humidifierStatus === 'ON';

  const updateFooter = deviceState.stale
    ? 'Data may be outdated'
    : `Updated ${Math.max(deviceState.ageSeconds, 0)}s ago`;

  return (
    <main className="app-shell">
      <section className="dashboard-hero">
        <div>
          <p className="eyebrow">ESP32 Smart Home</p>
          <h1>IoT Monitoring Dashboard</h1>
          <p className="hero-copy">
            Real-time indoor climate telemetry with local automation status from Firebase Realtime
            Database.
          </p>
        </div>

        <div className="hero-status-panel">
          <StatusBadge status={deviceState.tone}>
            <Activity size={16} />
            {deviceState.label}
          </StatusBadge>
          <span className="last-updated">{formatTimestamp(sensorData.lastUpdated)}</span>
        </div>
      </section>

      {firebaseError ? (
        <div className="alert-banner">Firebase connection error: {firebaseError}</div>
      ) : null}

      <section className="dashboard-grid">
        <SensorCard
          icon={Thermometer}
          label="Temperature"
          value={formatNumber(sensorData.temperature, 1)}
          unit="°C"
          tone={getTemperatureTone(sensorData.temperature)}
          footer={updateFooter}
        />

        <SensorCard
          icon={Droplets}
          label="Humidity"
          value={formatNumber(sensorData.humidity, 1)}
          unit="%"
          tone={getHumidityTone(sensorData.humidity)}
          footer="Humidity control status"
        />

        <SensorCard
          icon={Power}
          label="Humidifier"
          value={getStatusText(sensorData.humidifierStatus, 'OFF')}
          unit=""
          tone={humidifierOn ? 'normal' : 'muted'}
          footer={`Device ${getStatusText(sensorData.humidifierStatus, 'OFF')}`}
        />

        <SensorCard
          icon={Activity}
          label="Device Status"
          value={deviceState.label}
          unit=""
          tone={deviceState.online ? 'normal' : 'danger'}
          footer={deviceState.online ? 'Live telemetry active' : 'Offline or stale telemetry'}
        />

        <SensorCard
          icon={Wind}
          label="PM2.5"
          value={formatNumber(sensorData.pm25, 1)}
          unit="µg/m³"
          tone={getPm25Tone(sensorData.pm25)}
          footer={`PM fan: ${getStatusText(sensorData.pmFanStatus)}`}
        />

        <SensorCard
          icon={Lightbulb}
          label="Light"
          value={formatNumber(sensorData.light, 1)}
          unit="lx"
          tone={getLightTone(sensorData.light)}
          footer={`Ring: ${getStatusText(sensorData.ringStatus)}`}
        />

        <SensorCard
          icon={ShieldAlert}
          label="Smoke"
          value={formatInteger(sensorData.smoke)}
          unit="ADC"
          tone={getSmokeTone(sensorData.smoke, sensorData.gasAlarm)}
          footer={`Gas alarm: ${sensorData.gasAlarm ? 'ON' : 'OFF'}`}
        />

        <SensorCard
          icon={CloudSun}
          label="Comfort Index"
          value={formatNumber(sensorData.comfortIndex, 1)}
          unit=""
          tone="normal"
          footer="Calculated from temperature and humidity"
        />

        <SensorCard
          icon={Fan}
          label="PM Fan"
          value={getStatusText(sensorData.pmFanStatus)}
          unit=""
          tone={sensorData.pmFanStatus === 'HIGH' ? 'danger' : sensorData.pmFanStatus === 'MID' ? 'warning' : 'normal'}
          footer="Controlled by PM2.5 value"
        />

        <SensorCard
          icon={Fan}
          label="Temperature Fan"
          value={getStatusText(sensorData.temperatureFanStatus)}
          unit=""
          tone={sensorData.temperatureFanStatus === 'HIGH' ? 'danger' : sensorData.temperatureFanStatus === 'MID' ? 'warning' : 'normal'}
          footer="Controlled by temperature value"
        />

        <SensorCard
          icon={CircleDot}
          label="Mist Mode"
          value={getStatusText(sensorData.mistMode)}
          unit=""
          tone={sensorData.mistMode === 'MANUAL' ? 'warning' : 'normal'}
          footer="Button toggles AUTO/MANUAL"
        />

        <SensorCard
          icon={Bell}
          label="Gas Alarm"
          value={sensorData.gasAlarm ? 'ON' : 'OFF'}
          unit=""
          tone={sensorData.gasAlarm ? 'danger' : 'normal'}
          footer="MQ-2 threshold: 1500 ADC"
        />
      </section>

      <section className="dashboard-footer">
        <div>
          <Gauge size={18} />
          <span>Firebase path</span>
          <strong>/sensor/current</strong>
        </div>
        <div>
          <Activity size={18} />
          <span>Refresh mode</span>
          <strong>Realtime</strong>
        </div>
      </section>
    </main>
  );
}