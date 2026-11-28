#!/usr/bin/env python3
"""tiny local server for the virex site and its compiler playground.

only python's standard library is used. the server binds loopback by default,
writes each request to its own temp directory, and calls the locally built
virex binary with a short timeout and a fuel limit. this is a convenience for
trying the compiler, not an hosted service or an os sandbox.
"""

import argparse
import hashlib
import json
import os
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import tempfile
import time

MAX_SOURCE = 20000
MAX_OUTPUT = 20000
TIMEOUT_SECONDS = 5


def clip(text):
    if len(text) <= MAX_OUTPUT:
        return text
    return text[:MAX_OUTPUT] + "\n[output truncated]"


def build_command(binary, source_path, mode):
    common = ["--fuel", "2000000"]
    if mode == "run":
        args = common + [str(source_path)]
    elif mode == "interpret":
        args = ["--no-jit"] + common + [str(source_path)]
    elif mode == "check":
        args = ["--check", str(source_path)]
    elif mode == "disasm":
        args = ["--no-jit", "--disasm", str(source_path)]
    elif mode == "analyze":
        args = ["--analyze", str(source_path)]
    elif mode == "emit":
        args = ["--emit", "module.vxc", "--no-jit", str(source_path)]
    else:
        raise ValueError("unknown mode: " + str(mode))
    return [str(binary)] + args


class Handler(SimpleHTTPRequestHandler):
    server_version = "virex-site/1.0"

    def do_POST(self):
        if self.path.split("?", 1)[0] != "/api/compile":
            self.send_error(404, "unknown endpoint")
            return
        try:
            size = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            self.send_error(400, "bad content length")
            return
        if size <= 0 or size > MAX_SOURCE * 2:
            self.send_error(413, "request too large")
            return

        try:
            request = json.loads(self.rfile.read(size).decode("utf-8"))
        except (ValueError, UnicodeDecodeError):
            self.send_error(400, "bad json")
            return

        source = request.get("source", "")
        mode = request.get("mode", "interpret")
        if not isinstance(source, str) or not source.strip():
            self.reply({"ok": False, "error": "source is empty"})
            return
        if len(source) > MAX_SOURCE:
            self.reply({"ok": False, "error": "source is too large"})
            return
        if mode not in ("run", "interpret", "check", "disasm", "analyze", "emit"):
            self.reply({"ok": False, "error": "unknown mode"})
            return

        started = time.monotonic()
        try:
            result = self.compile_source(source, mode)
        except subprocess.TimeoutExpired:
            result = {
                "ok": False,
                "stdout": "",
                "stderr": "virex timed out after %s seconds" % TIMEOUT_SECONDS,
                "code": -1,
                "command": "",
            }
        except Exception as error:
            result = {"ok": False, "stdout": "", "stderr": str(error),
                      "code": -1, "command": ""}
        result["duration_ms"] = int((time.monotonic() - started) * 1000)
        self.reply(result)

    def compile_source(self, source, mode):
        root = Path(self.server.virex_root)
        binary = Path(self.server.virex_binary)
        if not binary.is_file():
            return {"ok": False, "stdout": "", "stderr":
                    "missing virex binary: " + str(binary), "code": -1,
                    "command": ""}

        with tempfile.TemporaryDirectory(prefix="virex-playground-") as folder:
            work = Path(folder)
            source_path = work / "program.vx"
            source_path.write_text(source, encoding="utf-8")
            command = build_command(binary, source_path, mode)
            # capability gates only: no process, network or environment access,
            # and no filesystem writes except whatever the cli itself needs.
            if mode != "emit":
                command[1:1] = ["--no-process", "--no-net", "--no-env",
                                "--no-fs-write"]
            finished = subprocess.run(
                command, cwd=str(root), capture_output=True, text=True,
                timeout=TIMEOUT_SECONDS, env=self.safe_env())

            stdout = clip(finished.stdout)
            stderr = clip(finished.stderr)
            if mode == "emit" and finished.returncode == 0:
                module = work / "module.vxc"
                if module.is_file():
                    data = module.read_bytes()
                    stdout += ("\nmodule.vxc: %s bytes, sha256 %s\n" %
                               (len(data), hashlib.sha256(data).hexdigest()))
                    stdout = clip(stdout)

            return {
                "ok": finished.returncode == 0,
                "stdout": stdout,
                "stderr": stderr,
                "code": finished.returncode,
                "command": " ".join([str(binary)] + command[1:])
                           .replace(str(source_path), "program.vx"),
            }

    @staticmethod
    def safe_env():
        env = dict(os.environ)
        env.pop("LD_PRELOAD", None)
        return env

    def reply(self, value):
        body = json.dumps(value).encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", default=str(Path(__file__).resolve().parent.parent))
    parser.add_argument("--virex", default=None)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8000)
    args = parser.parse_args()

    root = Path(args.root).resolve()
    binary = Path(args.virex).resolve() if args.virex else root / "build" / "virex"
    site = root / "site"
    if not site.is_dir():
        raise SystemExit("missing site directory: " + str(site))

    handler = lambda *a, **kw: Handler(*a, directory=str(site), **kw)
    server = ThreadingHTTPServer((args.host, args.port), handler)
    server.virex_root = str(root)
    server.virex_binary = str(binary)
    print("serving on %s:%s" % (args.host, server.server_port), flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
