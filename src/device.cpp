#include "device.h"
#include "tls.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <iostream>
#include <random>
#include <thread>

Device::Device(std::string device_id, DeviceType type,
               std::string host, uint16_t port, std::string psk)
    : device_id_(std::move(device_id))
    , device_type_(type)
    , host_(std::move(host))
    , port_(port)
    , psk_(std::move(psk)) {}

bool Device::authenticate(SSL* ssl) const {
    // 1. Receive nonce from server (over TLS)
    Nonce nonce{};
    if (!ssl_read_all(ssl, nonce.data(), static_cast<int>(NONCE_SIZE))) {
        std::cerr << "[" << device_id_ << "] auth: failed to receive nonce\n";
        return false;
    }

    // 2. Send device_id + HMAC-SHA256(nonce || device_id, psk)
    AuthResponse resp{};
    std::strncpy(resp.device_id, device_id_.c_str(), sizeof(resp.device_id) - 1);
    auto hmac = compute_hmac(nonce, device_id_, psk_);
    std::memcpy(resp.hmac, hmac.data(), HMAC_SIZE);

    if (!ssl_write_all(ssl, &resp, static_cast<int>(sizeof(resp)))) {
        std::cerr << "[" << device_id_ << "] auth: failed to send response\n";
        return false;
    }

    // 3. Read accept/reject byte
    uint8_t result = AUTH_REJECT;
    if (!ssl_read_all(ssl, &result, 1)) {
        std::cerr << "[" << device_id_ << "] auth: no result received\n";
        return false;
    }

    if (result != AUTH_ACCEPT) {
        std::cerr << "[" << device_id_ << "] auth: REJECTED by server\n";
        return false;
    }

    std::cout << "[" << device_id_ << "] auth: accepted\n";
    return true;
}

void Device::run(int num_readings, int interval_ms) {
    // ── TCP connect ───────────────────────────────────────────────────────────
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { std::cerr << "[" << device_id_ << "] socket() failed\n"; return; }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port_);
    if (inet_pton(AF_INET, host_.c_str(), &addr.sin_addr) <= 0) {
        std::cerr << "[" << device_id_ << "] invalid host address\n";
        close(fd); return;
    }
    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "[" << device_id_ << "] connect() failed\n";
        close(fd); return;
    }

    // ── TLS handshake ─────────────────────────────────────────────────────────
    SSL_CTX* ctx = create_client_ctx();
    SslHandle ssl(SSL_new(ctx));
    SSL_set_fd(ssl.get(), fd);

    if (SSL_connect(ssl.get()) <= 0) {
        std::cerr << "[" << device_id_ << "] TLS handshake failed\n";
        SSL_CTX_free(ctx);
        close(fd); return;
    }

    // ── Auth challenge-response (over TLS) ────────────────────────────────────
    if (!authenticate(ssl.get())) {
        SSL_CTX_free(ctx);
        close(fd); return;
    }

    std::cout << "[" << device_id_ << "] connected — sending "
              << num_readings << " readings\n";

    // ── Telemetry loop (over TLS) ─────────────────────────────────────────────
    for (int i = 0; i < num_readings; ++i) {
        Telemetry t = generate_reading();
        if (!ssl_write_all(ssl.get(), &t, static_cast<int>(sizeof(t)))) {
            std::cerr << "[" << device_id_ << "] send failed at reading " << i << "\n";
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
    }

    // SslHandle destructor calls SSL_shutdown + SSL_free
    SSL_CTX_free(ctx);
    close(fd);
    std::cout << "[" << device_id_ << "] done — disconnected\n";
}

Telemetry Device::generate_reading() const {
    static thread_local std::mt19937 rng{std::random_device{}()};
    std::normal_distribution<double> temp_dist(25.0,    2.0);
    std::normal_distribution<double> pres_dist(1013.25, 5.0);
    std::normal_distribution<double> vib_dist(1.5,      0.5);

    Telemetry t{};
    std::strncpy(t.device_id, device_id_.c_str(), sizeof(t.device_id) - 1);
    t.device_type = device_type_;
    t.timestamp   = now_epoch();
    t.temperature = temp_dist(rng);
    t.pressure    = std::max(0.0, pres_dist(rng));
    t.vibration   = std::max(0.0, vib_dist(rng));
    return t;
}
