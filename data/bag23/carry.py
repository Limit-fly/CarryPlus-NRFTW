import sys, time, secrets, shutil
from pathlib import Path
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root.parent/'trainer'))
from engine import Save,base,check,atomic,sha,u,json,os,struct,datetime
catalog=json.loads((root/'live.json').read_text(encoding='utf8'))['items']
def locate():
 path=Path(os.environ['CARRY_FILE'])
 check(path.is_absolute() and path.resolve()==path and path.is_file() and path.parent.parent.parent==base and path.parent.parent.name.isdigit() and path.parent.name=='36823' and path.match('Character_*.cerimal'),'请选择 36823 角色文件')
 return path
def header(s):
 v=s.v
 offset=3+(v[2]>>3)+8
 check(bool(s.name) and v[2]&7==2 and v[offset+45:offset+50]==bytes.fromhex('dc00000000'),'不支持的角色格式')
 return offset+50
def count(n):
 check(16<=n<=2047)
 return bytes([(n%16)*8+130,n//16])
def scan(s):
 v=s.v
 h=header(s)
 n=(v[h]-130)//8+16*v[h+1]
 check(count(n)==v[h:h+2])
 p=h+2;rows=[]
 for i in range(n):
  check(p+68<=len(v) and v[p+53]==1 and v[p+62:p+64] in (b'\0\0',b'\x01\x42'),'未知物品结构，未写入')
  end=p+(156 if v[p+62] else 68)
  rows.append(v[p:end]);p=end
 check(v[p:p+3]==b'\2\2\2','背包尾部不匹配')
 return rows,p
def add(original,key,n):
 s=Save(original);rows,p=scan(s);v=s.v
 check(key in catalog and type(n)==int and 0<n<=catalog[key][2],'物品或数量不正确')
 gid=bytes.fromhex(key)
 check(not any(row[:8]==gid for row in rows),'该物品已持有，请使用原有数量修改功能')
 check(len(rows)<2047)
 stamp=max(r[54:62] for r in rows) if len(set(r[54:62] for r in rows))==1 else max((r[54:62] for r in rows),key=lambda x:int.from_bytes(x,'little'))
 seed=secrets.randbelow(2147483646)+1
 while any(u(row,11)==seed for row in rows):seed=secrets.randbelow(2147483646)+1
 record=gid+b'\0\1\1'+struct.pack('<IIi',seed,n,-1)+bytes(30)+b'\1'+stamp+b'\0\0'+b'\xff'*4
 check(len(record)==68 and any(r[8:11]==record[8:11] and r[19:54]==record[19:54] and r[62:]==record[62:] for r in rows))
 s.v=v[:header(s)]+count(len(rows)+1)+v[header(s)+2:p]+record+v[p:]
 buf=s.edit({},None)
 back=Save(buf);new,end=scan(back)
 check(new[:-1]==rows and new[-1]==record and back.v[end:]==v[p:] and back.v[:header(s)]==v[:header(s)])
 check(back.meta.replace(buf[back.i+20:back.i+28],original[s.i+20:s.i+28])==s.meta)
 return buf
def apply(key,n,digest):
 path=locate();raw=path.read_bytes()
 check(sha(raw)==digest,'存档有变化，请刷新')
 buf=add(raw,key,n)
 def guard():check(locate()==path and path.read_bytes()==raw,'角色正在自动保存，已取消')
 time.sleep(1.5);guard();atomic(path,buf,guard)
 check(path.read_bytes()==buf,'回读不一致，勿重复提交')
 return dict(result=sha(buf))

def show(path=None):
 path=path or locate()
 raw=path.read_bytes()
 s=Save(raw);rows,end=scan(s)
 # The optional statistics block is only recognized for the tested layout.
 v=s.v;i=end+6827;stats={}
 if (len(v)>=i+48 and v[i-16:i-8]==bytes.fromhex('70006c0000000000')
     and v[i+8:i+20]==bytes(12) and u(v,i+20)==1
     and u(v,i)<10000000 and u(v,i+4)<=99999999):
  stats={'saveXP':u(v,i),'saveCoins':u(v,i+4)}
 owned={r[:8].hex() for r in rows}
 return dict(**stats,path=str(path),name=s.name,skin=s.v[header(s)-50:header(s)].hex(),seeds=[[r[:8].hex(),u(r,11)] for r in rows if r[:8].hex() in catalog],digest=sha(raw),count=len(rows),held=sorted(owned.intersection(catalog)))
def discover():
 profiles=[]
 for p in base.glob('*/36823/Character_*.cerimal'):
  if not p.parent.parent.name.isdigit() or p.resolve()!=p or not p.is_file():continue
  try:profiles.append(show(p))
  except Exception:continue
 return dict(profiles=profiles)

def manual(cmd):
 p=locate()
 raw=p.read_bytes()
 current=Save(raw)
 identity='/'.join(p.parts[-3:])
 check(current.name==cmd['name'] and current.v[header(current)-50:header(current)].hex()==cmd['skin'],'角色已变化，请重新识别')
 dst=Path(os.environ['LOCALAPPDATA'])/'CarryPlus'/'manual'/p.parent.parent.name/p.parent.name/(p.stem+'.snapshot')
 check(dst.resolve()==dst,'备份路径异常')
 def load():
  payload=dst.read_bytes()
  meta,data=payload.split(b'\n',1)
  check(meta==identity.encode()+b':'+sha(data).encode(),'备份损坏或角色不匹配')
  saved=Save(data)
  check(saved.name==current.name and saved.v[header(saved)-50:header(saved)]==current.v[header(current)-50:header(current)],'备份与角色不符')
  return data
 def guard():
  check(locate()==p and p.read_bytes()==raw,'角色正在保存，请稍后重试')
 def status():
  return dict(exists=dst.exists(),digest=sha(raw),stamp=datetime.datetime.fromtimestamp(dst.stat().st_mtime).strftime('%Y-%m-%d %H:%M:%S') if dst.exists() else '')
 if cmd['action']=='status':
  info=status()
  try:info['snapshot']=sha(load())
  except (ValueError,OSError,IndexError,struct.error):info['snapshot']=''
  return info
 check(sha(raw)==cmd['digest'],'存档已变化，请重新确认')
 if cmd['action']=='backup':
  check(not dst.exists() or cmd.get('overwrite') is True,'已有手动备份，请确认覆盖')
  atomic(dst,identity.encode()+b':'+sha(raw).encode()+b'\n'+raw,guard)
  check(load()==raw,'备份回读失败')
 else:
  check(cmd['action']=='restore' and cmd.get('mainmenu') is True and dst.is_file(),'没有手动备份或未返回主菜单')
  data=load()
  check(sha(data)==cmd.get('snapshot'),'备份已变化，请重新确认')
  time.sleep(1);guard();atomic(p,data,guard)
  check(p.read_bytes()==data,'恢复回读失败')
 return dict(snapshot=sha(load()),stamp=status()['stamp'])

if __name__=='__main__':
 try:
  x=json.loads(sys.stdin.buffer.read().decode('utf8'))
  if x.get("action")=="read":result=show()
  elif x.get('action')=='discover':result=discover()
  elif x.get('action') in ('status','backup','restore'):result=manual(x)
  elif x.get("action")=="add" and x.get('mainmenu') is True:result=apply(x['key'],x['amount'],x['digest'])
  else:raise ValueError("无效操作")
 except Exception as e:result=dict(error=str(e) or type(e).__name__)
 sys.stdout.buffer.write(json.dumps(result).encode())

