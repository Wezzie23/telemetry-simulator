#include "server.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

TelemetryServer::~TelemetryServer() {
    stop();
}

void TelemetryServer::start(uint16_t port) {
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
    log("[server] listening on port " + std::to_string(port));
    accept_thread_ = std::thread(&TelemetryServer::accept_loop, this);
}

void TelemetryServer::stop() {
    if (!running_) return;
    running_ = false;

    // Join accept_thread first — it exits within one select() timeout (100ms)
    if (accept_thread_.joinable())
        accept_thread_.join();

    if (server_fd_ >= 0) {
        close(server_fd_);
        server_fd_ = -1;
    }

    // All devices should have disconnected by the time stop() is called;
    // join any client handler threads that are still finishing up
    std::lock_guard<std::mutex> lock(clients_mutex_);
    for (auto& t : client_threads_)
        if (t.joinable()) t.join();
}

void TelemetryServer::accept_loop() {
    while (running_) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(server_fd_, &readfds);

        // 100ms timeout so we check running_ frequently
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
        log(std::string("[server] accepted connection from ") + ip);

        std::lock_guard<std::mutex> lock(clients_mutex_);
        client_threads_.emplace_back(&TelemetryServer::handle_client, this, client_fd);
    }
}

void TelemetryServer::handle_client(int client_fd) {
    Telemetry t{};
    ssize_t   n;

    while ((n = recv(client_fd, &t, sizeof(t), MSG_WAITALL)) ==
           static_cast<ssize_t>(sizeof(t))) {
        on_telemetry(t);
    }

    close(client_fd);
    log("[server] client disconnected");
}

void TelemetryServer::on_telemetry(const Telemetry& t) {
    std::ostringstream oss;
    oss << "[recv]  device="    << t.device_id
        << "  type="            << device_type_str(t.device_type)
        << "  temp="            << std::fixed << std::setprecision(2)
                                << t.temperature << "°C"
        << "  pressure="        << t.pressure    << "hPa"
        << "  vibration="       << t.vibration   << "m/s²";
    log(oss.str());
}

void TelemetryServer::log(const std::string& msg) {
    std::lock_guard<std::mutex> lock(log_mutex_);
    std::time_t now = std::time(nullptr);
    char buf[9];
    std::strftime(buf, sizeof(buf), "%H:%M:%S", std::localtime(&now));
    std::cout << "[" << buf << "] " << msg << "\n";
}
