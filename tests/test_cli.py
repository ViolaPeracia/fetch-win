#!/usr/bin/env python3
"""Cross-platform end-to-end CLI tests for fetch."""

import os
import subprocess
import sys
import tempfile
import unittest


FETCH_BIN = None


def resolve_fetch_bin():
    if FETCH_BIN:
        return FETCH_BIN
    env_bin = os.environ.get("FETCH_BIN")
    if env_bin:
        return env_bin
    raise RuntimeError("Path to fetch executable must be passed as argv[1] or FETCH_BIN")


class FetchCliTests(unittest.TestCase):
    def setUp(self):
        self.fetch_bin = resolve_fetch_bin()
        self.assertTrue(os.path.isfile(self.fetch_bin), f"Missing binary: {self.fetch_bin}")

    def _run_fetch(self, args, config_bytes=None):
        with tempfile.TemporaryDirectory() as tmp:
            xdg_cfg = os.path.join(tmp, "xdg")
            appdata = os.path.join(tmp, "appdata")
            env = os.environ.copy()
            env["HOME"] = tmp
            env["USERPROFILE"] = tmp
            env["XDG_CONFIG_HOME"] = xdg_cfg
            env["APPDATA"] = appdata
            env["TERM"] = "xterm-256color"

            if config_bytes is not None:
                for cfg_dir in (
                    os.path.join(xdg_cfg, "fetch"),
                    os.path.join(appdata, "fetch"),
                ):
                    os.makedirs(cfg_dir, exist_ok=True)
                    with open(os.path.join(cfg_dir, "config"), "wb") as fp:
                        fp.write(config_bytes)

            proc = subprocess.run(
                [self.fetch_bin, *args],
                env=env,
                capture_output=True,
                timeout=15,
            )
            stdout = proc.stdout.decode("utf-8")
            stderr = proc.stderr.decode("utf-8", errors="replace")
            return proc.returncode, stdout, stderr

    def test_help_and_version(self):
        rc, out, _ = self._run_fetch(["--help"])
        self.assertEqual(rc, 0)
        self.assertIn("Usage: fetch", out)

        rc, out, _ = self._run_fetch(["--version"])
        self.assertEqual(rc, 0)
        self.assertIn("fetch ", out)

    def test_cli_precedence_over_config(self):
        cfg = (
            b"custom_Mode=CliOverride\n"
            b"height=60\n"
            b"size=2.5\n"
            b"speed=5.0\n"
            b"depth=4.0\n"
        )
        rc, out, err = self._run_fetch(
            ["--height", "22", "--size", "1.0", "--depth", "1.0", "--speed", "0", "--frames", "2"],
            config_bytes=cfg,
        )
        self.assertEqual(rc, 0, msg=err)
        self.assertIn("CliOverride", out)

        frames = out.split("\x1b[H")[1:]
        self.assertEqual(len(frames), 2, "Expected 2 rendered frames")
        frames[-1] = frames[-1].removesuffix("\x1b[?1002l\x1b[?1006l\x1b[?25h")
        self.assertEqual(frames[0].count("\n"), 22, "--height 22 must override config height=60")
        self.assertEqual(frames[0], frames[1], "--speed 0 must override config speed=5.0")

    def test_show_title_zero_with_box(self):
        cfg = (
            b"show_title=0\n"
            b"box=1\n"
            b"custom_Label=BoxedPayload\n"
        )
        rc, out, err = self._run_fetch(
            ["--shading-chars", "#.", "--frames", "1"],
            config_bytes=cfg,
        )
        self.assertEqual(rc, 0, msg=err)
        self.assertIn("BoxedPayload", out)
        self.assertIn("\u256d", out)  # ╭
        self.assertIn("\u2570", out)  # ╰
        self.assertNotIn("@", out)

    def test_config_osc_sanitization(self):
        cfg = (
            b"show_title=0\n"
            b"custom_Test=hello \x1b[31mred\x1b[0m \x1b]52;c;YXVkaXQ=\x07 \xc3\xa9\xe2\x96\x88\n"
        )
        rc, out, err = self._run_fetch(["--frames", "1"], config_bytes=cfg)
        self.assertEqual(rc, 0, msg=err)
        self.assertNotIn("\x1b]52", out)
        self.assertNotIn("\x07", out)
        self.assertIn("hello", out)
        self.assertIn("\x1b[31mred\x1b[0m", out)
        self.assertIn("\u00e9\u2588", out)

    def test_invalid_cli_numeric_args(self):
        bad_invocations = [
            ["--speed", "notanumber"],
            ["--height", "0"],
            ["--height", "9999"],
            ["--size", "0.1"],
            ["--depth", "nan"],
            ["--frames", "-1"],
        ]
        for args in bad_invocations:
            with self.subTest(args=args):
                rc, _, err = self._run_fetch(args)
                self.assertNotEqual(rc, 0)
                self.assertTrue(err.strip(), f"Expected stderr diagnostic for {args}")


if __name__ == "__main__":
    if len(sys.argv) > 1 and not sys.argv[1].startswith("-"):
        FETCH_BIN = sys.argv.pop(1)
    unittest.main()
