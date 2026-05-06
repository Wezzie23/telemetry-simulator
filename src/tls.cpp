#include "tls.h"

#include <openssl/err.h>
#include <openssl/ssl.h>

#include <stdexcept>
#include <string>

static std::string ssl_error_string() {
    unsigned long err = ERR_get_error();
    char buf[256];
    ERR_error_string_n(err, buf, sizeof(buf));
    return std::string(buf);
}

SSL_CTX* create_server_ctx(const std::string& cert_file,
                            const std::string& key_file) {
    SSL_CTX* ctx = SSL_CTX_new(TLS_server_method());
    if (!ctx)
        throw std::runtime_error("create_server_ctx: SSL_CTX_new failed — "
                                 + ssl_error_string());

    SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);

    if (SSL_CTX_use_certificate_file(ctx, cert_file.c_str(), SSL_FILETYPE_PEM) <= 0)
        throw std::runtime_error("create_server_ctx: cannot load cert '" + cert_file
                                 + "' — " + ssl_error_string());

    if (SSL_CTX_use_PrivateKey_file(ctx, key_file.c_str(), SSL_FILETYPE_PEM) <= 0)
        throw std::runtime_error("create_server_ctx: cannot load key '" + key_file
                                 + "' — " + ssl_error_string());

    return ctx;
}

SSL_CTX* create_client_ctx() {
    SSL_CTX* ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx)
        throw std::runtime_error("create_client_ctx: SSL_CTX_new failed — "
                                 + ssl_error_string());

    SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);
    // Self-signed server cert — devices skip verification
    SSL_CTX_set_verify(ctx, SSL_VERIFY_NONE, nullptr);

    return ctx;
}

bool ssl_read_all(SSL* ssl, void* buf, int len) {
    int remaining = len;
    auto* ptr = static_cast<char*>(buf);
    while (remaining > 0) {
        int n = SSL_read(ssl, ptr, remaining);
        if (n <= 0) return false;
        ptr       += n;
        remaining -= n;
    }
    return true;
}

bool ssl_write_all(SSL* ssl, const void* buf, int len) {
    int remaining = len;
    const auto* ptr = static_cast<const char*>(buf);
    while (remaining > 0) {
        int n = SSL_write(ssl, ptr, remaining);
        if (n <= 0) return false;
        ptr       += n;
        remaining -= n;
    }
    return true;
}
