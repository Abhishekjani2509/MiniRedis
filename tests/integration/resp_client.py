import socket

def frame(args):
    args = [a if isinstance(a, bytes) else str(a).encode() for a in args]
    return b"*%d\r\n" % len(args) + b"".join(b"$%d\r\n" % len(a)+a+b"\r\n" for a in args)

def reply(stream):
    line = stream.readline()
    if not line.endswith(b"\r\n"): raise EOFError(line)
    tag, body = line[:1], line[1:-2]
    if tag in (b"+", b"-"): return (tag, body)
    if tag == b":": return int(body)
    if tag == b"$":
        n = int(body)
        if n == -1: return None
        data = stream.read(n)
        if len(data) != n or stream.read(2) != b"\r\n": raise EOFError()
        return data
    if tag == b"*": return [reply(stream) for _ in range(int(body))]
    raise ValueError(line)

class Client:
    def __init__(self, port):
        self.socket = socket.create_connection(("127.0.0.1", port), timeout=5)
        self.stream = self.socket.makefile("rb")
    def call(self, *args):
        self.socket.sendall(frame(args)); return reply(self.stream)
    def close(self):
        self.stream.close(); self.socket.close()
    def __enter__(self): return self
    def __exit__(self, *args): self.close()
