"""Serves this folder on localhost and opens the presentation. Browsers don't run WebAssembly from file://.

Usage: serve.py [--no-browser]
"""
import os
import sys
import webbrowser
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer

DECK = "Stimpi_Presentation.html"
PORTS = range(8090, 8100)


class Handler(SimpleHTTPRequestHandler):
    # Set here because Windows can have wrong types in the registry, and browsers then refuse the files
    extensions_map = {**SimpleHTTPRequestHandler.extensions_map,
                      ".js": "text/javascript", ".wasm": "application/wasm"}

    def end_headers(self):
        # Always check for a newer build instead of using the browser's copy
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()

    def log_message(self, *args):
        pass


class Server(ThreadingHTTPServer):
    allow_reuse_address = False  # On Windows, reuse would let two servers share one port


def main():
    os.chdir(os.path.dirname(os.path.abspath(__file__)))
    for port in PORTS:
        try:
            server = Server(("127.0.0.1", port), Handler)
            break
        except OSError:
            continue
    else:
        sys.exit(f"Ports {PORTS.start}-{PORTS.stop - 1} are all in use")

    url = f"http://127.0.0.1:{port}/{DECK}"
    print(f"Presentation: {url}\nKeep this window open. Press Ctrl+C to stop.", flush=True)
    if "--no-browser" not in sys.argv:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
