#pragma once

#include "telemetry.h"

#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

// Welford's online algorithm for numerically stable mean/variance
struct WelfordStats {
    int    n{0};
    double mean{0.0};
    double M2{0.0};

    void   update(double x);
    double variance() const;
    double stddev()   const;

    // Returns deviation in units of sigma; 0 if not enough samples
    double deviation(double x) const;
};

struct AnomalyEvent {
    std::string device_id;
    std::string device_type;
    uint64_t    timestamp;
    std::string field;       // "temperature" | "pressure" | "vibration"
    double      value;
    double      mean;
    double      stddev;
    double      deviations;  // sigma away from mean (0 for physical violations)
    std::string reason;      // "physical_bounds" | "statistical"
};

class AnomalyDetector {
public:
    static constexpr int    MIN_SAMPLES     = 5;
    static constexpr double SIGMA_THRESHOLD = 3.0;

    // Physical sanity limits — rogue values always exceed these
    static constexpr double TEMP_MIN  = -50.0;
    static constexpr double TEMP_MAX  = 200.0;   // °C
    static constexpr double PRES_MIN  =   0.0;
    static constexpr double PRES_MAX  = 2000.0;  // hPa
    static constexpr double VIB_MIN   =   0.0;
    static constexpr double VIB_MAX   =  50.0;   // m/s²

    // Returns any anomaly events for this reading; updates baseline with clean values
    std::vector<AnomalyEvent> process(const Telemetry& t);

    // Thread-safe snapshot for Phase 7 web dashboard
    std::vector<AnomalyEvent> recent_anomalies(size_t max = 100) const;

private:
    struct DeviceBaseline {
        WelfordStats temp;
        WelfordStats pressure;
        WelfordStats vibration;
    };

    std::unordered_map<std::string, DeviceBaseline> baselines_;
    std::deque<AnomalyEvent>                        anomaly_log_;
    mutable std::mutex                              mutex_;
};
