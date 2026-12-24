"""Drive the genuine Microsoft tools under CP/M 2.2 on altairsim.

The guest runs on a temporary copy of the machine directory because writes to
the disk image cannot be undone. Files cross through the host bridge (R and W).

Set MACRO80_MACHINE to a directory that holds a machine .toml and a CP/M disk
with M80, L80, LIB80 and CREF80 on it.
"""
import glob
import json
import os
import re
import shutil
import subprocess
import tempfile

DEFAULT_MACHINE = os.path.expanduser("~/src/altairsim-machines/staged/asm")
KEEP = {"M80.COM", "L80.COM", "LIB80.COM", "CREF80.COM", "R.COM", "W.COM",
        "STAT.COM"}


class Guest:
    def __init__(self, machine=None):
        machine = machine or os.environ.get("MACRO80_MACHINE", DEFAULT_MACHINE)
        self._tmp = tempfile.mkdtemp(prefix="macro80-golden-")
        self.work = os.path.join(self._tmp, "work")
        copy = os.path.join(self._tmp, "machine")
        os.makedirs(self.work)
        shutil.copytree(machine, copy)
        tomls = sorted(glob.glob(os.path.join(copy, "*.toml")))
        if not tomls:
            raise RuntimeError(f"no machine .toml in {machine}")
        self._toml = tomls[0]
        self._id = 0
        self._proc = None
        self._top = None

    def __enter__(self):
        self._proc = subprocess.Popen(
            ["altairsim", self._toml, "--mcp"], cwd=self.work,
            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL, text=True, bufsize=1)
        self._rpc("initialize", {
            "protocolVersion": "2024-11-05", "capabilities": {},
            "clientInfo": {"name": "macro80-harness", "version": "0"}})
        self.run({"from": 0xFF00, "until": "A>", "timeout_ms": 15000})
        for name in sorted(self.directory() - KEEP):
            self.cmd(f"ERA {name}")
        return self

    def __exit__(self, *exc):
        try:
            self._proc.stdin.close()
            self._proc.wait(timeout=5)
        except Exception:
            self._proc.kill()
        shutil.rmtree(self._tmp, ignore_errors=True)

    def _rpc(self, method, params):
        self._id += 1
        self._proc.stdin.write(json.dumps(
            {"jsonrpc": "2.0", "id": self._id, "method": method,
             "params": params}) + "\n")
        self._proc.stdin.flush()
        line = self._proc.stdout.readline()
        if not line:
            raise RuntimeError("altairsim closed the connection")
        reply = json.loads(line)
        if "error" in reply:
            raise RuntimeError(reply["error"])
        return reply["result"]

    def run(self, args):
        return self._rpc("tools/call", {"name": "run", "arguments": args}
                         ).get("structuredContent", {})

    def monitor(self, command):
        return self._rpc("tools/call", {"name": "monitor", "arguments":
                                        {"command": command}})

    def cmd(self, line, timeout_ms=20000):
        """Type one CP/M command and return its output without the echo."""
        res = self.run({"input": line + "\r", "until": "\nA>",
                        "timeout_ms": timeout_ms})
        out = res.get("output", "")
        if out.endswith("\n*"):          # a command error leads to the prompt
            self.run({"input": "\x03", "until": "A>"})
            out = out[:-1] + "A>"
        if not out.endswith("A>"):
            raise RuntimeError(f"{line!r} did not return to CP/M: {out!r}")
        out = out[:-2].replace("\r", "")
        return out.split("\n", 1)[1] if "\n" in out else ""

    def directory(self):
        out = self.cmd("DIR")
        return {f"{n}.{e}".rstrip(".") for n, e in
                re.findall(r"[:] ([A-Z0-9$\-]+) *([A-Z0-9$]*)", out)}

    def put(self, name, data):
        with open(os.path.join(self.work, name), "wb") as fh:
            fh.write(data)
        self.cmd(f"R {name}")

    def get(self, name):
        path = os.path.join(self.work, name)
        if os.path.exists(path):
            os.unlink(path)
        self.cmd(f"W {name} {name}")
        if not os.path.exists(path):
            return None
        with open(path, "rb") as fh:
            return fh.read()

    def erase(self, *names):
        for name in names:
            self.cmd(f"ERA {name}")

    def clear(self):
        """Clear free memory: M80 sometimes reads what it never wrote."""
        if self._top is None:
            text = self.monitor("DUMP 0")["content"][0]["text"].split()
            self._top = int(text[8] + "00", 16) - 0x800 - 1     # below the CCP
        self.monitor(f"FILL 100-{self._top:X} 00")

    def job(self, files, commands):
        """Load files, run commands, and return (consoles, new files)."""
        for name, data in files.items():
            self.put(name, data)
        before = self.directory()
        consoles = []
        for c in commands:
            self.clear()
            consoles.append(self.cmd(c))
        after = self.directory()
        made = {n: self.get(n) for n in sorted(after - before)}
        self.erase(*sorted(after - KEEP))
        return consoles, made


def crlf(text):
    if isinstance(text, bytes):
        text = text.decode("latin-1")
    return text.replace("\r\n", "\n").replace("\n", "\r\n").encode("latin-1")
