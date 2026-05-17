import subprocess,sys
from server_process import Server
from resp_client import Client
with Server(sys.argv[1]) as s:
    def cli(*args):
        return subprocess.check_output(["redis-cli","-2","--raw","-p",str(s.port),*args],timeout=5).rstrip(b"\n")
    assert cli("PING")==b"PONG"
    assert cli("SET","hello","world")==b"OK"
    assert cli("GET","hello")==b"world"
    assert cli("MSET","a","1","b","2")==b"OK"
    assert cli("MGET","b","a")==b"2\n1"
    with Client(s.port) as c:
        hello=c.call("HELLO",2); assert hello[0:6]==[b"server",b"miniredis",b"version",b"0.1.0",b"proto",2]
        assert c.call("HELLO",3)[0]==b"-"
        assert c.call("CLIENT","SETINFO","LIB-NAME","integration")== (b"+",b"OK")
        assert c.call("CLIENT","SETINFO","LIB-VER","1")== (b"+",b"OK")
        assert c.call("SELECT",0)== (b"+",b"OK")
        assert c.call("SELECT",1)[0]==b"-"
        assert c.call("COMMAND")[0]==b"-"
        assert c.call("PING")== (b"+",b"PONG")
print(subprocess.check_output(["redis-cli","--version"]).decode().strip()+": compatibility passed")
