import io, socket, subprocess, sys, tempfile, time
from resp_client import Client, frame, reply

def run(driver):
    with socket.socket() as s:
        s.bind(("127.0.0.1",0)); port=s.getsockname()[1]
    with tempfile.TemporaryDirectory() as directory:
        redis=subprocess.Popen(["redis-server","--bind","127.0.0.1","--port",str(port),"--save","","--appendonly","no","--dir",directory],stdout=subprocess.DEVNULL)
        try:
            for _ in range(100):
                try: client=Client(port); break
                except OSError: time.sleep(.02)
            else: raise RuntimeError("Redis failed to start")
            commands=[["PING"],["PING",b"a\0b"],["ECHO",b"\r\n"],["GET","absent"],["SET","k","v"],["GET","k"],["EXISTS","k","k","absent"],["DEL","k","k"],["INCR","n"],["DECR","n"],["SET","n","9223372036854775807"],["INCR","n"],["GET","n"],["SET","n","-9223372036854775808"],["DECR","n"],["SET","n","01"],["INCR","n"],["DBSIZE"],["FLUSHDB"],["DBSIZE"],["GET"],["PING","a","b"]]
            commands += [["TTL","none"],["SET","t","1"],["TTL","t"],["EXPIRE","t",100],["TTL","t"],["INCR","t"],["TTL","t"],["PERSIST","t"],["TTL","t"],["EXPIRE","t",-1],["GET","t"]]
            commands += [["MSET","a","1","b","2"],["MGET","b","missing","a"],["MSET","a","3","a","4"],["GET","a"],["MSET","a","wrong","orphan"],["GET","a"]]
            commands += [["SET","extreme","safe"],["EXPIRE","extreme","-9223372036854775808"],["GET","extreme"],["EXPIRE","extreme","9223372036854775807"],["GET","extreme"]]
            expected=[client.call(*c) for c in commands]
            result=subprocess.run([driver],input=b"".join(frame(c) for c in commands),capture_output=True,check=True)
            stream=io.BytesIO(result.stdout); actual=[reply(stream) for _ in commands]
            for cmd,a,e in zip(commands,actual,expected): assert a==e,(cmd,a,e)
            client.close()
            print(f"Redis differential: {len(commands)} commands matched exactly")
        finally:
            redis.terminate(); redis.wait(timeout=5)
if __name__=="__main__": run(sys.argv[1])
