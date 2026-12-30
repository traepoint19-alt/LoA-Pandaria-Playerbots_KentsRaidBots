r"""Link to the training server's live stream with orders (module 0.11.0 or later).

    from rl_link import RlLink
    link = RlLink()                   # reads the token from E:\wow-rl\server\etc\rl_stream_token.txt
    link.connect()
    for msg in link.messages():       # stream records: hello, header, s, order, result, ack
        ...
        link.order("skip")            # or link.order("go", boss="Oggleflint")

Orders: ping (no game effect), go (boss name or entry), skip, pause (toggles), end_run (reason="text").
Orders only work while a run is active. The server answers each order with an "ack" record.
The token is never printed. Standard library only.
"""
import json
import os
import socket

HOST, PORT = "127.0.0.1", int(os.environ.get("RL_STREAM_PORT", "7979"))
TOKEN_FILE = os.environ.get("RL_STREAM_TOKEN_FILE", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "server", "etc", "rl_stream_token.txt"))


class RlLink:
    def __init__(self, token_file=TOKEN_FILE):
        self.token_file = token_file
        self.sock = None
        self.buf = b""
        self.hello = None

    def _token(self):
        with open(self.token_file, "r", encoding="utf-8") as f:
            return f.read().strip()

    def connect(self, timeout=5.0):
        self.sock = socket.create_connection((HOST, PORT), timeout=timeout)
        self.sock.settimeout(None)
        self.buf = b""
        self.hello = next(self.messages())            # first record is always the hello
        if not self.hello.get("orders"):
            raise RuntimeError("the server has no token file, so orders are disabled")
        self._send({"auth": self._token()})
        for m in self.messages():                     # records may arrive before the ack; skip to it
            if m.get("type") == "ack":
                if not m.get("ok"):
                    raise RuntimeError("authentication refused: %s" % m.get("msg"))
                return
        raise RuntimeError("connection closed during authentication")

    def _send(self, obj):
        self.sock.sendall((json.dumps(obj) + "\n").encode("utf-8"))

    def order(self, cmd, **fields):
        """Send one order. The server's answer arrives as an 'ack' record in messages()."""
        o = {"cmd": cmd}
        o.update(fields)
        self._send(o)

    def messages(self):
        """Yield each record (a dict) from the server until the connection closes."""
        while True:
            while b"\n" in self.buf:
                line, self.buf = self.buf.split(b"\n", 1)
                if line.strip():
                    try:
                        yield json.loads(line.decode("utf-8", "replace"))
                    except ValueError:
                        pass
            chunk = self.sock.recv(65536)
            if not chunk:
                return
            self.buf += chunk

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass
