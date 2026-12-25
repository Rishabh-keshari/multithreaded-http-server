
#include "http.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstddef>
#include <sstream>
#include <sys/socket.h>

namespace {

constexpr std::size_t MAX_HEADER_SIZE = 16 * 1024;
constexpr std::size_t MAX_BODY_SIZE = 64 * 1024;

std::string trim(const std::string& value) {

    const auto first = value.find_first_not_of(" \t");

    if (first == std::string::npos) {
        return "";
    }

    const auto last = value.find_last_not_of(" \t");

    return value.substr(first, last - first + 1);
}

std::string to_lower(std::string value) {

    std::transform(
        value.begin(),
        value.end(),
        value.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        }
    );

    return value;
}

bool receive_more(int fd, std::string& data,
                  int& error_status,
                  std::string& error_message) {

    char buffer[4096];

    ssize_t received = recv(fd, buffer, sizeof(buffer), 0);

    if (received == 0) {
        error_status = 400;
        error_message = "Incomplete request.";
        return false;
    }

    if (received < 0) {

        if (errno == EINTR) {
            return receive_more(fd, data, error_status, error_message);
        }

        error_status = 400;
        error_message = "Unable to receive request.";
        return false;
    }

    data.append(buffer, static_cast<std::size_t>(received));
    return true;
}

} // namespace

bool read_http_request(
    int client_fd,
    HttpRequest& request,
    int& error_status,
    std::string& error_message
) {

    error_status = 400;
    error_message = "Malformed HTTP request.";

    std::string raw_request;

    const std::string delimiter = "\r\n\r\n";

    std::size_t header_end = std::string::npos;

    // Receive until the complete header is available.
    while (header_end == std::string::npos) {

        if (!receive_more(client_fd, raw_request,
                          error_status, error_message)) {
            return false;
        }

        if (raw_request.size() > MAX_HEADER_SIZE) {
            error_status = 431;
            error_message = "Request headers are too large.";
            return false;
        }

        header_end = raw_request.find(delimiter);
    }

    // Parse the HTTP start line.
    const std::size_t first_line_end =
        raw_request.find("\r\n");

    if (first_line_end == std::string::npos ||
        first_line_end > header_end) {
        return false;
    }

    std::istringstream start_line(
        raw_request.substr(0, first_line_end)
    );

    if (!(start_line >> request.method
                    >> request.path
                    >> request.version)) {
        return false;
    }

    if (request.version != "HTTP/1.0" &&
        request.version != "HTTP/1.1") {
        return false;
    }

    // Parse HTTP headers.
    std::size_t content_length = 0;
    bool content_length_found = false;

    std::size_t position = first_line_end + 2;

    while (position < header_end) {

        std::size_t line_end =
            raw_request.find("\r\n", position);

        if (line_end == std::string::npos ||
            line_end > header_end) {
            return false;
        }

        const std::string line =
            raw_request.substr(position, line_end - position);

        const std::size_t colon = line.find(':');

        if (colon == std::string::npos) {
            return false;
        }

        const std::string key =
            to_lower(trim(line.substr(0, colon)));

        const std::string value =
            trim(line.substr(colon + 1));

        if (key.empty()) {
            return false;
        }

        if (key == "transfer-encoding") {
            error_status = 501;
            error_message = "Transfer-Encoding is not supported.";
            return false;
        }

        if (key == "content-length") {

            if (content_length_found || value.empty()) {
                return false;
            }

            if (!std::all_of(
                value.begin(),
                value.end(),
                [](unsigned char c) {
                    return std::isdigit(c);
                }
            )) {
                return false;
            }

            try {
                const auto parsed = std::stoull(value);

                if (parsed > MAX_BODY_SIZE) {
                    error_status = 413;
                    error_message = "Request body is too large.";
                    return false;
                }

                content_length =
                    static_cast<std::size_t>(parsed);

                content_length_found = true;
            }
            catch (...) {
                return false;
            }
        }

        position = line_end + 2;
    }

    // Receive the complete body according to Content-Length.
    const std::size_t body_start = header_end + delimiter.size();

    const std::size_t expected_size =
        body_start + content_length;

    while (raw_request.size() < expected_size) {

        if (!receive_more(client_fd, raw_request,
                          error_status, error_message)) {
            return false;
        }

        if (raw_request.size() > MAX_HEADER_SIZE + MAX_BODY_SIZE) {
            error_status = 413;
            error_message = "Request is too large.";
            return false;
        }
    }

    request.body = raw_request.substr(body_start, content_length);

    return true;
}

std::string make_response(
    int status,
    const std::string& reason,
    const std::string& body,
    const std::string& content_type
) {

    std::ostringstream response;

    response << "HTTP/1.1 " << status << " " << reason << "\r\n"
             << "Content-Type: " << content_type << "\r\n"
             << "Content-Length: " << body.size() << "\r\n"
             << "Connection: close\r\n"
             << "\r\n"
             << body;

    return response.str();
}
