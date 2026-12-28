#!/usr/bin/env python3
"""Drive the browser demo with Playwright.

    python tests/web/test_page.py build/web
"""

from __future__ import annotations

import functools
import http.server
import sys
import threading
import unittest
from pathlib import Path

from playwright.sync_api import sync_playwright

SITE = Path(sys.argv.pop(1) if len(sys.argv) > 1 else "build/web").resolve()


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args) -> None:
        pass


class PageTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        handler = functools.partial(QuietHandler, directory=str(SITE))
        cls.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
        threading.Thread(target=cls.server.serve_forever, daemon=True).start()
        cls.playwright = sync_playwright().start()
        cls.browser = cls.playwright.chromium.launch()

    @classmethod
    def tearDownClass(cls) -> None:
        cls.browser.close()
        cls.playwright.stop()
        cls.server.shutdown()
        cls.server.server_close()

    def setUp(self) -> None:
        self.page = self.browser.new_page()
        self.errors: list[str] = []
        self.page.on("pageerror", lambda error: self.errors.append(str(error)))
        self.page.goto(f"http://127.0.0.1:{self.server.server_address[1]}/")
        self.wait_for("sat")

    def tearDown(self) -> None:
        self.page.close()
        self.assertEqual(self.errors, [])

    def wait_for(self, state: str) -> None:
        self.page.wait_for_selector(f'#verdict[data-state="{state}"]', timeout=60_000)

    def text(self, selector: str) -> str:
        return self.page.inner_text(selector)

    def test_first_example_is_solved_and_verified(self) -> None:
        self.assertEqual(self.text("#word"), "SAT")
        self.assertIn("Model verified", self.text("#note"))
        self.assertEqual(self.page.locator("#model span").count(), 160)

    def test_unsat_with_proof(self) -> None:
        self.page.select_option("#example", "php_5_4")
        self.page.wait_for_function("document.getElementById('size').textContent.startsWith('30 ')")
        self.page.check("#proof")
        self.page.click("#solve")
        self.wait_for("unsat")
        self.assertEqual(self.text("#s-conflicts"), "136")
        self.assertTrue(self.page.is_visible("#trace"))
        self.assertTrue(self.text("#proof-text").strip())
        with self.page.expect_download() as download:
            self.page.click("#download")
        self.assertEqual(download.value.suggested_filename, "php_5_4.drat")

    def test_own_formula(self) -> None:
        self.page.fill("#cnf", "p cnf 1 2\n1 0\n-1 0\n")
        self.page.click("#solve")
        self.wait_for("unsat")

    def test_late_example_does_not_replace_typed_input(self) -> None:
        held = []
        self.page.route("**/instances/php_5_4.cnf", lambda route: held.append(route))
        with self.page.expect_request("**/instances/php_5_4.cnf"):
            self.page.select_option("#example", "php_5_4")
        self.page.fill("#cnf", "p cnf 1 1\n1 0\n")
        with self.page.expect_response("**/instances/php_5_4.cnf"):
            held[0].continue_()
        self.page.wait_for_timeout(200)
        self.assertEqual(self.page.input_value("#cnf"), "p cnf 1 1\n1 0\n")

    def test_bad_input_is_explained(self) -> None:
        self.page.fill("#cnf", "hello")
        self.page.click("#solve")
        self.wait_for("error")
        self.assertIn("hello", self.text("#note"))

    def test_cancel(self) -> None:
        self.page.select_option("#example", "r3sat_n250_s1")
        self.page.wait_for_function("document.getElementById('size').textContent.startsWith('250 ')")
        self.page.select_option("#heuristic", "random")
        self.page.click("#solve")
        self.page.wait_for_selector("#note:has-text('s of 30 s')")
        self.page.click("#cancel")
        self.assertEqual(self.text("#word"), "Cancelled")
        self.assertFalse(self.page.is_disabled("#solve"))

    def test_no_horizontal_scroll_on_a_phone(self) -> None:
        self.page.set_viewport_size({"width": 375, "height": 800})
        self.assertTrue(self.page.evaluate("document.documentElement.scrollWidth <= innerWidth"))

    def test_fits_and_solves_on_an_iphone(self) -> None:
        browser = self.playwright.webkit.launch()
        self.addCleanup(browser.close)
        page = browser.new_page(**self.playwright.devices["iPhone 14"])
        page.goto(self.page.url)
        page.wait_for_selector('#verdict[data-state="sat"]', timeout=60_000)
        self.assertTrue(page.evaluate("document.documentElement.scrollWidth <= innerWidth"))


if __name__ == "__main__":
    unittest.main()
