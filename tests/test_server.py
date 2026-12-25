
import json
from concurrent.futures import ThreadPoolExecutor
from urllib.request import Request, urlopen
from urllib.error import HTTPError

BASE_URL = "http://127.0.0.1:8080"


def request(method, path, data=None):
    req = Request(
        BASE_URL + path,
        data=data,
        method=method
    )

    try:
        with urlopen(req, timeout=5) as response:
            return response.status, response.read()

    except HTTPError as error:
        return error.code, error.read()


def main():

    passed = 0

    # Test homepage
    status, body = request("GET", "/")
    assert status == 200 and b"Multithreaded HTTP Server" in body
    print("[PASS] GET /")
    passed += 1

    # Test health endpoint
    status, body = request("GET", "/health")
    assert status == 200
    assert json.loads(body)["status"] == "ok"
    print("[PASS] GET /health")
    passed += 1

    # Test POST echo
    status, body = request(
        "POST",
        "/echo",
        b"Testing HTTP POST"
    )

    assert status == 200 and body == b"Testing HTTP POST"
    print("[PASS] POST /echo")
    passed += 1

    # Test invalid route
    status, _ = request("GET", "/invalid")
    assert status == 404
    print("[PASS] GET /invalid")
    passed += 1

    # Test unsupported method
    status, _ = request("PUT", "/health")
    assert status == 405
    print("[PASS] Unsupported method")
    passed += 1

    # Test concurrent requests
    with ThreadPoolExecutor(max_workers=10) as executor:
        results = list(
            executor.map(
                lambda _: request("GET", "/health")[0],
                range(20)
            )
        )

    assert all(status == 200 for status in results)

    print("[PASS] 20 concurrent requests")
    passed += 1

    print(f"\nAll {passed} test groups passed.")


if __name__ == "__main__":
    main()
