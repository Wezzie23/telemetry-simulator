#include "dashboard.h"
#include "httplib.h"

#include <chrono>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <thread>

// ── Embedded HTML dashboard ───────────────────────────────────────────────────

static const char* DASHBOARD_HTML = R"html(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Telemetry Dashboard</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body { font-family: 'Courier New', monospace; background: #0d1117; color: #c9d1d9; padding: 24px; }
    header { display: flex; align-items: baseline; gap: 16px; margin-bottom: 24px;
             border-bottom: 1px solid #21262d; padding-bottom: 12px; }
    h1 { color: #58a6ff; font-size: 1.4rem; }
    #anomaly-badge { background: #da3633; color: #fff; border-radius: 12px;
                     padding: 2px 10px; font-size: 0.8rem; }
    #status-line { color: #8b949e; font-size: 0.78rem; }
    .cards { display: flex; flex-wrap: wrap; gap: 16px; }
    .card { border: 2px solid #21262d; border-radius: 10px; padding: 18px;
            min-width: 240px; background: #161b22; transition: border-color 0.3s; }
    .card.normal  { border-color: #238636; }
    .card.anomaly { border-color: #da3633; animation: pulse 1.2s ease-in-out infinite; }
    @keyframes pulse {
      0%,100% { box-shadow: 0 0 0 0 rgba(218,54,51,0); }
      50%      { box-shadow: 0 0 0 6px rgba(218,54,51,0.3); }
    }
    .card-header { display: flex; justify-content: space-between; margin-bottom: 12px; }
    .device-id   { font-size: 1rem; font-weight: bold; color: #e6edf3; }
    .device-type { font-size: 0.75rem; color: #8b949e; }
    .metrics     { display: grid; gap: 6px; }
    .metric      { display: flex; justify-content: space-between; font-size: 0.88rem; }
    .metric-label { color: #8b949e; }
    .metric-value { color: #e6edf3; font-weight: bold; }
    .status-bar  { margin-top: 12px; padding-top: 10px;
                   border-top: 1px solid #21262d; font-size: 0.82rem; font-weight: bold; }
    .status-bar.normal  { color: #3fb950; }
    .status-bar.anomaly { color: #f85149; }
  </style>
</head>
<body>
  <header>
    <h1>&#x1F4E1; Telemetry Dashboard</h1>
    <span id="anomaly-badge">0 anomalies</span>
    <span id="status-line">connecting...</span>
  </header>
  <div class="cards" id="cards"></div>

  <script>
    const src = new EventSource('/events');

    src.onopen = () => {
      document.getElementById('status-line').textContent = 'live — updates every 2s';
    };

    src.onmessage = (e) => {
      const data = JSON.parse(e.data);
      const n = data.anomaly_count;
      document.getElementById('anomaly-badge').textContent =
        n + ' anomal' + (n === 1 ? 'y' : 'ies');

      data.devices.forEach(d => {
        let card = document.getElementById('card-' + d.id);
        if (!card) {
          card = document.createElement('div');
          card.id = 'card-' + d.id;
          document.getElementById('cards').appendChild(card);
        }
        card.className = 'card ' + d.status;
        card.innerHTML =
          '<div class="card-header">' +
            '<span class="device-id">'   + d.id   + '</span>' +
            '<span class="device-type">' + d.type + '</span>' +
          '</div>' +
          '<div class="metrics">' +
            metric('Temperature', d.temperature.toFixed(2) + ' \xb0C') +
            metric('Pressure',    d.pressure.toFixed(2)    + ' hPa')   +
            metric('Vibration',   d.vibration.toFixed(3)   + ' m/s\xb2') +
          '</div>' +
          '<div class="status-bar ' + d.status + '">' +
            (d.status === 'anomaly' ? '⚠️ ANOMALY DETECTED' : '✓ Normal') +
          '</div>';
      });
    };

    src.onerror = () => {
      document.getElementById('status-line').textContent =
        'connection lost — retrying...';
    };

    function metric(label, value) {
      return '<div class="metric">' +
        '<span class="metric-label">' + label + '</span>' +
        '<span class="metric-value">' + value + '</span>' +
        '</div>';
    }
  </script>
</body>
</html>
)html";

// ── Dashboard ─────────────────────────────────────────────────────────────────

Dashboard::Dashboard()  = default;
Dashboard::~Dashboard() { stop(); }

void Dashboard::start(uint16_t port) {
    http_ = std::make_unique<httplib::Server>();

    // GET / — serve the HTML dashboard
    http_->Get("/", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(DASHBOARD_HTML, "text/html");
    });

    // GET /events — Server-Sent Events stream, one JSON push every 2 seconds
    http_->Get("/events", [this](const httplib::Request&,
                                  httplib::Response& res) {
        res.set_header("Cache-Control",   "no-cache");
        res.set_header("X-Accel-Buffering", "no");
        res.set_chunked_content_provider(
            "text/event-stream",
            [this](size_t /*offset*/, httplib::DataSink& sink) {
                std::string payload = "data: " + make_events_json() + "\n\n";
                if (!sink.write(payload.data(), payload.size())) return false;
                std::this_thread::sleep_for(std::chrono::seconds(2));
                return sink.is_writable();
            }
        );
    });

    // GET /anomalies — JSON array of recent anomaly events
    http_->Get("/anomalies", [this](const httplib::Request&,
                                     httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_content(make_anomalies_json(), "application/json");
    });

    running_ = true;
    http_thread_ = std::thread([this, port]() {
        if (!http_->listen("0.0.0.0", static_cast<int>(port))) {
            std::cerr << "[dashboard] failed to listen on port "
                      << port << "\n";
        }
    });

    std::cout << "[dashboard] HTTP server on http://localhost:" << port << "\n";
}

void Dashboard::stop() {
    if (!running_) return;
    running_ = false;
    if (http_) http_->stop();
    if (http_thread_.joinable()) http_thread_.join();
}

void Dashboard::update(const Telemetry& t,
                        const std::vector<AnomalyEvent>& events) {
    std::lock_guard<std::mutex> lock(mutex_);

    std::string id(t.device_id, strnlen(t.device_id, sizeof(t.device_id)));
    auto& state     = states_[id];
    state.latest    = t;
    state.in_anomaly = !events.empty();

    for (const auto& ev : events) {
        anomaly_log_.push_back(ev);
        if (anomaly_log_.size() > 200) anomaly_log_.pop_front();
        ++total_anomalies_;
    }
}

// ── JSON builders ─────────────────────────────────────────────────────────────

std::string Dashboard::make_events_json() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << "{\"devices\":[";

    bool first = true;
    for (const auto& [id, state] : states_) {
        if (!first) oss << ',';
        first = false;
        const Telemetry& t = state.latest;
        oss << '{'
            << "\"id\":\""          << id                          << "\","
            << "\"type\":\""        << device_type_str(t.device_type) << "\","
            << "\"temperature\":"   << t.temperature               << ','
            << "\"pressure\":"      << t.pressure                  << ','
            << "\"vibration\":"     << t.vibration                 << ','
            << "\"status\":\""      << (state.in_anomaly ? "anomaly" : "normal") << "\","
            << "\"timestamp\":"     << t.timestamp
            << '}';
    }

    oss << "],\"anomaly_count\":" << total_anomalies_ << '}';
    return oss.str();
}

std::string Dashboard::make_anomalies_json() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << '[';

    bool first = true;
    for (const auto& ev : anomaly_log_) {
        if (!first) oss << ',';
        first = false;
        oss << '{'
            << "\"device_id\":\""   << ev.device_id   << "\","
            << "\"device_type\":\"" << ev.device_type << "\","
            << "\"field\":\""       << ev.field        << "\","
            << "\"value\":"         << ev.value        << ','
            << "\"reason\":\""      << ev.reason       << "\","
            << "\"timestamp\":"     << ev.timestamp
            << '}';
    }

    oss << ']';
    return oss.str();
}
