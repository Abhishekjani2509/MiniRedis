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
with Server(sys.argv[1],"--max-output-bytes","1024") as server:
    with Client(server.port) as c:
        assert c.call("MSET","a","1","b","2")== (b"+",b"OK")
        assert c.call("MGET","b","missing","a")==[b"2",None,b"1"]
        assert c.call("MSET","a","changed","orphan")[0]==b"-"
        assert c.call("GET","a")==b"1"
        assert c.call("SET","huge",b"x"*2048)==(b"+",b"OK")
        c.socket.sendall(frame(["GET","huge"]))
        try: reply(c.stream); raise AssertionError("output limit not enforced")
        except (EOFError,ConnectionResetError): pass
    with Client(server.port) as c: assert c.call("PING")== (b"+",b"PONG")
print("Pipeline ordering and budget rescheduling passed")

with Server(sys.argv[1],"--max-output-bytes","64") as server:
    with Client(server.port) as c:
        assert c.call("SET","exact",b"x"*53)==(b"+",b"OK")
        assert c.call("MGET","exact")==[b"x"*53]  # Exactly 64 encoded bytes.
        assert c.call("SET","large",b"x"*54)==(b"+",b"OK")
        assert c.call("MGET","large")[0]==b"-"
        assert c.call("PING")== (b"+",b"PONG")
print("MGET exact output boundary and recovery passed")
