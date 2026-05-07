# Device Telemetry Simulator

[![CI](https://github.com/Wezzie23/telemetry-simulator/actions/workflows/ci.yml/badge.svg)](https://github.com/Wezzie23/telemetry-simulator/actions/workflows/ci.yml)

A multi-threaded C++17 IoT telemetry simulator with TLS encryption, HMAC-SHA256 device authentication, server-side anomaly detection, and a live web dashboard.

## Requirements

| Dependency | Ubuntu package |
|---|---|
| C++17 compiler | `build-essential` |
| CMake ≥ 3.16 | `cmake` |
| OpenSSL | `libssl-dev` |
| Google Test | `libgtest-dev` |

```bash
sudo apt install build-essential cmake libssl-dev libgtest-dev
```

## Build

```bash
git clone <repo-url>
cd telemetry-simulator
mkdir build && cd build
cmake ..
make
```

## TLS Certificate Setup (required before running)

The server requires a self-signed certificate. Run these commands **once** from the project root:

```bash
mkdir -p certs

openssl req -x509 -newkey rsa:4096 \
  -keyout certs/server.key \
  -out    certs/server.crt \
  -days   365 -nodes \
  -subj   "/CN=telemetry-server/O=TelemetrySimulator"
```

This generates:
- `certs/server.crt` — self-signed X.509 certificate (PEM)
- `certs/server.key` — RSA-4096 private key (PEM, unencrypted)

Both files are gitignored and must be regenerated on each machine.

## Run

```bash
# From the project root:
./build/telemetry_simulator

# Or from inside build/:
cd build && ./telemetry_simulator
```

The binary automatically searches for `certs/` in the current directory and one level up, so it works from both locations.

## Run Tests

```bash
cd build && ctest
```

## Architecture

```
Devices (threads)                Server (thread pool)
─────────────────                ────────────────────
sensor-01  ──┐                   ┌── accept_loop (select, 100ms)
sensor-02  ──┤  TCP + TLS        │
sensor-03  ──┼─────────────────► ├── handle_client × N
rogue-01   ──┤  Auth → Telemetry │     TLS handshake
impostor   ──┘  (rejected)       │     HMAC auth
                                 │     AnomalyDetector
                                 │     HTTP dashboard (port 8080)
```

### Per-connection protocol

```
Server → Device : [32-byte random nonce]
Device → Server : [32-byte device_id] [32-byte HMAC-SHA256(nonce ∥ device_id, psk)]
Server → Device : [0x01 ACCEPT | 0x00 REJECT]
      ── telemetry stream begins ──
Device → Server : [Telemetry struct, repeated]
```

### Anomaly detection

Each device has a rolling per-metric baseline (Welford's online algorithm).
A reading is flagged if:
1. **Physical bounds exceeded** — temperature outside [−50, 200] °C, negative pressure, vibration > 50 m/s²
2. **Statistical deviation** — more than 3σ from the rolling mean (requires ≥ 5 samples)

## CI

The workflow (`.github/workflows/ci.yml`) runs on every push and pull request to `main`. It installs `build-essential cmake libssl-dev libgtest-dev`, builds with CMake, and runs all 33 Google Tests via `ctest`.
