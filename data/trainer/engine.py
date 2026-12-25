import json, os, sys, datetime, tempfile, struct, hashlib
from pathlib import Path
import zstandard as z
from hash64 import xx
import re
game=Path(os.environ['CARRY_GAME'])
data=game.parent/'NoRestForTheWicked_Data'
metadata=data/'il2cpp_data/Metadata/global-metadata.dat'
def resolve_root():
 if game.name.lower()!='norestforthewicked.exe' or not game.is_file():
  raise ValueError('无法核对运行中的游戏程序')
 version=json.loads((data/'StreamingAssets/build_version.json').read_text('utf-8-sig'))['BuildID']
 config=json.loads((data/'StreamingAssets/build-meta.json').read_text('utf-8-sig'))
 if version not in (36823,36880,37081) or str(version)!=config['TeamCityBuildId'] or config['Config']['PtrBuild'] is not True:
  raise ValueError('运行版本不支持，未读取其他版本的存档')
 # Unity metadata v39 stores a string literal offset table and its UTF-8 payload.
 with metadata.open('rb') as f:
  magic,fmt,off,size,count,start,length,n=struct.unpack('<8I',f.read(32))
  if (magic,fmt)!=(0xfab11baf,39) or count!=n+1 or size!=count*4 or not 0<size<4000000 or not 0<length<16000000:
   raise ValueError('无法识别存档目录表')
  f.seek(off);indices=struct.unpack('<%dI'%count,f.read(size))
  f.seek(start);pool=f.read(length)
 names={pool[a:b] for a,b in zip(indices,indices[1:]) if 8<=b-a<=20 and pool.startswith(b'SavesPTR',a)}
 names={name.decode('ascii') for name in names if re.fullmatch(rb'SavesPTR[0-9]+',name)}
 if len(names)!=1:raise ValueError('游戏中的存档目录不唯一，已停止')
 return Path(os.environ['USERPROFILE'])/'AppData/LocalLow/Moon Studios/NoRestForTheWicked'/names.pop(),str(version)
base,build=resolve_root()
def save_folders():
 # Only consider the running build's local root. Never follow redirected profiles.
 if not base.is_dir() or base.resolve()!=base:return []
 folders=[]
 for parent in [base,*base.iterdir()]:
  folder=parent/build
  try:
   if folder.is_dir() and folder.resolve()==folder:folders.append(folder)
  except (OSError,RuntimeError):continue
 return folders
with metadata.open("rb") as stream:
 stream.seek({'36823':16588680,'36880':16639288,'37081':16694712}[build])
 dictionary=stream.read(112640)
if hashlib.sha256(dictionary).hexdigest()!="dfb7c689e4c70d9be9a7dc12874bf9ae3f1e53a169fb933d15fe26baac930862":
 raise ValueError("存档字典不匹配，请检查 37081、36880 或 36823 游戏文件")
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

  # Tagged byte length, not the number of Unicode characters.
  check(len(v)>=4 and v[2]&7==2,'角色名称格式不兼容')
  start=3
  length=(v[2]&127)>>3
  if v[2]&128:
   check(0<v[3]<128,'角色名称长度不兼容')
   length+=v[3]*16
   start+=1
  self.name_end=start+length
  check(0<length and self.name_end+58<len(v),'角色名称不完整')
  self.name=v[start:self.name_end].decode('utf8')
  check(not any(ord(ch)<32 for ch in self.name),'角色名称含控制字符')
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
