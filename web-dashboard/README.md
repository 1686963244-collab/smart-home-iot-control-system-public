# Web Dashboard

This is the React + Vite dashboard for the ESP32 Smart Home IoT Monitoring and Control System.

## Install Dependencies

```bash
npm install
```

## Configure Firebase

Copy the environment example:

```bash
cp .env.example .env
```

Fill in your Firebase web app values:

```text
VITE_FIREBASE_API_KEY=
VITE_FIREBASE_AUTH_DOMAIN=
VITE_FIREBASE_DATABASE_URL=
VITE_FIREBASE_PROJECT_ID=
VITE_FIREBASE_STORAGE_BUCKET=
VITE_FIREBASE_MESSAGING_SENDER_ID=
VITE_FIREBASE_APP_ID=
```

Keep `.env` private. It is ignored by Git.

## Run Locally

```bash
npm run dev
```

Vite will start the dashboard, usually at:

```text
http://localhost:5173
```

## Firebase Data Flow

The dashboard imports the Firebase Realtime Database instance from `src/firebase.js` and listens to:

```text
/sensor/current
```

The listener updates the UI automatically whenever the ESP32 writes a new JSON object.

If `deviceOnline` is false or `lastUpdated` is older than 60 seconds, the UI shows the device as offline or stale.

