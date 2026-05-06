#pragma once

#include <cstdint>
#include <cstring>
#include <ctime>
#include <string>

enum class DeviceType : uint32_t {
    DEVICE_SENSOR = 0,
    DEVICE_ROGUE  = 1,
};

// Packed so the struct can be sent as raw bytes over a socket without padding holes
#pragma pack(push, 1)
struct Telemetry {
    char       device_id[32];  // null-terminated identifier
    DeviceType device_type;
    uint64_t   timestamp;      // Unix epoch seconds
    double     temperature;    // Celsius
    double     pressure;       // hPa
    double     vibration;      // m/s²
};
#pragma pack(pop)

inline std::string device_type_str(DeviceType t) {
    return t == DeviceType::DEVICE_SENSOR ? "SENSOR" : "ROGUE";
}

inline uint64_t now_epoch() {
    return static_cast<uint64_t>(std::time(nullptr));
}
