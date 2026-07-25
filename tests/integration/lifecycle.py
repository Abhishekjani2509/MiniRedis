"""Exercise scheduling, descriptor cleanup, client limits and bounded shutdown."""
import concurrent.futures
import socket
import sys
import threading
import time
from pathlib import Path
from resp_client import Client, frame, reply
from server_process import Server

binary=sys.argv[1]
with Server(binary) as server:
    with Client(server.port) as observer:
        # Keep a large pipeline active while an independent client exchanges PINGs.
        started=threading.Event()
        def pipeline():
            with Client(server.port) as client:
                packet=frame(["ECHO",b"x"*64])*4096
                for _ in range(8):
                    client.socket.sendall(packet)
                    started.set()
                    for _ in range(4096): assert reply(client.stream)==b"x"*64
        with concurrent.futures.ThreadPoolExecutor(max_workers=1) as pool:
            future=pool.submit(pipeline)
            assert started.wait(5)
            for _ in range(50): assert observer.call("PING")== (b"+",b"PONG")
            future.result(timeout=45)
        # Wait for orderly EOF cleanup before comparing descriptor counts.
        fds=Path(f"/proc/{server.process.pid}/fd")
        def settle():
            for _ in range(10):
                observer.call("PING")
                time.sleep(.01)
        settle(); before=len(list(fds.iterdir()))
        for _ in range(200):
            with Client(server.port) as client:
                assert client.call("PING")== (b"+",b"PONG")
        settle()
        assert len(list(fds.iterdir()))==before, "connection descriptors leaked"

with Server(binary,"--max-clients","2") as server:
    # The startup probe may still await EOF cleanup; retry admission briefly.
    time.sleep(.05)
    with Client(server.port) as first, Client(server.port) as second:
        assert first.call("PING")== (b"+",b"PONG")
        assert second.call("PING")== (b"+",b"PONG")
        with Client(server.port) as rejected:
            try:
                rejected.call("PING")
                raise AssertionError("max-clients admission limit not enforced")
            except (EOFError,ConnectionResetError,BrokenPipeError): pass
        second.close()
        time.sleep(.05)
        with Client(server.port) as replacement:
            assert replacement.call("PING")== (b"+",b"PONG")

with Server(binary) as server:
    with Client(server.port) as slow:
        slow.socket.setsockopt(socket.SOL_SOCKET,socket.SO_RCVBUF,4096)
        assert slow.call("SET","large",b"x"*300000)==(b"+",b"OK")
        slow.socket.sendall(frame(["GET","large"])*10)
        assert slow.stream.readline()==b"$300000\r\n"  # Replies have started.
        start=time.monotonic()
        server.process.terminate()
        assert server.process.wait(timeout=2)==0
        assert time.monotonic()-start<2, "shutdown blocked on the slow reader"
print("Lifecycle: concurrent pipelines, fd cleanup, client admission recovery and bounded shutdown passed")
