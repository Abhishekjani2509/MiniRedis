import random, socket, subprocess, sys
from server_process import Server
from resp_client import Client,frame,reply
binary=sys.argv[1]
for options in (["--port","0"],["--port","65536"],["--bind","0.0.0.0"],["--bogus","1"],["--max-input-bytes","-1"]):
    result=subprocess.run([binary,*options],capture_output=True,timeout=5); assert result.returncode!=0,options
with Server(binary) as s:
    data=frame(["ECHO",b"hello\0world\r\n"])
    for split in range(1,len(data)):
        with Client(s.port) as c:
            c.socket.sendall(data[:split]); c.socket.sendall(data[split:]); assert reply(c.stream)==b"hello\0world\r\n"
    rng=random.Random(2026)
    with Client(s.port) as c:
        data=b"".join(frame(["ECHO",str(i)]) for i in range(200))
        while data:
            n=rng.randrange(1,23); c.socket.sendall(data[:n]); data=data[n:]
        for i in range(200): assert reply(c.stream)==str(i).encode()
    with Client(s.port) as c:
        c.socket.sendall(frame(["PING"])+b"*1\r\n$9\r\npartial"); c.socket.shutdown(socket.SHUT_WR)
        assert reply(c.stream)==(b"+",b"PONG"); assert c.stream.read()==b""
    with Client(s.port) as c:
        c.socket.sendall(frame(["PING"])+b"*1\r\n$-1\r\n")
        assert reply(c.stream)==(b"+",b"PONG"); assert reply(c.stream)[0]==b"-"; assert c.stream.read()==b""
print("Edge cases: CLI validation, every TCP split, random fragmentation and trailing partial EOF passed")

with Server(binary) as s:
    for data in (b"*01\r\n$4\r\nPING\r\n", b"*1\r\n$04\r\nPING\r\n"):
        for split in range(1,len(data)):
            with Client(s.port) as c:
                c.socket.sendall(data[:split])
                try: c.socket.sendall(data[split:])
                except (BrokenPipeError, ConnectionResetError): pass
                try:
                    assert reply(c.stream)[0]==b"-"
                    assert c.stream.read()==b""
                except ConnectionResetError: pass
print("Noncanonical length rejection at every TCP split passed")
