"""Offline TLS negative test. No trust-store or network configuration changes."""
import tempfile,threading,socket,ssl,subprocess,sys,os
from pathlib import Path
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    src=d/'tls.vay'
    src.write_text('@A.Reduce{"i32","sum","http",1}')
    exe=d/'tls.exe'
    subprocess.run([sys.argv[1],'build',src,exe],check=True,timeout=30)
    subprocess.run([sys.argv[2],'req','-x509','-newkey','rsa:2048','-nodes','-keyout','temp.key','-out','temp.crt','-subj','/CN=127.0.0.1','-addext','subjectAltName=IP:127.0.0.1','-days','1'],cwd=d,check=True,capture_output=True,timeout=15)
    ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(d/'temp.crt',d/'temp.key')
    events=[]
    with socket.socket() as listener:
        listener.bind(('127.0.0.1',0));listener.listen(2);listener.settimeout(10)
        def serve():
            try:
                with listener.accept()[0] as conn:
                    conn.settimeout(5)
                    if conn.recv(1,socket.MSG_PEEK)==b'\x16':events.append('TLS handshake')
                    with ctx.wrap_socket(conn,server_side=True) as channel:
                        if channel.recv(512):
                            events.append('unexpected request')
                            channel.sendall(b'HTTP/1.1 200 OK\r\nContent-Length: 4\r\n\r\n1234')
            except OSError as e:events.append(type(e).__name__)
        thread=threading.Thread(target=serve)
        thread.start()
        p=subprocess.run([exe,'https://127.0.0.1:%d/'%listener.getsockname()[1]],capture_output=True,timeout=18)
        thread.join()
        if 'TLS handshake' not in events or 'unexpected request' in events or p.returncode!=3 or p.stdout:
            raise RuntimeError((events,p.returncode,p.stdout))
        print('PASS untrusted loopback TLS endpoint refused before GET',events)
