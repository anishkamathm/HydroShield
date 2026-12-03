# HydroShield

**Monitor. Detect. Protect.** A custom single-device IoT water-quality monitoring dashboard for an ESP32, replacing ThingSpeak. Version 1 source implementation and browser-tested standalone demo. The live cloud integration still requires configuration and end-to-end verification.

## Quick start: no installation

Open `preview/HydroShield_Demo.html` in Chrome or Edge. Select Good, Caution, Poor, Offline or Sensor fault. Select Auto demo to cycle scenarios about every 15 seconds. Visit Dashboard, Analytics, Historical Data, Alerts, Device Monitoring and Settings. Demo data is simulated, does not connect to a database, and must not be interpreted as real measurements. The offline file uses a bundled older React runtime and SVG charts; the Next.js app uses modern React and Recharts. Do not deploy the offline preview as a live dashboard.

## Start the full Next.js project on Windows

Install Node.js 22 LTS (or a supported version), Git, and optionally VS Code. Extract the ZIP and open a terminal in the HydroShield directory (the one containing package.json):

```powershell
npm install
Copy-Item .env.example .env.local
npm run dev
```

Visit http://localhost:3000. Demo mode works without credentials. For verification run `npm test`, `npm run typecheck`, `npm run lint`, and `npm run build`. The package registry was unavailable in the authoring environment; dependency resolution, generated lockfile, lint, framework typecheck and production build must be completed on a network-enabled machine. Commit the generated package-lock.json after installing. Review npm audit and supported package versions before public deployment.

## Architecture

```mermaid
flowchart TD
 T[DS18B20 - GPIO4] --> E[ESP32]
 D[TDS - GPIO34] --> E
 U[Turbidity - GPIO35] --> E
 E --> L[Local alert LED - GPIO25]
 E -->|HTTPS POST + device key| A[Next.js API]
 A -->|Service role / atomic RPC| S[(Supabase PostgreSQL)]
 S -->|Authenticated Realtime| W[React dashboard]
 W -->|Authenticated read and operator actions| A
```

The browser and firmware never receive the service-role credential. The device key is distinct from the operator login. The server generates UTC timestamps and computes status independently of the firmware LED. The database serializes writes per device and opens at most one unresolved threshold-breach incident. Unknown readings do not resolve an active incident; a subsequent valid good/caution reading does.

## Connect Supabase

1. Create a Supabase project and open SQL Editor. Run `supabase/migrations/001_hydroshield.sql` once in a fresh project. It creates the default device, database tables, restricted RLS, Realtime publication and ingestion RPC. Do not rerun on the same database without reviewing migration state.
2. Under Authentication > Users, create an operator with email and password. Disable open signups if not needed. Copy that user's UUID and run `insert into public.operators(user_id) values ('YOUR-USER-UUID');` (replace placeholder). Membership is required for dashboard access. Do not create a public policy.
3. In `.env.local`, fill `NEXT_PUBLIC_SUPABASE_URL`, `NEXT_PUBLIC_SUPABASE_ANON_KEY`, `SUPABASE_SERVICE_ROLE_KEY`. Use the project URL and the corresponding public anon key and private service-role key. Keep the service role server-only.
4. Keep `HYDRO_DEVICE_ID=hydroshield-esp32-01`. Generate a long random device key (minimum 24 characters) with `node -e "console.log(require('crypto').randomBytes(32).toString('hex'))"` and store in `HYDRO_DEVICE_API_KEY`. Never commit secrets.
5. Restart the server after editing environment variables. In Settings, choose Live and sign in. An empty/offline state is expected until the first reading arrives.

### Smoke test before connecting hardware

Use a local Next.js server and the real device key in a PowerShell variable, not in committed files:

```powershell
$headers = @{ 'X-Device-Key' = '<YOUR-PRIVATE-DEVICE-KEY>' }
$payload = @{ deviceId='hydroshield-esp32-01'; temperature=26.4; tds=286; clarity=94; alert=$false; temperatureValid=$true; tdsValid=$true; clarityValid=$true } | ConvertTo-Json
Invoke-RestMethod -Method Post -Uri 'http://localhost:3000/api/readings' -Headers $headers -ContentType 'application/json' -Body $payload
```

Expected HTTP 201; the live dashboard should show the sample. This is a **test packet**, not a measured water sample. Use a test Supabase project or remove test rows/incidents before collecting real data. Repeat with TDS 780, clarity 32 and alert true, allowing at least 2 seconds between requests. Verify the incident appears once, acknowledge it, then send normal readings to resolve it. Send a bad key (401), malformed payload (400) and consecutive requests under 2 seconds (429). Check unauthorized operator access (401). Wait over the stale timeout to verify offline. Never enable public database writes.

## Deploy to Vercel

