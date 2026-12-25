
#ifndef HTTP_HPP
#define HTTP_HPP

#include <string>

struct HttpRequest {
    std::string method;
    std::string path;
    std::string version;
    std::string body;
};

bool read_http_request(
    int client_fd,
    HttpRequest& request,
    int& error_status,
    std::string& error_message
);

std::string make_response(
    int status,
    const std::string& reason,
    const std::string& body,
    const std::string& content_type = "text/plain; charset=utf-8"
);

#endif
