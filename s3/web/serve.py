import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import webbrowser

try:
    from serial_bridge import UsbConsole
except ModuleNotFoundError as error:
    if error.name != "serial":
        raise
    raise SystemExit("Install pyserial with: python -m pip install -r requirements.txt") from error


class LocalFiles(SimpleHTTPRequestHandler):
    extensions_map = {**SimpleHTTPRequestHandler.extensions_map, ".mjs": "text/javascript"}

    def __init__(self, *args, console, **kwargs):
        self.console = console
        super().__init__(*args, **kwargs)

    def end_headers(self):
        self.send_header("Content-Security-Policy", "default-src 'self'; object-src 'none'; frame-ancestors 'none'")
        super().end_headers()

    def reply(self, code, value):
        body = json.dumps(value, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def allowed(self):
        host = self.headers.get("Host", "")
        local = {f"127.0.0.1:{self.server.server_port}", f"localhost:{self.server.server_port}"}
        origin = self.headers.get("Origin")
        return (host in local and (not origin or origin == f"http://{host}")
                and self.headers.get("X-S3-Console") == "1")

    def api(self, action):
        if not self.allowed():
            self.reply(403, {"error": "请从本机控制台访问串口。"})
            return
        try:
            result = action()
        except (ValueError, TypeError):
            self.reply(400, {"error": "请求的数据格式无效。"})
        except TimeoutError as error:
            self.reply(504, {"error": str(error)})
        except ConnectionError as error:
            self.reply(409, {"error": str(error)})
        except OSError as error:
            self.reply(503, {"error": f"USB 串口操作失败（{error}）。请检查数据线及串口是否被占用。"})
        else:
            self.reply(200, result)

    def body(self):
        size = int(self.headers.get("Content-Length", "0"))
        if size < 2 or size > 4096 or self.headers.get_content_type() != "application/json":
            raise ValueError("Invalid request body")
        data = json.loads(self.rfile.read(size))
        if not isinstance(data, dict):
            raise ValueError("Expected JSON object")
        return data

    def do_GET(self):
        if self.path == "/api/ports":
            self.api(self.console.devices)
        elif self.path == "/api/status":
            self.api(self.console.status)
        else:
            super().do_GET()

    def do_POST(self):
        def connect():
            name = self.body().get("port")
            if not isinstance(name, str):
                raise ValueError("Expected port name")
            return self.console.connect(name)

        def send():
            value = self.body().get("hex")
            if not isinstance(value, str):
                raise ValueError("Expected hexadecimal payload")
            payload = bytes.fromhex(value)
            if not 1 <= len(payload) <= 128:
                raise ValueError("Invalid payload length")
            return self.console.send(payload)

        def disconnect():
            self.console.disconnect()
            return {"connected": None}

        actions = {"/api/connect": connect, "/api/send": send, "/api/disconnect": disconnect}
        action = actions.get(self.path)
        if action:
            self.api(action)
        else:
            self.send_error(404)


def main():
    parser = argparse.ArgumentParser(description="Start the S3 Touchpad USB console on localhost")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--open", action="store_true", help="open the page in the default browser")
    args = parser.parse_args()
    console = UsbConsole()
    handler = partial(LocalFiles, console=console, directory=Path(__file__).resolve().parent)
    with ThreadingHTTPServer(("127.0.0.1", args.port), handler) as server:
        url = f"http://127.0.0.1:{server.server_port}/"
        print(f"S3 Touchpad USB console: {url}", flush=True)
        if args.open:
            webbrowser.open(url)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
        finally:
            console.disconnect()


if __name__ == "__main__":
    main()
