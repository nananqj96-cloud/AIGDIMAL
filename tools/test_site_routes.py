#!/usr/bin/env python3
"""The default and saved 2.x preview URLs must lead to the current build."""
import http.client
import json
import threading
import unittest
from functools import partial
from http.server import ThreadingHTTPServer

from serve_site import CURRENT, LEGACY, ROOT, SiteHandler


class QuietHandler(SiteHandler):
    def log_message(self, *args):
        pass


class SiteRoutes(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = ThreadingHTTPServer(
            ("127.0.0.1", 0), partial(QuietHandler, directory=str(ROOT / "site")))
        cls.thread = threading.Thread(target=cls.server.serve_forever, daemon=True)
        cls.thread.start()

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()
        cls.thread.join()

    def request(self, path, method="GET"):
        conn = http.client.HTTPConnection(*self.server.server_address, timeout=5)
        try:
            conn.request(method, path)
            response = conn.getresponse()
            return response.status, dict(response.getheaders()), response.read()
        finally:
            conn.close()

    def test_saved_urls_serve_three_without_navigation(self):
        expected = (ROOT / "site/arch/foxxyos3.min.html").read_bytes()
        for path in sorted(LEGACY | {"/", "/index.html"}):
            for method in ("GET", "HEAD"):
                with self.subTest(path=path, method=method):
                    status, headers, body = self.request(path + "?old-preview=1", method)
                    self.assertEqual(status, 200)
                    self.assertNotIn("Location", headers)
                    self.assertEqual(body, expected if method == "GET" else b"")
                    self.assertEqual(headers["Cache-Control"], "no-store")

    def test_actual_static_entry_files_are_three_not_redirects(self):
        # This is the important regression: a generic static host must work
        # even when no custom preview server or Vercel routing is involved.
        expected = (ROOT / "site/arch/foxxyos3.min.html").read_bytes()
        for name in ("index.html", "site/index.html", "site/tos/index.html", "site/tos/foxxyos.html"):
            with self.subTest(file=name):
                body = (ROOT / name).read_bytes()
                self.assertEqual(body, expected)
                self.assertIn(b'<h1>foxxyOS 3.0</h1>', body)
                self.assertNotIn(b'http-equiv="refresh"', body)

    def test_current_page_is_the_generated_three_bundle(self):
        expected = (ROOT / "site/arch/foxxyos3.min.html").read_bytes()
        for path in (CURRENT, "/site" + CURRENT):
            status, headers, body = self.request(path)
            self.assertEqual(status, 200)
            self.assertEqual(body, expected)
            self.assertIn(b'<h1>foxxyOS 3.0</h1>', body)
            self.assertIn(b'var B64 = "', body)
            self.assertNotIn(b'TempleOS\'s visible parts', body)
            self.assertEqual(headers["Cache-Control"], "no-store")

    def test_vercel_also_redirects_old_routes(self):
        config = json.loads((ROOT / "vercel.json").read_text())
        self.assertEqual(config["outputDirectory"], "site")
        redirects = {r["source"]: r["destination"] for r in config["redirects"]}
        for path in LEGACY | {"/", "/index.html"}:
            self.assertEqual(redirects[path], CURRENT)


if __name__ == "__main__":
    unittest.main()
