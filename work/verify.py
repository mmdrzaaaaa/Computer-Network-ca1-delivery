import socket,subprocess,time,threading,struct,pathlib,tempfile,re,concurrent.futures
BASE=pathlib.Path(__file__).resolve().parents[1]
procs=[]; failures=[]; checks=0

def check(ok,label):
 global checks
 checks+=1
 if not ok: failures.append(label); print('FAIL',label,flush=True)
def port(udp=False):
 with socket.socket(type=socket.SOCK_DGRAM if udp else socket.SOCK_STREAM) as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]
def server(name,*args):
 p=port(name=='ping-server');q=subprocess.Popen([str(BASE/name),'--port',str(p),*map(str,args)],stdout=subprocess.DEVNULL,stderr=subprocess.PIPE);procs.append(q);time.sleep(.12);return p
def client(name,p,inp='',extra=(),cwd=None):return subprocess.run([str(BASE/name),'--host','127.0.0.1','--port',str(p),*extra],input=inp,text=True,capture_output=True,timeout=5,cwd=cwd)
class Conn:
 def __init__(self,p):self.s=socket.create_connection(('127.0.0.1',p));self.s.settimeout(3);self.f=self.s.makefile('rb')
 def line(self):return self.f.readline().decode().rstrip('\r\n')
 def send(self,b):self.s.sendall(b.encode() if isinstance(b,str) else b)
 def cmd(self,s):self.send(s+'\r\n');return self.line()
 def close(self):self.f.close();self.s.close()
def udp():
 p=server('ping-server','--loss',0,'--seed',42);s=socket.socket(type=socket.SOCK_DGRAM);s.settimeout(.2)
 for msg,expected in [(b'PING 0 x',b'PONG 0 x'),(b'PING 9999999999 x',b'PONG 9999999999 x'),(b'PING 1 x\n\n',b'ERR BAD_REQUEST'),(b'PING 1 x\r',b'ERR BAD_REQUEST'),(b'',b'ERR BAD_REQUEST'),(b'PING  1 x',b'ERR BAD_REQUEST'),(b'PING 1 '+b'x'*65,b'ERR BAD_REQUEST'),(b'PING 1 \xff',b'ERR BAD_REQUEST'),(b'PING 1 x'+b' '*600,b'ERR BAD_REQUEST')]:
  s.sendto(msg,('127.0.0.1',p))
  try:out=s.recv(2048).rstrip(b'\n')
  except socket.timeout:out=b'TIMEOUT'
  check(out==expected,'UDP '+repr(msg[:30])+': '+repr(out))
 r=client('ping-client',p,extra=('--count','3','--timeout','50','--interval','10'));check(r.returncode==0 and 'sent=3 received=3 loss=0.0%' in r.stdout and len(re.findall(r'rtt=\d+\.\d{3} ms',r.stdout))==3,'ping client no loss')
 p=server('ping-server','--loss',1);r=client('ping-client',p,extra=('--count','2','--timeout','30'));check('sent=2 received=0 loss=100.0%' in r.stdout and 'rtt min/avg/max = -/-/- ms' in r.stdout,'ping all loss')
 s.sendto(b'BAD',('127.0.0.1',p));check(s.recv(100).strip()==b'ERR BAD_REQUEST','invalid ignores loss')
 # Controlled late, malformed, wrong-token and duplicate replies.
 fake=socket.socket(type=socket.SOCK_DGRAM);fake.bind(('127.0.0.1',0));fp=fake.getsockname()[1]
 def replies():
  old=None
  for i in range(3):
   data,a=fake.recvfrom(1024);pong=data.replace(b'PING',b'PONG',1)
   if old:fake.sendto(old,a)
   fake.sendto(b'garbage',a);fake.sendto(pong.replace(b'ut_tok',b'bad_tok'),a)
   if i:fake.sendto(pong,a)
   old=pong
 t=threading.Thread(target=replies);t.start();r=client('ping-client',fp,extra=('--count','3','--timeout','40'));t.join();fake.close();check('TIMEOUT seq=1' in r.stdout and 'sent=3 received=2 loss=33.3%' in r.stdout,'ping late/unknown replies')
