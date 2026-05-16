import concurrent.futures, socket, sys, threading
from resp_client import Client, frame, reply
from server_process import Server
with Server(sys.argv[1]) as server:
    barrier=threading.Barrier(100)
    def worker(i):
        with Client(server.port) as c:
            barrier.wait(timeout=15)
            assert c.call("SET",f"key-{i}",f"value-{i}")== (b"+",b"OK")
            assert c.call("GET",f"key-{i}")==f"value-{i}".encode()
    with concurrent.futures.ThreadPoolExecutor(max_workers=100) as pool: list(pool.map(worker,range(100)))
    with Client(server.port) as c:
        packet=frame(["ECHO",b"a\0b\r\n"])
        for byte in packet: c.socket.sendall(bytes([byte]))
        assert reply(c.stream)==b"a\0b\r\n"
        value=b"x"*500000
        assert c.call("SET","big",value)==(b"+",b"OK")
        assert c.call("GET","big")==value
    with Client(server.port) as c:
        c.socket.sendall(frame(["PING"])); c.socket.shutdown(socket.SHUT_WR)
        assert reply(c.stream)==(b"+",b"PONG")
        assert c.stream.read()==b""
    for _ in range(100):
        s=socket.create_connection(("127.0.0.1",server.port)); s.sendall(b"*3\r\n$3\r\nSET\r\n"); s.close()
    with Client(server.port) as c: assert c.call("PING")== (b"+",b"PONG")
print("Networking: 100 simultaneous clients, binary fragmentation, large transfers and disconnects passed")
