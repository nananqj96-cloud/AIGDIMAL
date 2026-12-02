#!/usr/bin/env python3
"""Preview the current foxxyOS, including links saved from older previews.

Run: python3 tools/serve_site.py --port 8080
The site directory is the document root, independent of the shell's cwd.
"""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[1]
CURRENT = "/arch/foxxyos3.min.html"
# The first preview opened the 2.x single-file page directly. Re-rooting the
# server alone leaves that saved URL on 2.x (or turns it into a 404).
LEGACY = {
    "/tos", "/tos/", "/tos/index.html", "/tos/foxxyos.html",
    "/site/tos", "/site/tos/", "/site/tos/index.html", "/site/tos/foxxyos.html",
    "/foxxyos.html", "/site", "/site/", "/site/index.html",
}


class SiteHandler(SimpleHTTPRequestHandler):
    def end_headers(self):
        # A browser returning to a preview must not reuse a cached 2.x page.
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def send_head(self):
        path = urlsplit(self.path).path
        if path in LEGACY or path in {"/", "/index.html"}:
            # Serve bytes directly: some embedded previews retain an old URL
            # or block navigation. No redirect is needed to reach 3.0.
            self.path = CURRENT
        # Also accept root-of-repository links from the other preview port.
        if path.startswith("/site/arch/"):
            self.path = self.path[len("/site"):]
        return super().send_head()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8080)
    args = parser.parse_args()
    handler = partial(SiteHandler, directory=str(ROOT / "site"))
    server = ThreadingHTTPServer(("0.0.0.0", args.port), handler)
    print(f"foxxyOS 3.0 preview on port {args.port}", flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()
