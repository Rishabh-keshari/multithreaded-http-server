
#include "http.hpp"
#include "thread_pool.hpp"
#include <arpa/inet.h>
#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

namespace {

volatile std::sig_atomic_t server_running = 1;

void handle_signal(int) {
    server_running = 0;
}

bool send_all(int fd, const std::string& data) {

    std::size_t sent = 0;

    while (sent < data.size()) {

        ssize_t result = send(
            fd,
            data.data() + sent,
            data.size() - sent,
            MSG_NOSIGNAL
        );

        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }

            return false;
        }

        if (result == 0) {
            return false;
        }

        sent += static_cast<std::size_t>(result);
    }

    return true;
}

std::string status_reason(int status) {

    switch (status) {
        case 400: return "Bad Request";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 413: return "Payload Too Large";
        case 431: return "Request Header Fields Too Large";
        case 501: return "Not Implemented";
        case 503: return "Service Unavailable";
        default:  return "Internal Server Error";
    }
}

void handle_client(
    int client_fd,
    ThreadPool& pool,
    std::atomic<std::size_t>& total_requests
) {

    timeval timeout{};
    timeout.tv_sec = 5;
    timeout.tv_usec = 0;

    setsockopt(
        client_fd,
        SOL_SOCKET,
        SO_RCVTIMEO,
        &timeout,
        sizeof(timeout)
    );

    HttpRequest request;
    int error_status = 400;
    std::string error_message;

    if (!read_http_request(
        client_fd,
        request,
        error_status,
        error_message
    )) {

        send_all(
            client_fd,
            make_response(
                error_status,
                status_reason(error_status),
                error_message + "\n"
            )
        );

        close(client_fd);
        return;
    }

    total_requests.fetch_add(1);

    std::string response;

    std::cout << "[REQUEST] "
              << request.method << " "
              << request.path << '\n';

    // GET endpoints
    if (request.method == "GET") {

        if (request.path == "/") {

            const std::string body =
                "<!DOCTYPE html>"
                "<html>"
                "<head><title>C++ HTTP Server</title></head>"
                "<body>"
                "<h1>Multithreaded HTTP Server</h1>"
                "<p>Running successfully using C++ and Linux sockets.</p>"
                "</body>"
                "</html>";

            response = make_response(
                200, "OK", body, "text/html; charset=utf-8"
            );
        }

        else if (request.path == "/health") {

            response = make_response(
                200,
                "OK",
                "{\"status\":\"ok\"}",
                "application/json"
            );
        }

        else if (request.path == "/stats") {

            const std::string body =
                "{\"total_requests\":" +
                std::to_string(total_requests.load()) +
                ",\"active_workers\":" +
                std::to_string(pool.active_workers()) +
                ",\"queued_tasks\":" +
                std::to_string(pool.queue_size()) +
                "}";

            response = make_response(
                200, "OK", body, "application/json"
            );
        }

        else {

            response = make_response(
                404, "Not Found", "Route not found.\n"
            );
        }
    }

    // POST endpoint
    else if (request.method == "POST") {

        if (request.path == "/echo") {

            response = make_response(
                200,
                "OK",
                request.body,
                "text/plain; charset=utf-8"
            );
        }

        else {

            response = make_response(
                404, "Not Found", "Route not found.\n"
            );
        }
    }

    else {

        response = make_response(
            405,
            "Method Not Allowed",
            "Only GET and POST are supported.\n"
        );
    }

    if (!send_all(client_fd, response)) {
        std::cerr << "[ERROR] Failed to send response.\n";
    }

    close(client_fd);
}

int run_server(int port) {

    // Declare statistics before the thread pool so that
    // the thread pool is destroyed first during shutdown.
    std::atomic<std::size_t> total_requests{0};

    ThreadPool pool(4, 128);

    // 1. Create listening socket
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd == -1) {
        perror("socket");
        return 1;
    }

    // 2. Configure address reuse
    int option = 1;

    if (setsockopt(
        server_fd,
        SOL_SOCKET,
        SO_REUSEADDR,
        &option,
        sizeof(option)
    ) == -1) {

        perror("setsockopt");
        close(server_fd);
        return 1;
    }

    // 3. Configure IPv4 server address
    sockaddr_in server_address{};

    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = INADDR_ANY;
    server_address.sin_port = htons(
        static_cast<unsigned short>(port)
    );

    // 4. Bind socket
    if (bind(
        server_fd,
        reinterpret_cast<sockaddr*>(&server_address),
        sizeof(server_address)
    ) == -1) {

        perror("bind");
        close(server_fd);
        return 1;
    }

    // 5. Start listening
    if (listen(server_fd, 128) == -1) {

        perror("listen");
        close(server_fd);
        return 1;
    }

    std::cout << "\n====================================\n";
    std::cout << "  C++ MULTITHREADED HTTP SERVER\n";
    std::cout << "====================================\n";
    std::cout << "Address : 0.0.0.0\n";
    std::cout << "Port    : " << port << '\n';
    std::cout << "Workers : 4\n";
    std::cout << "Status  : Running\n\n";

    std::cout << "Endpoints:\n";
    std::cout << "GET  /\n";
    std::cout << "GET  /health\n";
    std::cout << "GET  /stats\n";
    std::cout << "POST /echo\n\n";

    // 6. Accept incoming clients
    while (server_running) {

        sockaddr_in client_address{};
        socklen_t client_length = sizeof(client_address);

        int client_fd = accept(
            server_fd,
            reinterpret_cast<sockaddr*>(&client_address),
            &client_length
        );

        if (client_fd == -1) {

            if (errno == EINTR) {
                continue;
            }

            if (!server_running) {
                break;
            }

            perror("accept");
            continue;
        }

        // 7. Dispatch client to worker pool
        bool queued = pool.enqueue(
            [client_fd, &pool, &total_requests]() {
                handle_client(client_fd, pool, total_requests);
            }
        );

        if (!queued) {

            const std::string busy_response = make_response(
                503,
                "Service Unavailable",
                "Server is busy. Try again later.\n"
            );

            send_all(client_fd, busy_response);
            close(client_fd);
        }
    }

    close(server_fd);

    std::cout << "\nServer shutting down...\n";

    return 0;
}

} // namespace

int main(int argc, char* argv[]) {

    int port = 8080;

    if (argc > 2) {
        std::cerr << "Usage: ./http_server [port]\n";
        return 1;
    }

    if (argc == 2) {

        char* end = nullptr;
        long value = std::strtol(argv[1], &end, 10);

        if (end == argv[1] || *end != '\0' ||
            value < 1 || value > 65535) {

            std::cerr << "Invalid port number.\n";
            return 1;
        }

        port = static_cast<int>(value);
    }

    struct sigaction action{};

    action.sa_handler = handle_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;

    sigaction(SIGINT, &action, nullptr);
    sigaction(SIGTERM, &action, nullptr);

    return run_server(port);
}
