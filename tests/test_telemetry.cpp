#include <gtest/gtest.h>
#include "telemetry.h"

#include <cstring>

TEST(TelemetryStruct, PackedSizeIsCorrect) {
    // char[32] + uint32 + uint64 + 3×double = 32+4+8+24 = 68 bytes
    EXPECT_EQ(sizeof(Telemetry), 68u);
}

TEST(TelemetryStruct, DeviceIdNullTerminated) {
    Telemetry t{};
    std::strncpy(t.device_id, "sensor-01", sizeof(t.device_id) - 1);
    EXPECT_STREQ(t.device_id, "sensor-01");
}

TEST(TelemetryStruct, DeviceIdLongNameTruncated) {
    Telemetry t{};
    std::string long_id(40, 'x');
    std::strncpy(t.device_id, long_id.c_str(), sizeof(t.device_id) - 1);
    t.device_id[sizeof(t.device_id) - 1] = '\0';
    EXPECT_EQ(std::strlen(t.device_id), 31u);
}

TEST(TelemetryStruct, SerialiseDeserialiseRoundTrip) {
    Telemetry original{};
    std::strncpy(original.device_id, "test-device", sizeof(original.device_id) - 1);
    original.device_type = DeviceType::DEVICE_SENSOR;
    original.timestamp   = 1'234'567'890ULL;
    original.temperature = 25.5;
    original.pressure    = 1013.25;
    original.vibration   = 1.5;

    // Serialise: copy to raw byte buffer (simulates socket send)
    uint8_t buffer[sizeof(Telemetry)];
    std::memcpy(buffer, &original, sizeof(Telemetry));

    // Deserialise: copy back (simulates socket recv)
    Telemetry copy{};
    std::memcpy(&copy, buffer, sizeof(Telemetry));

    EXPECT_STREQ(copy.device_id, "test-device");
    EXPECT_EQ(copy.device_type, DeviceType::DEVICE_SENSOR);
    EXPECT_EQ(copy.timestamp,   original.timestamp);
    EXPECT_DOUBLE_EQ(copy.temperature, 25.5);
    EXPECT_DOUBLE_EQ(copy.pressure,    1013.25);
    EXPECT_DOUBLE_EQ(copy.vibration,   1.5);
}

TEST(TelemetryStruct, RogueDeviceTypePreserved) {
    Telemetry t{};
    t.device_type = DeviceType::DEVICE_ROGUE;
    uint8_t buf[sizeof(Telemetry)];
    std::memcpy(buf, &t, sizeof(t));
    Telemetry copy{};
    std::memcpy(&copy, buf, sizeof(copy));
    EXPECT_EQ(copy.device_type, DeviceType::DEVICE_ROGUE);
}

TEST(TelemetryStruct, DeviceTypeStrSensor) {
    EXPECT_EQ(device_type_str(DeviceType::DEVICE_SENSOR), "SENSOR");
}

TEST(TelemetryStruct, DeviceTypeStrRogue) {
    EXPECT_EQ(device_type_str(DeviceType::DEVICE_ROGUE), "ROGUE");
}