def chat():
 p=server('chat-server');a=Conn(p);b=Conn(p)
 check(a.line()==b.line()=='HELLO UT-CHAT/1.0','chat greetings')
 for cmd,out in [('bad','ERR 400 UNKNOWN_COMMAND'),('JOIN bad','ERR 401 NOT_REGISTERED'),('PING','PONG'),('NICK alice','OK NICK alice'),('NICK x','ERR 409 ALREADY_REGISTERED'),('JOIN #z','OK JOIN #z'),('JOIN #z','ERR 409 ALREADY_IN_ROOM'),('MSG #missing hi','ERR 403 NOT_IN_ROOM'),('WHO #none','ERR 404 NO_SUCH_ROOM'),('PRIVMSG none hi','ERR 404 NO_SUCH_NICK'),('PING ','ERR 400 BAD_SYNTAX')]:check(a.cmd(cmd)==out,'chat '+cmd)
 check(b.cmd('NICK alice')=='ERR 409 NICK_IN_USE','nick collision');check(b.cmd('NICK bob')=='OK NICK bob','nick bob');check(b.cmd('JOIN #z')=='OK JOIN #z','join bob');check(a.line()=='EVENT JOIN #z bob','join event')
 raw='MSG #z سلام  دنیا\n'.encode();a.send(raw[:12]);a.send(raw[12:]);check(a.line()=='OK MSG #z 1' and b.line()=='FROM #z alice 1 سلام  دنیا','fragmented UTF8/text preservation')
 check(a.cmd('PRIVMSG bob hello')=='OK PRIVMSG bob' and b.line()=='PRIV alice hello','private message')
 check(a.cmd('WHO #z')=='OK WHO #z 2' and [a.line(),a.line()]==['USER alice','USER bob'],'sorted WHO')
 a.send(b'X'*1025+b'\nPING\n');check(a.line()=='ERR 413 LINE_TOO_LONG' and a.line()=='PONG','oversize recovery')
 check(a.cmd('PART #z')=='OK PART #z' and b.line()=='EVENT LEAVE #z alice','part event');check(b.cmd('PART #z')=='OK PART #z','part last');check(a.cmd('LIST')=='OK LIST 1' and a.line()=='ROOM #z 0','empty rooms persist')
 check(a.cmd('QUIT')=='OK BYE','quit');a.close();b.close()
 r=client('chat-client',p,'NICK cli\nPING\nQUIT\n');check(r.returncode==0 and all(x in r.stdout for x in ['HELLO UT-CHAT/1.0','OK NICK cli','PONG','OK BYE']),'actual chat client')
 # Concurrent senders: observer must see ascending IDs.
 peers=[Conn(p) for _ in range(4)]
 for i,c in enumerate(peers):c.line();c.cmd('NICK n'+str(i));c.cmd('JOIN #race')
 for i,c in enumerate(peers):
  for _ in range(3-i):c.line()
 def send(c):c.send(('MSG #race hi\n'*150).encode())
 ts=[threading.Thread(target=send,args=(c,)) for c in peers[:3]]
 for t in ts:t.start()
 ids=[int(peers[3].line().split()[3]) for _ in range(450)]
 check(ids==list(range(1,451)),'concurrent room message order')
 for c in peers:c.close()
 # LIST/WHO responses remain contiguous while another peer broadcasts.
 query=Conn(p);query.line();query.cmd('NICK query');query.cmd('JOIN #race')
 sender=Conn(p);sender.line();sender.cmd('NICK talker');sender.cmd('JOIN #race');query.line()
 query.send(('WHO #race\n'*50).encode());sender.send(('MSG #race hi\n'*50).encode())
 replies=0
 while replies<50:
  line=query.line()
  if line.startswith('OK WHO'):
   count=int(line.split()[-1]);rows=[query.line() for _ in range(count)]
   check(all(row.startswith('USER ') for row in rows),'WHO response contiguous');replies+=1
 query.close();sender.close()
 # Abrupt reset releases nickname and emits LEAVE.
 victim=Conn(p);victim.line();victim.cmd('NICK resetuser');victim.cmd('JOIN #reset')
 observer=Conn(p);observer.line();observer.cmd('NICK watcher');observer.cmd('JOIN #reset');victim.line()
 victim.s.setsockopt(socket.SOL_SOCKET,socket.SO_LINGER,struct.pack('ii',1,0));victim.close()
 check(observer.line()=='EVENT LEAVE #reset resetuser','reset LEAVE event')
 reuse=Conn(p);reuse.line();check(reuse.cmd('NICK resetuser')=='OK NICK resetuser','reset nickname reusable');reuse.close();observer.close()
 # Client must exit when stdin closes even without QUIT.
 try:r=client('chat-client',p,'PING\n');check(r.returncode==0,'chat stdin EOF exit')
 except subprocess.TimeoutExpired:check(False,'chat stdin EOF exit')
