import socket,struct,sys
from resp_client import Client,frame,reply
from server_process import Server
with Server(sys.argv[1],"--max-output-bytes","32768","--max-input-bytes","65536") as s:
    with Client(s.port) as c: assert c.call("SET","big",b"x"*8192)==(b"+",b"OK")
    # A pipeline larger than the output cap, without reading, must be disconnected.
    with Client(s.port) as slow:
        slow.socket.setsockopt(socket.SOL_SOCKET,socket.SO_RCVBUF,1024)
        slow.socket.sendall(frame(["GET","big"])*1000)
        try:
            while slow.socket.recv(65536): pass
        except ConnectionResetError: pass
    for packet in (b"*1\r\n$99999999999999\r\n",b"*1\r\n$-1\r\n",b"*1\r\n$1\r\nxXX",b"*0\r\n"):
        with Client(s.port) as c:
            c.socket.sendall(packet)
            try:
                result=reply(c.stream); assert result[0]==b"-"
                assert c.stream.read()==b""
            except ConnectionResetError: pass
    for _ in range(100):
        sock=socket.create_connection(("127.0.0.1",s.port)); sock.setsockopt(socket.SOL_SOCKET,socket.SO_LINGER,struct.pack("ii",1,0))
        sock.sendall(frame(["GET","big"])*10); sock.close()
    with Client(s.port) as c: assert c.call("PING")== (b"+",b"PONG")
print("Safety: slow reader, malformed frames, RST storms and recovery passed")
