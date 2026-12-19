import struct
def xx(v):
 a,b,c,d,e=11400714785074694791,14029467366897019727,1609587929392839161,9650029242287828579,2870177450012600261
 m=2**64-1
 def rot(x,k):return ((x<<k)|((x&m)>>(64-k)))&m
 def r(x,y):return rot(x+y*b,31)*a&m
 n=len(v)
 s=e
 if n>=32:
  h=[a+b,b,0,-a]
  while len(v)>=32:
   h=list(map(r,h,struct.unpack('<4Q',v[:32])));v=v[32:]
  s=sum(rot(x,k) for x,k in zip(h,[1,7,12,18]))
  for x in h:s=((s^r(0,x))*a+d)&m
 s=(s+n)&m
 while len(v)>=8:
  s=(rot(s^r(0,int.from_bytes(v[:8],'little')),27)*a+d)&m;v=v[8:]
 if len(v)>=4:s=(rot(s^(int.from_bytes(v[:4],'little')*a),23)*b+c)&m;v=v[4:]
 for x in v:s=rot(s^(x*e),11)*a&m
 s=(s^(s>>33))*b&m;s=(s^(s>>29))*c&m
 return (s^(s>>32)).to_bytes(8,'little')
assert xx(b'')[::-1].hex()=='ef46db3751d8e999'
