
# Multithreaded HTTP Server in C++

A lightweight HTTP server implemented from scratch using
C++17 and Linux POSIX socket programming.

The project explores TCP networking, HTTP request handling,
multithreading, synchronization and concurrent client processing.

## Features

- TCP socket programming using POSIX APIs.
- IPv4 server binding and connection handling.
- Fixed-size thread pool with four worker threads.
- Bounded task queue with mutex synchronization.
- Condition-variable-based worker coordination.
- Basic HTTP request parsing.
- GET and POST request support.
- JSON-based health and statistics endpoints.
- HTTP error handling.
- Graceful shutdown.
- Automated functional and concurrency tests.

## Architecture

Multiple Clients
       |
       v
TCP Socket Listener
       |
       v
Bounded Task Queue
       |
       v
Fixed-Size Thread Pool
       |
       v
HTTP Request Handler
       |
       v
Request Routing
       |
       v
HTTP Response

## Technology Stack

- C++17
- Linux
- POSIX Sockets
- TCP/IP
- std::thread
- std::mutex
- std::condition_variable
- std::atomic
- CMake
- Python

## Project Structure

multithreaded-http-server/
|
|-- include/
|   |-- http.hpp
|   |-- thread_pool.hpp
|
|-- src/
|   |-- server.cpp
|   |-- http.cpp
|   |-- thread_pool.cpp
|
|-- tests/
|   |-- test_server.py
|
|-- CMakeLists.txt
|-- README.md

## Build Instructions

Clone the repository:

git clone https://github.com/Rishabh-keshari/multithreaded-http-server.git

Navigate into the project:

cd multithreaded-http-server

Configure:

cmake -S . -B build

Build:

cmake --build build

## Run the Server

./build/http_server

Default port: 8080

A custom port can be supplied:

./build/http_server 9000

## Available Endpoints

| Method | Endpoint | Description |
|--------|----------|-------------|
| GET | / | Server homepage |
| GET | /health | Health status |
| GET | /stats | Server statistics |
| POST | /echo | Echo request body |

## Example Requests

Health check:

curl http://127.0.0.1:8080/health

Statistics:

curl http://127.0.0.1:8080/stats

POST request:

curl -X POST http://127.0.0.1:8080/echo \
     -d "Hello Server"

## Testing

Run the server, then execute:

python3 tests/test_server.py

The test script checks the HTTP endpoints, error handling
and concurrent client requests.

The initial manual concurrency test completed 20 client
requests with HTTP 200 responses.

## Current Limitations

- Supports one HTTP request per connection.
- Supports basic Content-Length-based request bodies.
- Does not support chunked transfer encoding.
- Does not implement persistent HTTP connections.
- Does not provide HTTPS/TLS.
- Not intended for production deployment.

## Learning Objectives

This project explores practical concepts in:

- Computer networks and TCP communication.
- Linux socket programming.
- Operating systems and threads.
- Synchronization and shared-resource management.
- Concurrent software development.
- HTTP protocol fundamentals.
