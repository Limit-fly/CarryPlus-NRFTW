import json, os, sys, datetime, tempfile, struct, hashlib
from pathlib import Path
import zstandard as z
from hash64 import xx
base=Path(os.environ["USERPROFILE"])/"AppData/LocalLow/Moon Studios/NoRestForTheWicked/SavesPTR202611"
metadata=Path(os.environ["CARRY_GAME"]).parent/"NoRestForTheWicked_Data/il2cpp_data/Metadata/global-metadata.dat"
with metadata.open("rb") as stream:
 stream.seek(16588680)
 dictionary=stream.read(112640)
if hashlib.sha256(dictionary).hexdigest()!="dfb7c689e4c70d9be9a7dc12874bf9ae3f1e53a169fb933d15fe26baac930862":
 raise ValueError("请确认游戏为 36823")
zd=z.ZstdCompressionDict(dictionary)
def check(ok,msg='不支持的角色数据，已停止'):
 if not ok:raise ValueError(msg)
def sha(b):return hashlib.sha256(b).hexdigest()
def u(b,p):return struct.unpack_from('<I',b,p)[0]
class Save:
 def __init__(self,b):
  self.b=b
  def dec(p,a):
   check(b[p:p+8]==b'CERIMAL\x03' and u(b,p+8)==a)
   end=p+28+a+u(b,p+12)
   check(end<=len(b) and xx(b[p+28:end])==b[p+20:p+28],'存档校验不通过，请等自动保存结束后刷新')
   d=b[p+28+a:end];check(0<z.frame_content_size(d)<8000000)
   return z.ZstdDecompressor(dict_data=zd).decompress(d),end
  self.meta,i=dec(0,1942);self.i=i
  v,end=dec(i,8752);self.v=v
  check(end==len(b) and self.meta.count(b[i+20:i+28]) in (1,2))

  self.name=v[3:3+(v[2]>>3)].decode('utf8')
 def edit(self,changes,buff):
  check(not changes and buff is None)
  v=self.v
  def pack(p,raw):
   b=self.b;d=z.ZstdCompressor(dict_data=zd,write_checksum=True).compress(raw)
   payload=b[p+28:p+28+u(b,p+8)]+d
   return b[p:p+12]+struct.pack('<I',len(d))+b[p+16:p+20]+xx(payload)+payload
  tail=pack(self.i,v);meta=self.meta.replace(self.b[self.i+20:self.i+28],tail[20:28])
  buf=pack(0,meta)+tail;s=Save(buf)
  check(s.v==v and s.meta==meta,'回读验证失败')
  return buf
def atomic(path,b,guard=None):
 path.parent.mkdir(exist_ok=True,parents=True)
 with tempfile.NamedTemporaryFile(dir=path.parent,delete=False) as f:
  tmp=Path(f.name);f.write(b);f.flush();os.fsync(f.fileno())
 try:
  check(tmp.read_bytes()==b)
  if guard:guard()
  os.replace(tmp,path)
 finally:tmp.unlink(missing_ok=True)
