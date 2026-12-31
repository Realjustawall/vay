"""Only local HTTP fixtures. TLS requires independent testing."""
import json, struct, subprocess, sys, threading, time
from http.server import BaseHTTPRequestHandler, HTTPServer

class Fixture(BaseHTTPRequestHandler):
    def log_message(self,*args):pass
    def do_GET(self):
        payload=struct.pack('<iii',-2147483648,2147483647,17)*10000
        self.send_response(302 if self.path=='/redirect' else 200)
        if self.path=='/redirect':self.send_header('Location','/ok')
        if self.path!='/unknown':
            self.send_header('Content-Length',str(len(payload)+{'/short':4,'/bad':1}.get(self.path,0)))
        self.end_headers()
        self.wfile.write(payload[:3])
        time.sleep(.02)
        self.wfile.write(payload[3:])

with HTTPServer(('127.0.0.1',0),Fixture) as server:
    threading.Thread(target=server.serve_forever,daemon=True).start()
    root='http://127.0.0.1:'+str(server.server_port)
    def run(arg):
        return subprocess.run([sys.argv[1],arg],capture_output=True,timeout=5)
    assert run('--smoke').returncode==0
    assert json.loads(run(root+'/ok').stdout)==dict(count=30000,sum=160000)
    for path in ['/redirect','/unknown','/short','/bad','/ok#fragment']:
        p=run(root+path)
        assert p.returncode and not p.stdout
    assert run('file:///').returncode==2
    print('Local streaming sum, redirect, length and scheme tests passed')