Push the source to a new GitHub repository, excluding `.env.local` and `secrets.h`. Import the repository in Vercel, choose Next.js, add the same five environment variables in project settings, and deploy. Use HTTPS deployment URL in firmware. Ensure production deployment protection permits the device endpoint (it still requires its own device key). Check function usage, Supabase data size, and Realtime usage against current plan limits. At 15 seconds, one device produces about 5,760 rows/day; the database grows continuously. Consider a scheduled retention policy after deciding how much data to keep. No service account or deployment was created in this chat.

## ESP32 firmware

Open `firmware/HydroShield/HydroShield.ino` in Arduino IDE. Install the ESP32 Arduino board package and OneWire/DallasTemperature libraries. Select ESP32 Dev Module. Copy `secrets.example.h` to `secrets.h` beside the sketch, then edit Wi-Fi SSID/password, URL, device ID, device key and root CA. ESP32 needs 2.4 GHz Wi-Fi. The HTTPS endpoint's trusted root CA PEM must match the actual deployed certificate chain; obtain it from a trusted certificate authority source and confirm chain verification on a computer. The sketch synchronizes time by NTP and intentionally refuses to upload before the clock is ready. Never use `setInsecure()`. Replace the root CA if the deployment chain changes. Upload the sketch; open Serial Monitor at 115200 baud and check HTTP 201.

Pin assignments remain unchanged. DS18B20 normally needs a 4.7k pull-up to 3.3V. Check your actual module voltage ratings and common ground. **Verify the turbidity divider before connecting: a 10k/20k divider yields 3.33V at 5V input, too close to the ESP32 supply limit and above the useful ADC range on many boards.** Ensure ADC inputs stay within your board's safe voltage and calibrated ADC range; if you change the divider, update `DIV_TURB`. Confirm the TDS module output is safe for direct connection. The included firmware retains calibration constants from the supplied sketch, but they must be calibrated against known reference samples. Relative clarity is not NTU. Analog checks cannot reliably detect every disconnected or damaged probe. The firmware now reports invalid readings as null and turns the LED on during detected sensor failure in addition to the original thresholds (intentional fail-safe change). It does not buffer uploads while disconnected.

## API contract

All paths under `/api`. JSON, UTC timestamps. `POST /readings` requires header `X-Device-Key` and accepts `deviceId`, `temperature`, `tds`, `clarity`, `alert`, `temperatureValid`, `tdsValid`, `clarityValid`. A false sensor-validity flag requires a null value. Returns 201 for accepted reading, 400 invalid, 401 unauthorized, 404 unknown device, 429 too frequent, 503 unconfigured. For operator endpoints send `Authorization: Bearer <Supabase access token>` with operator membership:

| Method | Path | Function |
|---|---|---|
| GET | /readings/latest | Most recent packet |
| GET | /readings/history?from=...&to=... | Up to 2,000 latest records in selected UTC range |
| GET | /device/status | Device last-seen and online state |
| GET | /alerts | Latest 500 incidents |
| POST | /alerts/acknowledge | JSON `{ "id": "123" }` |
| GET / PUT | /settings | Read/update the 5 numeric monitoring settings |

Long historical windows are bounded to 2,000 readings and labelled when truncated; CSV exports the loaded range, not a full archive. Narrow the date range to export all records. At the 15-second interval, a 24h window exceeds this cap. Live chart analytics apply to the returned records only. Realtime triggers refreshes and 15-second polling is a fallback. This version supports a single configured device.

## Water assessment and safety

Default good: TDS <400 and clarity >70. Caution: TDS 400–500 or clarity 50–70, with no poor condition. Poor: TDS >500 or clarity <50. Unknown: any sensor invalid, missing or stale (>45 seconds by default). These are configurable project thresholds, not certification or universal drinking-water standards. Temperature is monitored for compensation and validity, not a potability cutoff. Website threshold changes do not update the ESP32's physical threshold settings. Water that passes these checks can still contain pathogens or toxic chemicals. Do not drink untreated/unverified water based on the dashboard.

## Troubleshooting

- Live unavailable: check `.env.local` and restart; verify operator membership and API URL.
- 401 from device: check exact private key and header; don't use the Supabase anon key as the device key.
- 404: confirm configured device ID matches database seed and firmware.
- HTTPS fails: verify Wi-Fi, NTP and trusted root CA. Do not bypass TLS.
- No sensor value: check wiring, pull-up and sensor calibration. Unknown state is expected for invalid readings.
- Realtime missing: check publication and operator RLS. Polling should still retrieve data if API works.
- Slow history: select a shorter date range. Large historical aggregation/export is a future enhancement.

## Project files

`app/` Next.js pages and API; `components/` shared dashboard and live adapter; `lib/` assessment and validation; `public/` custom theme; `supabase/` SQL; `firmware/` ESP32 sketch; `tests/` unit tests; `preview/` tested standalone HTML and screenshots; `scripts/` preview generation and browser check. The UI uses custom CSS/SVG controls, not generated shadcn/ui components; Recharts is used in the Next.js adapter. Motion is handled through CSS transitions; the extra icon/animation dependencies are not required for the current UI.
