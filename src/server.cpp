#include "server.h"
#include "auth.h"
#include "tls.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

TelemetryServer::~TelemetryServer() {
    stop();
}

void TelemetryServer::start(uint16_t port,
                             const std::string& cert_file,
                             const std::string& key_file) {
    ssl_ctx_ = create_server_ctx(cert_file, key_file);

    server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ < 0)
        throw std::runtime_error("socket() failed");

    int opt = 1;
    setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(port);

    if (bind(server_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
        throw std::runtime_error("bind() failed on port " + std::to_string(port));

    if (listen(server_fd_, 16) < 0)
        throw std::runtime_error("listen() failed");

    running_ = true;
    log("[server] TLS server listening on port " + std::to_string(port));
    accept_thread_ = std::thread(&TelemetryServer::accept_loop, this);

    dashboard_.start(8080);
}

void TelemetryServer::stop() {
    if (!running_) return;
    running_ = false;

    if (accept_thread_.joinable())
        accept_thread_.join();

    if (server_fd_ >= 0) {
        close(server_fd_);
        server_fd_ = -1;
    }

    if (ssl_ctx_) {
        SSL_CTX_free(ssl_ctx_);
        ssl_ctx_ = nullptr;
    }

    dashboard_.stop();

    std::lock_guard<std::mutex> lock(clients_mutex_);
    for (auto& t : client_threads_)
        if (t.joinable()) t.join();
}

void TelemetryServer::accept_loop() {
    while (running_) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(server_fd_, &readfds);

        timeval tv{0, 100'000};
        int ret = select(server_fd_ + 1, &readfds, nullptr, nullptr, &tv);
        if (ret <= 0) continue;

        sockaddr_in client_addr{};
        socklen_t   len = sizeof(client_addr);
        int client_fd = accept(server_fd_,
                               reinterpret_cast<sockaddr*>(&client_addr),
                               &len);
        if (client_fd < 0) continue;

        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, ip, sizeof(ip));
        log(std::string("[server] connection from ") + ip);

        std::lock_guard<std::mutex> lock(clients_mutex_);
        client_threads_.emplace_back(&TelemetryServer::handle_client, this, client_fd);
    }
}

void TelemetryServer::handle_client(int client_fd) {
    // ── TLS handshake ─────────────────────────────────────────────────────────
    SslHandle ssl(SSL_new(ssl_ctx_));
    SSL_set_fd(ssl.get(), client_fd);

    if (SSL_accept(ssl.get()) <= 0) {
        log("[tls] handshake failed");
        close(client_fd);
        return;
    }

    // ── Auth handshake (over TLS) ─────────────────────────────────────────────
    Nonce nonce = generate_nonce();
    if (!ssl_write_all(ssl.get(), nonce.data(), static_cast<int>(NONCE_SIZE))) {
        close(client_fd); return;
    }

    AuthResponse resp{};
    if (!ssl_read_all(ssl.get(), &resp, static_cast<int>(sizeof(resp)))) {
        close(client_fd); return;
    }

    std::string device_id(resp.device_id,
                          strnlen(resp.device_id, sizeof(resp.device_id)));
    HmacHash received;
    std::memcpy(received.data(), resp.hmac, HMAC_SIZE);

    bool ok = verify_hmac(received, nonce, device_id);
    uint8_t result = ok ? AUTH_ACCEPT : AUTH_REJECT;
    ssl_write_all(ssl.get(), &result, 1);

    if (!ok) {
        log("[auth] REJECTED  device=" + device_id);
        close(client_fd); return;
    }
    log("[auth] ACCEPTED  device=" + device_id);

    // ── Telemetry loop (over TLS) ─────────────────────────────────────────────
    Telemetry t{};
    while (ssl_read_all(ssl.get(), &t, static_cast<int>(sizeof(t)))) {
        on_telemetry(t);
    }

    // SslHandle destructor calls SSL_shutdown + SSL_free
    close(client_fd);
    log("[server] disconnected  device=" + device_id);
}

void TelemetryServer::on_telemetry(const Telemetry& t) {
    {
        std::ostringstream oss;
        oss << "[recv]  device="  << t.device_id
            << "  type="          << device_type_str(t.device_type)
            << "  temp="          << std::fixed << std::setprecision(2)
                                  << t.temperature << "°C"
            << "  pressure="      << t.pressure    << "hPa"
            << "  vibration="     << t.vibration   << "m/s²";
        log(oss.str());
    }

    auto events = detector_.process(t);
    for (const auto& ev : events)
        log_anomaly(ev);
    dashboard_.update(t, events);
}

void TelemetryServer::log_anomaly(const AnomalyEvent& ev) {
    std::ostringstream oss;
    oss << "[ANOMALY] device=" << ev.device_id
        << "  field="          << ev.field
        << "  value="          << std::fixed << std::setprecision(2) << ev.value
        << "  reason="         << ev.reason;

    if (ev.reason == "statistical") {
        oss << "  mean="   << ev.mean
            << "  stddev=" << ev.stddev
            << "  sigma="  << std::setprecision(1) << ev.deviations << "σ";
    }
    log(oss.str());
}

void TelemetryServer::log(const std::string& msg) {
    std::lock_guard<std::mutex> lock(log_mutex_);
    std::time_t now = std::time(nullptr);
    char buf[9];
    std::strftime(buf, sizeof(buf), "%H:%M:%S", std::localtime(&now));
    std::cout << "[" << buf << "] " << msg << "\n";
}
