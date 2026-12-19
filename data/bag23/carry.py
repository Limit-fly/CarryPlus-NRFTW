import sys, time, secrets, shutil
from pathlib import Path
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root.parent/'trainer'))
from engine import Save,save_folders,check,atomic,sha,u,json,os,struct,datetime
catalog=json.loads((root/'live.json').read_text(encoding='utf8'))['items']
def locate():
 path=Path(os.environ['CARRY_FILE'])
 check(path.is_absolute() and path.resolve()==path and path.is_file() and path.parent in save_folders() and path.match('Character_*.cerimal'),'请选择 36823 角色文件')
 return path
def header(s):
 v=s.v
 offset=s.name_end+8
 # All 50 bytes belong to the appearance, including the last five.
 check(bool(s.name) and v[2]&7==2 and offset+50<len(v),'不支持的角色格式')
 return offset+50
def count(n):
 check(0<=n<=2047,'背包记录数超出支持范围')
 if n<16:return bytes([n*8+2])
 return bytes([(n%16)*8+130,n//16])
def inventory_start(s):
 v=s.v
 h=header(s)
 size=2 if v[h]&128 else 1
 check(h+size<=len(v),'背包计数不完整')
 n=(v[h]&127)>>3
 if size==2:n+=16*v[h+1]
 check(count(n)==v[h:h+size],'背包计数格式不兼容')
 return n,h+size

def record_end(v,p,i):
 msg=f'第 {i+1} 条物品结构不兼容'
 check(p+68<=len(v),msg)
 flag,tag=v[p+23:p+25]
 check((flag,tag) in ((0,0),(1,4)) or (flag==1 and tag<128 and tag&7==2),msg)
 # Each optional entry precedes the fixed tail and occupies 12 bytes.
 tail=p+12*(tag>>3)
 check(tail+68<=len(v) and v[tail+53]==1 and v[tail+62:tail+64] in (b'\0\0',b'\x01\x42'),msg)
 end=tail+(156 if v[tail+62] else 68)
 check(end<=len(v),msg)
 return end

def scan(s,*,prefix=None):
 n,p=inventory_start(s)
 v=s.v
 rows=[] if prefix is None else prefix
 for i in range(n):
  end=record_end(v,p,i)
  rows.append(v[p:end]);p=end
 check(v[p:p+3]==b'\2\2\2','背包尾部不匹配')
 return rows,p
def add(original,key,n):
 s=Save(original);rows,p=scan(s);v=s.v
 check(key in catalog and type(n)==int and 0<n<=catalog[key][2],'物品或数量不正确')
 gid=bytes.fromhex(key)
 check(not any(row[:8]==gid for row in rows),'该物品已持有，请使用原有数量修改功能')
 check(0<len(rows)<2047,'当前背包记录数暂不支持新增')
 stamps=[r[54:62] for r in rows if len(r) in (68,156)]
 check(stamps,'没有可核对的普通物品')
 stamp=max(stamps,key=lambda x:int.from_bytes(x,'little'))
 seed=secrets.randbelow(2147483646)+1
 while any(u(row,11)==seed for row in rows):seed=secrets.randbelow(2147483646)+1
 record=gid+b'\0\1\1'+struct.pack('<IIi',seed,n,-1)+bytes(30)+b'\1'+stamp+b'\0\0'+b'\xff'*4
 def compatible(r):
  if len(r)!=68 or r[19:54]!=record[19:54]:return False
  if r[8:11]==record[8:11] and r[62:]==record[62:]:return True
  # The starter soup has seed zero and a fixed quick slot. Never copy that slot.
  return (r[:10]==bytes.fromhex('3ccb2a158653570f0001') and r[10] in (0,1) and not u(r,11)
          and r[62:]==bytes.fromhex('00001a000000'))
 check(len(record)==68 and any(map(compatible,rows)),'未找到可核对的物品格式，请先拾取一种普通材料并保存')
 h=header(s)
 s.v=v[:h]+count(len(rows)+1)+v[h+len(count(len(rows))):p]+record+v[p:]
 buf=s.edit({},None)
 back=Save(buf);new,end=scan(back)
 check(new[:-1]==rows and new[-1]==record and back.v[end:]==v[p:] and back.v[:header(s)]==v[:header(s)])
 check(back.meta.replace(buf[back.i+20:back.i+28],original[s.i+20:s.i+28])==s.meta)
 return buf
def editable(rows):
 if len(rows)>=16:return {}
 ids=[r[:8].hex() for r in rows]
 return {k:u(r,15) for k,r in zip(ids,rows)
         if k in catalog and ids.count(k)==1 and len(r)==68 and r[8:10]==bytes([0,1])
         and r[10] in (0,1) and r[19:54]==bytes([255])*4+bytes(30)+bytes([1])
         and 0<u(r,15)<=catalog[k][2]}

def quantity(raw,key,n):
 s=Save(raw);rows,end=scan(s);allowed=editable(rows)
 check(key in allowed and type(n)==int and 0<n<=catalog[key][2] and n!=allowed[key],'请核对物品和目标数量')
 i=next(i for i,r in enumerate(rows) if r[:8].hex()==key)
 offset=end-sum(map(len,rows[i:]))+15
 check(u(s.v,offset)==allowed[key])
 s.v=s.v[:offset]+struct.pack('<I',n)+s.v[offset+4:]
 buf=s.edit({},None)
 back=Save(buf);after,tail=scan(back)
 check(back.v==s.v and tail==end and editable(after).get(key)==n)
 return buf

def apply(key,n,digest,replace=False):
 path=locate();raw=path.read_bytes()
 check(sha(raw)==digest,'存档有变化，请刷新')
 buf=(quantity if replace else add)(raw,key,n)
 def guard():check(locate()==path and path.read_bytes()==raw,'角色正在自动保存，已取消')
 time.sleep(1.5);guard();atomic(path,buf,guard)
 check(path.read_bytes()==buf,'回读不一致，勿重复提交')
 return dict(result=sha(buf))

def statistics(v,end):
 # The preceding sections vary with inventory and character progression.
 # Only accept a unique reward block followed by the attribute table.
 marker=struct.pack('<4I',1,1,3,6)+bytes(24)
 hits=[]
 pos=v.find(marker,end+36)
 while pos>=0:
  i=pos-36
  if (i>=end+36 and v[i-36:i-16]==bytes(20) and v[i-12:i-8]==bytes(4)
      and v[i-4:i]==bytes(4) and v[i+8:i+20]==bytes(12)
      and v[i+24:i+36]==bytes(12) and 0<u(v,i+20)<10000
      and u(v,i)<10000000 and u(v,i+4)<=99999999):
   hits.append(i)
  pos=v.find(marker,pos+1)
 if len(hits)!=1:return {}
 i=hits[0]
 return dict(saveXP=u(v,i),saveCoins=u(v,i+4))

def show(path=None):
 path=path or locate()
 raw=path.read_bytes()
 s=Save(raw)
 return full_profile(path,raw,s,*scan(s))

def full_profile(path,raw,s,rows,end):
 stats=statistics(s.v,end)
 owned={r[:8].hex() for r in rows}
 return dict(**stats,editable=editable(rows),path=str(path),name=s.name,skin=s.v[header(s)-50:header(s)].hex(),seeds=[[r[:8].hex(),u(r,11)] for r in rows],digest=sha(raw),count=len(rows),held=sorted(owned.intersection(catalog)))
def live_suffix(s,rows):
 # A single unsupported record may precede a complete, unambiguous suffix.
 # Never consume the unknown row, or use this recovery for file operations.
 n,start=inventory_start(s)
 left=n-len(rows)-1
 if left<4:return []
 v=s.v
 gap=start+sum(map(len,rows))
 matches=[]
 for offset in range(gap+68,min(gap+4097,len(v)-68*left+1)):
  if v[offset+23]>1:continue
  pos=offset
  try:
   suffix=[]
   for i in range(left):
    end=record_end(v,pos,i)
    suffix.append(v[pos:end])
    pos=end
  except ValueError:continue
  if v[pos:pos+3]!=bytes([2,2,2]):continue
  if sum(r[:8].hex() in catalog for r in suffix)<4:continue
  if matches:return []
  matches=suffix
 return matches

def discover():
 folders=save_folders()
 profiles=[];headers=[];failed=0;partial=0;recent=[]
 for folder in folders:
  for p in folder.glob('Character_*.cerimal'):
   stamp=0;state=1
   try:
    if p.resolve()!=p or not p.is_file():continue
    stamp=p.stat().st_mtime_ns
    raw=p.read_bytes()
    state=2
    s=Save(raw)
    h=header(s)
    state=3
    rows=[]
    try:
     rows,end=scan(s,prefix=rows)
    except ValueError:
     # Use confirmed identifiers only. Unknown data never goes to the writer.
     rows.extend(live_suffix(s,rows))
     if len({(r[:8],u(r,11)) for r in rows if u(r,11)})<4:raise
     profile=dict(path=str(p),name=s.name,skin=s.v[h-50:h].hex(),partial=True,
                  count=len(rows),seeds=[[r[:8].hex(),u(r,11)] for r in rows])
     partial+=1;state=4
    else:
     profile=full_profile(p,raw,s,rows,end)
     state=5
    profiles.append(profile)
   except UnicodeError:state=6;failed+=1
   except Exception:
    failed+=1
    if state==3:
     headers.append(dict(name=s.name,path=str(p),skin=s.v[h-50:h].hex(),partial=True,headerOnly=True))
   recent.append((stamp,state))
 recent.sort(reverse=True)
 latest=recent[0][1] if recent else 0
 if len(recent)>1 and recent[0][0]==recent[1][0]:latest=7
 result=dict(profiles=profiles,headers=headers,folders=len(folders),failed=failed,partial=partial,latest=latest)
 if not profiles:
  result['error']='没有可用的本地版本目录' if not folders else ('角色文件解析失败' if failed else '版本目录中没有角色文件')
 return result

def manual(cmd):
 p=locate()
 raw=p.read_bytes()
 current=Save(raw)
 identity='/'.join(p.parts[-4:])
 check(current.name==cmd['name'] and current.v[header(current)-50:header(current)].hex()==cmd['skin'],'角色已变化，请重新识别')
 dst=Path(os.environ['LOCALAPPDATA'])/'CarryPlus'/'manual'/p.parent.parent.parent.name/p.parent.parent.name/p.parent.name/(p.stem+'.snapshot')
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
  elif x.get("action")=="quantity" and x.get('mainmenu') is True:result=apply(x['key'],x['amount'],x['digest'],True)
  else:raise ValueError("无效操作")
 except Exception as e:result=dict(error=str(e) or type(e).__name__)
 sys.stdout.buffer.write(json.dumps(result).encode())

