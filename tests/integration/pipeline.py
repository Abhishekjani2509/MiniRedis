import socket, sys
from resp_client import Client, frame, reply
from server_process import Server
with Server(sys.argv[1]) as server:
    with Client(server.port) as c:
        commands=[["ECHO",str(i)] for i in range(513)]
        c.socket.sendall(b"".join(frame(a) for a in commands))
        for i in range(513): assert reply(c.stream)==str(i).encode()
        assert c.call("PING")== (b"+",b"PONG")
    with Client(server.port) as c:
        c.socket.sendall(b"".join(frame(["PING"]) for _ in range(129)))
        c.socket.shutdown(socket.SHUT_WR)
        for _ in range(129): assert reply(c.stream)==(b"+",b"PONG")
        assert c.stream.read()==b""
print("Pipeline ordering and budget rescheduling passed")
