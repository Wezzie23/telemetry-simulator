#include "anomaly_detector.h"

#include <algorithm>
#include <cmath>

// ── WelfordStats ─────────────────────────────────────────────────────────────

void WelfordStats::update(double x) {
    ++n;
    double delta = x - mean;
    mean        += delta / n;
    M2          += delta * (x - mean);  // delta2 = x - new mean
}

double WelfordStats::variance() const {
    return n > 1 ? M2 / (n - 1) : 0.0;
}

double WelfordStats::stddev() const {
    return std::sqrt(variance());
}

double WelfordStats::deviation(double x) const {
    if (n < AnomalyDetector::MIN_SAMPLES) return 0.0;
    double sd = stddev();
    if (sd < 1e-9) return 0.0;  // constant signal — no deviation possible
    return std::abs(x - mean) / sd;
}

// ── AnomalyDetector ───────────────────────────────────────────────────────────

std::vector<AnomalyEvent> AnomalyDetector::process(const Telemetry& t) {
    std::lock_guard<std::mutex> lock(mutex_);

    const std::string id(t.device_id);
    auto& bl = baselines_[id];
    std::vector<AnomalyEvent> events;

    // Check one metric. Returns true if anomalous; only updates baseline when clean.
    auto check = [&](WelfordStats&      stats,
                     const std::string& field,
                     double             value,
                     double             phys_min,
                     double             phys_max) {
        AnomalyEvent ev;
        ev.device_id   = id;
        ev.device_type = device_type_str(t.device_type);
        ev.timestamp   = t.timestamp;
        ev.field       = field;
        ev.value       = value;

        // 1. Physical bounds — always flags impossible values, never updates baseline
        if (value < phys_min || value > phys_max) {
            ev.mean       = stats.mean;
            ev.stddev     = stats.stddev();
            ev.deviations = 0.0;
            ev.reason     = "physical_bounds";
            events.push_back(ev);
            return;  // do not pollute baseline with impossible value
        }

        // 2. Statistical 3-sigma check (only once MIN_SAMPLES are collected)
        double dev = stats.deviation(value);
        if (dev > SIGMA_THRESHOLD) {
            ev.mean       = stats.mean;
            ev.stddev     = stats.stddev();
            ev.deviations = dev;
            ev.reason     = "statistical";
            events.push_back(ev);
            // Still update — this reading is physically plausible, just unusual
        }

        stats.update(value);
    };

    check(bl.temp,      "temperature", t.temperature, TEMP_MIN, TEMP_MAX);
    check(bl.pressure,  "pressure",    t.pressure,    PRES_MIN, PRES_MAX);
    check(bl.vibration, "vibration",   t.vibration,   VIB_MIN,  VIB_MAX);

    for (auto& ev : events) {
        anomaly_log_.push_back(ev);
        if (anomaly_log_.size() > 1000)
            anomaly_log_.pop_front();
    }

    return events;
}

std::vector<AnomalyEvent> AnomalyDetector::recent_anomalies(size_t max) const {
    std::lock_guard<std::mutex> lock(mutex_);
    size_t start = anomaly_log_.size() > max ? anomaly_log_.size() - max : 0;
    return {anomaly_log_.begin() + static_cast<long>(start), anomaly_log_.end()};
}
