#include <gtest/gtest.h>
#include "anomaly_detector.h"

#include <cmath>
#include <cstring>

// ── Helpers ───────────────────────────────────────────────────────────────────

static Telemetry make_telemetry(const char* id, DeviceType type,
                                double temp, double pressure, double vibration) {
    Telemetry t{};
    std::strncpy(t.device_id, id, sizeof(t.device_id) - 1);
    t.device_type = type;
    t.timestamp   = 1000;
    t.temperature = temp;
    t.pressure    = pressure;
    t.vibration   = vibration;
    return t;
}

static Telemetry make_normal(const char* id = "sensor",
                              double temp = 25.0,
                              double pres = 1013.0,
                              double vib  = 1.5) {
    return make_telemetry(id, DeviceType::DEVICE_SENSOR, temp, pres, vib);
}

static Telemetry make_rogue(const char* id = "rogue") {
    // All three fields violate physical bounds
    return make_telemetry(id, DeviceType::DEVICE_ROGUE, 600.0, -300.0, 150.0);
}

// ── WelfordStats unit tests ───────────────────────────────────────────────────

TEST(WelfordStats, SingleUpdateSetsMean) {
    WelfordStats s;
    s.update(10.0);
    EXPECT_DOUBLE_EQ(s.mean, 10.0);
    EXPECT_EQ(s.n, 1);
}

TEST(WelfordStats, MeanOfSymmetricSet) {
    WelfordStats s;
    for (double v : {2.0, 4.0, 6.0, 8.0, 10.0}) s.update(v);
    EXPECT_DOUBLE_EQ(s.mean, 6.0);
}

TEST(WelfordStats, SampleVarianceKnownSet) {
    // {2,4,4,4,5,5,7,9}: mean=5, sample variance=32/7≈4.5714
    WelfordStats s;
    for (double v : {2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0}) s.update(v);
    EXPECT_NEAR(s.mean,     5.0,      1e-9);
    EXPECT_NEAR(s.variance(), 32.0/7.0, 1e-6);
}

TEST(WelfordStats, StddevIsSquareRootOfVariance) {
    WelfordStats s;
    for (double v : {2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0}) s.update(v);
    EXPECT_NEAR(s.stddev(), std::sqrt(s.variance()), 1e-12);
}

TEST(WelfordStats, DeviationReturnsZeroBelowMinSamples) {
    WelfordStats s;
    for (int i = 0; i < AnomalyDetector::MIN_SAMPLES - 1; ++i)
        s.update(25.0);
    // Even an extreme value should return 0 — not enough data yet
    EXPECT_DOUBLE_EQ(s.deviation(9999.0), 0.0);
}

TEST(WelfordStats, DeviationZeroForConstantSignal) {
    WelfordStats s;
    for (int i = 0; i < 10; ++i) s.update(25.0);
    // stddev ≈ 0 → deviation function returns 0 to avoid division by near-zero
    EXPECT_DOUBLE_EQ(s.deviation(25.0), 0.0);
}

TEST(WelfordStats, DeviationDetectsOutlier) {
    WelfordStats s;
    // Tight baseline: alternating 24.9 / 25.1, mean=25.0, stddev≈0.1
    for (int i = 0; i < 10; ++i) s.update(i % 2 == 0 ? 24.9 : 25.1);
    // 35.0 is ~(35-25)/0.1 ≈ 97 sigma away
    EXPECT_GT(s.deviation(35.0), AnomalyDetector::SIGMA_THRESHOLD);
}

// ── AnomalyDetector integration tests ────────────────────────────────────────

TEST(AnomalyDetector, NoFlagBeforeMinSamples) {
    AnomalyDetector det;
    for (int i = 0; i < AnomalyDetector::MIN_SAMPLES - 1; ++i) {
        auto events = det.process(make_normal());
        EXPECT_TRUE(events.empty()) << "Unexpected flag at sample " << i;
    }
}

TEST(AnomalyDetector, NormalReadingNotFlagged) {
    AnomalyDetector det;
    // Build a stable baseline
    for (int i = 0; i < 20; ++i)
        det.process(make_normal("s", 25.0 + (i % 2 ? 0.1 : -0.1), 1013.0, 1.5));
    // A reading well within 3 sigma should produce no events
    auto events = det.process(make_normal("s", 25.05, 1013.0, 1.5));
    EXPECT_TRUE(events.empty());
}

TEST(AnomalyDetector, StatisticalAnomalyTriggered) {
    AnomalyDetector det;
    // Tight baseline: temp oscillates ±0.1 around 25.0
    for (int i = 0; i < 20; ++i)
        det.process(make_normal("s", i % 2 == 0 ? 24.9 : 25.1, 1013.0, 1.5));
    // 35°C is ~97 sigma away — must be flagged as statistical
    auto events = det.process(make_normal("s", 35.0, 1013.0, 1.5));
    bool flagged = false;
    for (const auto& ev : events)
        if (ev.field == "temperature" && ev.reason == "statistical") flagged = true;
    EXPECT_TRUE(flagged);
}

TEST(AnomalyDetector, PhysicalBoundsAlwaysFlagged) {
    AnomalyDetector det;
    // Even without a baseline, physically impossible values must be flagged
    auto events = det.process(make_normal("s", 250.0, 1013.0, 1.5)); // temp > 200°C
    bool flagged = false;
    for (const auto& ev : events)
        if (ev.field == "temperature" && ev.reason == "physical_bounds") flagged = true;
    EXPECT_TRUE(flagged);
}

TEST(AnomalyDetector, RogueReadingFlagsAllThreeFields) {
    AnomalyDetector det;
    auto events = det.process(make_rogue());
    // temp=600>200, pressure=-300<0, vibration=150>50 — all three physical violations
    ASSERT_EQ(events.size(), 3u);
    for (const auto& ev : events) {
        EXPECT_EQ(ev.device_id, "rogue");
        EXPECT_EQ(ev.reason,    "physical_bounds");
    }
}

TEST(AnomalyDetector, RogueDeviceConsistentlyFlagged) {
    AnomalyDetector det;
    // Physical bounds never update the baseline, so every rogue reading
    // must be flagged regardless of how many have been processed before
    for (int i = 0; i < 30; ++i) {
        auto events = det.process(make_rogue());
        EXPECT_EQ(events.size(), 3u) << "Rogue not fully flagged at reading " << i;
        for (const auto& ev : events)
            EXPECT_EQ(ev.reason, "physical_bounds");
    }
}

TEST(AnomalyDetector, BaselineIsolatedPerDevice) {
    AnomalyDetector det;
    // Build baseline only for "sensor-A"
    for (int i = 0; i < 20; ++i)
        det.process(make_normal("sensor-A", 25.0, 1013.0, 1.5));
    // "sensor-B" has no baseline yet — a reading below MIN_SAMPLES should not fire statistically
    auto events = det.process(make_normal("sensor-B", 25.0, 1013.0, 1.5));
    EXPECT_TRUE(events.empty());
}

TEST(AnomalyDetector, RecentAnomaliesRespectsCap) {
    AnomalyDetector det;
    // 10 rogue readings × 3 fields = 30 anomaly events stored
    for (int i = 0; i < 10; ++i) det.process(make_rogue());
    auto recent = det.recent_anomalies(5);
    EXPECT_LE(recent.size(), 5u);
}