def ftp():
 with tempfile.TemporaryDirectory(dir=BASE/'work') as tmp:
  root=pathlib.Path(tmp)/'root';root.mkdir();p=server('ftp-server','--root',root);c=Conn(p);check(c.line()=='220 UT-FTP ready','FTP greeting')
  for cmd,out in [('WAT','500 UNKNOWN_COMMAND'),('PASS x','503 BAD_SEQUENCE'),('RETR','530 NOT_LOGGED_IN'),('USER x','331 Password required'),('PASS x','230 Logged in'),('RETR','501 SYNTAX_ERROR_PARAMS'),('STOR bad name','553 NAME_NOT_ALLOWED'),('LIST','503 BAD_SEQUENCE'),('MODE S','504 COMMAND_NOT_IMPLEMENTED'),('MODE B','200 OK'),('LIST','425 CANT_OPEN_DATA_CONNECTION')]:check(c.cmd(cmd)==out,'FTP '+cmd)
  def pasv(c):
   r=c.cmd('PASV');v=list(map(int,re.search(r'\((.*?)\)',r)[1].split(',')));return ('.'.join(map(str,v[:4])),v[4]*256+v[5])
  def transfer(c,cmd,payload=None,late=False):
   addr=pasv(c);d=None
   if not late:d=socket.create_connection(addr)
   check(c.cmd(cmd)=='150 Opening data connection','FTP 150 '+cmd)
   if late:d=socket.create_connection(addr)
   d.settimeout(3)
   if payload is not None:d.sendall(payload);d.close();return c.line()
   data=b''
   while True:
    v=d.recv(65536)
    if not v:break
    data+=v
   d.close();check(c.line()=='226 Transfer complete','FTP 226 '+cmd);return data
  def block(data,desc=64):return struct.pack('!BH',desc,len(data))+data
  for n in [0,1,1024,1025,2500,65535]:
   data=bytes(i%256 for i in range(n));check(transfer(c,'STOR f'+str(n),block(data),late=n%2==0)=='226 Transfer complete','STOR '+str(n));check((root/('f'+str(n))).read_bytes()==data,'STOR content');wire=transfer(c,'RETR f'+str(n),late=n%2==1);expected=b''.join(block(data[i:i+1024],64 if i+1024>=n else 0) for i in range(0,n,1024)) if n else block(b'');check(wire==expected,'RETR framing '+str(n))
  for payload in [b'\x80\0\0',block(b'partial',0),b'\0\0\x10abc']:
   (root/'old').write_bytes(b'original');check(transfer(c,'STOR old',payload)=='426 CONNECTION_CLOSED','aborted STOR');check((root/'old').read_bytes()==b'original','atomic existing STOR')
  check(c.cmd('RETR f1')=='425 CANT_OPEN_DATA_CONNECTION','fresh PASV required');pasv(c);check(c.cmd('RETR missing')=='550 FILE_NOT_FOUND','missing file')
  (root/'real.tmp.notes').write_bytes(b'visible')
  wire=transfer(c,'LIST');check(b'f65535 65535\n' in wire,'LIST content');check(b'real.tmp.notes 7\n' in wire,'legitimate tmp filename listed')
  def parallel(i):
   cc=Conn(p);cc.line();cc.cmd('USER x');cc.cmd('PASS x');cc.cmd('MODE B');data=bytes([i])*5000
   result=transfer(cc,'STOR concurrent'+str(i),block(data))
   wire=transfer(cc,'RETR concurrent'+str(i));cc.cmd('QUIT');cc.close()
   return result=='226 Transfer complete' and (root/('concurrent'+str(i))).read_bytes()==data
  with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:check(all(pool.map(parallel,range(4))),'concurrent FTP sessions')
  local=pathlib.Path(tmp)/'local';local.mkdir();data=b'\0binary\xff'*400;(local/'upload').write_bytes(data)
  r=client('ftp-client',p,'USER u\nPASS p\nMODE B\nSTOR upload\nLIST\nRETR f2500\nQUIT\n',cwd=local);check(r.returncode==0 and r.stdout.count('226 Transfer complete')==3 and (root/'upload').read_bytes()==data and (local/'f2500').read_bytes()==(root/'f2500').read_bytes(),'actual FTP client roundtrip')
  c.cmd('QUIT');c.close()
try:
 for test in [udp,chat,ftp]:
  try:test()
  except Exception as e:failures.append(test.__name__+': '+repr(e));print('ERROR',failures[-1],flush=True)
finally:
 for p in procs:p.terminate()
 for p in procs:p.wait(timeout=3)
print(f'{checks} checks; {len(failures)} failures');print('\n'.join(failures));raise SystemExit(bool(failures))
