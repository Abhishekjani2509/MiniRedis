import socket, subprocess, tempfile, time
from resp_client import Client
class Server:
    def __init__(self, binary, *options):
        with socket.socket() as s:
            s.bind(("127.0.0.1",0)); self.port=s.getsockname()[1]
        self.log=tempfile.TemporaryFile()
        self.process=subprocess.Popen([binary,"--port",str(self.port),*options],stdout=self.log,stderr=self.log)
        for _ in range(200):
            if self.process.poll() is not None:
                self.log.seek(0); raise RuntimeError(self.log.read().decode())
            try:
                with Client(self.port) as c: assert c.call("PING")== (b"+",b"PONG")
                break
            except OSError: time.sleep(.01)
        else: self.close(); raise RuntimeError("server startup timed out")
    def close(self):
        self.process.terminate()
        try: code=self.process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            self.process.kill(); self.process.wait(); raise
        self.log.seek(0); output=self.log.read().decode(); self.log.close()
        assert code==0, (code,output)
        assert "AddressSanitizer" not in output and "runtime error:" not in output, output
    def __enter__(self): return self
    def __exit__(self,*args): self.close()
