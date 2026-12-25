#define NOMINMAX
#include <QtWidgets>
#include <QtConcurrent>
#include <windows.h>
#include <tlhelp32.h>
#include <map>
#include <vector>
#include <atomic>
#include <thread>
using U=quint64;
using I=quint32;
using namespace std;
template<class T> T get(const char*p){T x;memcpy(&x,p,sizeof x);return x;}
U q(const char*p){return get<U>(p);}
I d(const char*p){return get<I>(p);}
QString hexloc(U p){return "0x"+QString::number(p,16).toUpper();}
struct Material{QString name,cat;int cap;QString eng={};bool extra=false,locked=false,hidden=false;};
struct Profile{QString name;QByteArray skin;QMultiMap<U,I> seeds;int required=4;};
struct Hero{U a,time;bool touched=false;};
struct Entry{U id,loc;I seed,n;};
struct Bag{U owner,anchor;U first=0,limit=~U(0);};
struct Stack{U id;I seed;bool operator<(const Stack&o)const{return tie(id,seed)<tie(o.id,o.seed);}};
struct Row{U id;I seed;int count;QList<U> locations;};
struct Group{QList<Row> rows;int total=0;};
struct Sample{map<U,Group> groups;int copies=0;};
struct Plan{int goal,extra;};
Plan plan(int prev,int cur,int cap,int rate){int n=min(cap-cur,max(0,cur-prev)*(rate-1));return {cur+n,n};}
// Session-local structure bases. None of these addresses survive a relink.
namespace Layout {
 constexpr U WalletBalance=36, SlotQuantity=44, LegacyStride=440, Ptr81Stride=504, SlotItem=48;
}
struct Wallet{U owner=0,hidden=0;QList<U> bases;};
bool coinShape(const char*p){
 return q(p-24)==0&&q(p-16)==0&&q(p-8)>>60==8&&I(q(p-8))>0&&I(q(p-8))<1000000&&q(p-8)!=q(p)&&q(p)>>60==8&&I(q(p))&&I(q(p))<1000000&&d(p+8)<10000000&&d(p+12)<=99999999&&!q(p+16)&&!q(p+24);
}
using WalletSet=map<pair<U,U>,QList<U>>;
Wallet chooseWallet(const WalletSet& sets,U owner){
 Wallet w;
 for(auto &[key,loc]:sets)if(key.first==owner&&loc.size()>=4&&loc.size()<=20){
  if(!w.bases.isEmpty())return {};
  w={key.first,key.second,loc};
 }
 return w;
}
int amountOf(int g,int s,int c){return g*10000+s*100+c;}
QString price(int c){return QString("%1 金 %2 银 %3 铜").arg(c/10000).arg(c/100%100).arg(c%100);}
static QJsonObject selected;
static QJsonObject carryCall(QJsonObject cmd){
 QProcess p;
 auto base=QCoreApplication::applicationDirPath()+"/data/bag23";
 p.setWorkingDirectory(base);
 p.start(QCoreApplication::applicationDirPath()+"/runtime/python.exe",{"-I","-B","-X","utf8",base+"/carry.py"});
 if(!p.waitForStarted(3000))return {{"error","无法启动内置运行环境，请完整解压工具包"}};
 p.write(QJsonDocument(cmd).toJson(QJsonDocument::Compact));p.closeWriteChannel();
 if(!p.waitForFinished(15000)){p.kill();p.waitForFinished();return {{"error","回读超时，请重新查看角色文件，勿重复提交"}};}
 auto result=QJsonDocument::fromJson(p.readAllStandardOutput()).object();
 if(result.isEmpty()&&cmd["action"]=="discover"){
  auto err=p.readAllStandardError();
  if(err.contains("ModuleNotFoundError"))return {{"error","运行组件缺失，请重新完整解压"}};
  if(err.contains("36823")||err.contains("运行版本不支持"))return {{"error","游戏构建不兼容，仅支持 37081、36880、36823"}};
  if(err.contains("PermissionError"))return {{"error","读取游戏文件权限不足"}};
  if(err.contains("FileNotFoundError"))return {{"error","找不到游戏配置文件"}};
  return {{"error","存档读取组件启动失败"}};
 }
 if(result.isEmpty())return {{"error","未取得有效结果，勿重复提交。"+QString::fromUtf8(p.readAllStandardError()).right(240)}};
 return result;
}
struct Live{
 // Each slot ends with its owner and creation timestamp. Bind the stride on every new connection.
 U slotStride=Layout::LegacyStride;
 QJsonObject matched;
 atomic<bool> direct{false},liveItems{false},xpDetected{false},walletDetected{false};
 bool ownerValid()const{
  U id=alternateOwner;
  return id&&resolveOwner(id);
 }
 // Only clocks in the same simulation window as enableXP participate.
 // An older snapshot may retain the last rate until the next save.
 bool activeXPFrame(const Hero &r)const{
  return r.time && latest<=r.time+65536;
 }
 bool xpReady()const{
  if(heroes.size()<3||!ownerValid())return false;
  int active=0;
  for(const auto &r:heroes){
   if(!activeXPFrame(r))continue;
   U rate=0;
   if(!rd(r.a-88,&rate,8)||rate!=65536)return false;
   ++active;
  }
  return active>=3;
 }
 Wallet wallet;
 bool readCoin(U base,int &result)const{
  char v[56];if(!rd(base,v,56)||!coinShape(v+24)||q(v+24)!=wallet.owner||q(v+16)!=wallet.hidden)return false;
  result=int(d(v+Layout::WalletBalance));return true;
 }
 int balance()const{
  if(wallet.bases.size()<4||wallet.owner!=alternateOwner||!ownerValid()||!alive())return -1;
  int total=-1;
  for(U base:wallet.bases){int n;if(!readCoin(base,n)||(total>=0&&total!=n))return -1;total=n;}
  return total;
 }
 int changeCoins(int before,int after){
  if(before<0||after<1||after>99999999||after==before||balance()!=before||!heartbeat(true)||balance()!=before)return 0;
  bool keep=wh!=nullptr;if(!writable())return 0;
  // A simulation frame can copy its old balance back while other frames update.
  // Only reconcile these two observed values, and stop on a different owner/value.
  const auto bases=wallet.bases;
  bool wrote=false;
  auto sync=[&](int from,int to){
   for(int pass=0;pass<4;++pass){
    if(pass)Sleep(17);
    if(!alive()||wallet.owner!=alternateOwner||!ownerValid())return false;
    for(U base:bases){
     int v;
     if(!readCoin(base,v)||(v!=from&&v!=to))return false;
    }
    for(U base:bases){
     int v;
     if(!readCoin(base,v))return false;
     if(v==to&&wrote)continue;
     if(v!=from)return false;
     SIZE_T bytes=0;
     if(!WriteProcessMemory(wh,(void*)(base+Layout::WalletBalance),&to,4,&bytes)||bytes!=4)return false;
     wrote=true;
    }
    if(balance()==to){Sleep(18);if(balance()==to)return true;}
   }
   return false;
  };
  int n=0;
  if(sync(before,after))n=int(bases.size());
  else if(wrote&&!sync(after,before))n=-1;
  if(!keep)closeWrite();
  return n;
 }

 HANDLE h=nullptr,wh=nullptr;
 DWORD pid=0;
 QHash<U,Material> items;
 Profile who;
 QList<Hero> heroes;
 QList<Bag> bags;
 QString error;
 int matching=0;
 int verified=0;
 U latest=0;
 atomic<int> matchesFound{0},bagPages{0},bagCopies{0},timestamps{0},classPages{0},anchors{0};
 atomic<bool> inventoryOnly{false};
 atomic<int> partial{0},recent{0},issue{0};
 atomic<int> candidatesFound{0},moving{0},activeCount{0},blocksMissed{0};
 atomic<int> progress{0},folders{0},parsed{0},failed{0};
 atomic<bool> cancel{false};
 ~Live(){closeWrite();if(h)CloseHandle(h);}
 void closeWrite(){if(wh)CloseHandle(wh);wh=nullptr;}
 bool alive()const{return h&&WaitForSingleObject(h,0)==WAIT_TIMEOUT;}
 bool rd(U a,void*p,size_t n)const{SIZE_T z=0;return ReadProcessMemory(h,(LPCVOID)a,p,n,&z)&&z==n;}
 bool writable(){
  if(wh)return true;
  if(!alive())return false;
  wh=OpenProcess(PROCESS_VM_WRITE|PROCESS_VM_OPERATION,FALSE,pid);
  if(!alive())closeWrite();
  return wh;
 }
 bool xp(Hero &r,U from,U to){
  U owner=0;
  const U expected=alternateOwner?alternateOwner:(bags.empty()?0:bags.first().owner);
  if(!expected||!rd(r.a-3248,&owner,8)||owner!=expected)return false;
  char v[156];if(!wh||!alive()||!rd(r.a-88,v,sizeof v)||memcmp(v+88,who.skin.constData(),50)||q(v)!=from||!q(v+56))return false;
  if(from!=65536&&(!r.touched||to!=65536))return false;
  if(to<65536||to>655360||to%65536)return false;
  SIZE_T z=0;
  if(!WriteProcessMemory(wh,(void*)(r.a-88),&to,8,&z)||z!=8)return false;
  r.touched=to!=65536;return true;
 }
 #include "Insight.inc"
 bool enableXP(int rate){
  if(rate==1)return true;
  if(inventoryOnly)return false;
  if(rate!=2&&rate!=3&&rate!=5&&rate!=10)return false;
  const U target=65536ull*rate;
  QList<Hero*> active;
  // Preflight before changing any simulation frame. Never claim an existing multiplier.
  for(auto &r:heroes){
   if(!activeXPFrame(r))continue;
   char v[156];
   if(!rd(r.a-88,v,sizeof v)||memcmp(v+88,who.skin.constData(),50)||!q(v+56))return false;
   if(q(v)!=65536&&(!r.touched||q(v)!=target))return false;
   active<<&r;
  }
  if(active.size()<3||!writable())return false;
  for(auto r:active)r->touched=true;
  return syncXP(active,65536,target)==0;
 }
 // A simulation update can copy an older frame over a completed write.
 int syncXP(const QList<Hero*>& frames,U from,U to){
  int pending=frames.size();
  for(int pass=0;pending&&pass<4;++pass){
   if(pass)Sleep(17);
   for(auto r:frames){
    U v=0;
    if(rd(r->a-88,&v,8)&&v==from){r->touched=true;xp(*r,from,to);}
   }
   pending=0;
   for(auto r:frames){
    char v[156];
    bool ok=rd(r->a-88,v,sizeof v)&&!memcmp(v+88,who.skin.constData(),50)&&q(v+56)&&q(v)==to;
    if(to==65536)r->touched=!ok;
    if(!ok)++pending;
   }
  }
  return pending;
 }
 int resetXP(int rate){
  QList<Hero*> frames;
  if(wh&&alive())for(auto &r:heroes)if(r.touched)frames<<&r;
  int failed=syncXP(frames,65536ull*rate,65536);
  closeWrite();return failed;
 }
 bool matches(const Row&r,U base,I count){
  char v[Layout::Ptr81Stride];U current=alternateOwner;
  return wh&&alive()&&!bags.empty()&&resolveOwner(current)&&current==bags.first().owner
    &&!items.value(r.id).locked&&rd(base+Layout::SlotQuantity-8,v,slotStride-Layout::SlotQuantity+16)
    &&q(v+slotStride-Layout::SlotQuantity+8)==current&&q(v+12)==r.id&&d(v)==r.seed&&d(v+4)<=1&&d(v+8)==count;
 }
 bool put(const Row&r,U base,I goal){
  const U addr=base+Layout::SlotQuantity;
  if(goal<1||goal==I(r.count)||goal>I(items.value(r.id).cap)||!matches(r,base,r.count))return false;
  SIZE_T n=0;return WriteProcessMemory(wh,(void*)addr,&goal,4,&n)&&n==4;
 }
 // Alternative to the fixed tick test: require two advancing intervals
 // and a unique entity corroborated by inventory and component pages.
 atomic<int> corroborated{0};
 U alternateOwner=0;
 struct Observation{U addr,owner,first,second,last;};
 static U verifyGroup(const vector<Observation>& observations,QList<Hero>& group){
  group.clear();U owner=0,oldest=0,newest=0;QSet<U> used;
  for(const auto &o:observations){
   if(!o.owner||!o.first||o.second<=o.first||o.last<=o.second||
      o.second-o.first>=65536*4||o.last-o.second>=65536*4)continue;
   if((owner&&owner!=o.owner)||used.contains(o.addr))return 0;
   owner=o.owner;used.insert(o.addr);
   oldest=oldest?min(oldest,o.last):o.last;newest=max(newest,o.last);
   group<<Hero{o.addr,o.last};
  }
  return group.size()>=3&&group.size()<=20&&newest-oldest<65536?owner:0;
 }
 // All active replicas must identify one entity before inventory matching.
 bool resolveOwner(U &owner)const{
  if(heroes.isEmpty())return false;
  for(auto &hero:heroes){
   U id=0;
   if(!rd(hero.a-3248,&id,8)||!id||(owner&&owner!=id))return false;
   owner=id;
  }
  return true;
 }
 static QList<QJsonObject> matchingProfiles(const QList<QJsonObject>& pool,const QSet<QPair<U,I>>& live){
  QList<QJsonObject> consistent;
  for(const auto &candidate:pool){
   QSet<QPair<U,I>> overlap;
   for(auto value:candidate["seeds"].toArray()){
    auto rec=value.toArray();auto bytes=QByteArray::fromHex(rec[0].toString().toLatin1());
    if(bytes.size()!=8)continue;
    QPair<U,I> key{q(bytes.constData()),I(rec[1].toInteger())};
    if(key.second&&live.contains(key))overlap.insert(key);
   }
   if(overlap.size()>=4)consistent<<candidate;
  }
  return consistent;
 }
 // A partial save without class pages can only confirm inventory.
 // Demand four different seeded stacks with a quorum in the same layout.
 int confirmedStacks(const Sample& view)const{
  if(view.copies<4)return 0;
  QSet<QPair<U,I>> found;
  for(const auto &[id,g]:view.groups)for(const auto &row:g.rows){
   if(row.id!=id||!row.seed||!who.seeds.contains(id,row.seed))continue;
   QSet<U> unique(row.locations.begin(),row.locations.end());
   if(unique.size()>=4&&unique.size()*3>=view.copies*2)found.insert({id,row.seed});
  }
  return int(found.size());
 }
 bool checkPartial(bool fallback,const Sample& view){
  U owner=alternateOwner;
  if(!owner||bags.empty()||!resolveOwner(owner)||bags.first().owner!=owner||
     (insight.owner&&insight.owner!=owner)){
   error="角色与背包归属不一致，请重新识别。";return false;
  }
  if(insight.owner==owner&&insight.classes.size()>=8)return true;
  if(fallback){error="备用匹配缺少职业归属验证";return false;}
  anchors=confirmedStacks(view);
  if(anchors<4){error="独立背包验证缺少四组一致物品";return false;}
  inventoryOnly=true;return true;
 }
 void loadCatalog(){
  QFile f(":/live.json");if(!f.open(QFile::ReadOnly)){error="配置错误";return;}auto config=QJsonDocument::fromJson(f.readAll()).object();
  auto list=config["items"].toObject();for(auto k:list.keys()){auto a=list[k].toArray();items.insert(q(QByteArray::fromHex(k.toLatin1())),{a[0].toString(),a[1].toString(),a[2].toInt(),a[3].toString(),a.size()>4&&a[4].toBool()});}
  QFile more(":/readonly.json");
  if(more.open(QFile::ReadOnly)){
   const auto data=QJsonDocument::fromJson(more.readAll()).object();
   for(auto i=data.begin();i!=data.end();++i){
    auto key=QByteArray::fromHex(i.key().toLatin1());auto v=i.value().toArray();
    if(key.size()==8&&!items.contains(q(key)))items.insert(q(key),{v[0].toString(),"其他（只读）",9999,v[1].toString(),false,true,v.size()>2&&v.at(2).toBool()});
   }
  }
 }
 void locate(int idx){
  loadCatalog();if(!error.isEmpty())return;
  matched={};QJsonArray profiles;
  if(idx)profiles.append(selected);
  else{
   auto result=carryCall({{"action","discover"}});
   profiles=result["profiles"].toArray();
   issue=result["issue"].toInt();partial=result["partial"].toInt();recent=result["latest"].toInt();
   folders=result["folders"].toInt();parsed=profiles.size();failed=result["failed"].toInt();
   for(auto header:result["headers"].toArray())profiles.append(header);
   if(profiles.isEmpty())error=result["error"].toString("未找到兼容角色");
  }
  progress=8;
  HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
  PROCESSENTRY32W e{};e.dwSize=sizeof e;
  if(snap!=INVALID_HANDLE_VALUE){
   if(Process32FirstW(snap,&e))do{if(!_wcsicmp(e.szExeFile,L"NoRestForTheWicked.exe")){if(pid){pid=0;break;}pid=e.th32ProcessID;}}while(Process32NextW(snap,&e));
   CloseHandle(snap);
  }
  if(!pid||(h=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ|SYNCHRONIZE,FALSE,pid))==nullptr){error="未找到唯一可读的游戏进程，请先进入国度。";return;}
  wchar_t exe[2048];DWORD len=2048;
  if(!QueryFullProcessImageNameW(h,0,exe,&len)){error="无法核对游戏路径";return;}
  QString root=QFileInfo(QString::fromWCharArray(exe,len)).absolutePath()+"/";
  progress=12;
  auto hash=[&](QString path){QFile z(root+path);QCryptographicHash hash(QCryptographicHash::Sha256);if(z.open(QFile::ReadOnly)&&hash.addData(&z))return hash.result().toHex();return QByteArray();};
  const auto metaHash=hash("NoRestForTheWicked_Data/il2cpp_data/Metadata/global-metadata.dat");
  const auto dllHash=hash("GameAssembly.dll");
  const bool build23=metaHash=="2d54263605e631c8cb27051286b7f6d06c18bd0a561aab0cb836bc75d33f4ab9" && dllHash=="e965622d946db12b7b69bfdb295d9d7249c75536ec38ac9a08a1bbdbf2280742";
  const bool build80=metaHash=="d73fde46b529f558e1a3b22670aac17bcb72fa29a5d81c9a98aa08638eceb606" && dllHash=="8cc741e834bc9886b509297ed86d856b847f3d7fd66f05b022fc8c870d2eb211";
  const bool build81=metaHash=="62a145c01b4651dfd9608797edb678d2df62a6d844647f76dd20664838ee196c" && dllHash=="809ff59fab636058a60ecc32caaa53d457a9d3656e2a78e19d616868953d0a08";
  if(!build23 && !build80 && !build81){error="版本不匹配，仅支持兼容的 37081、36880、36823 构建。";return;}
  slotStride=build81?Layout::Ptr81Stride:Layout::LegacyStride;
  progress=18;
  vector<pair<U,U>> regions;U sum=0;
  MEMORY_BASIC_INFORMATION m{};
  for(U p=0;VirtualQueryEx(h,(void*)p,&m,sizeof m);){
   U a=U(m.BaseAddress),n=m.RegionSize;p=a+n;
   if(m.Type==MEM_PRIVATE&&m.State==MEM_COMMIT&&m.Protect==PAGE_READWRITE&&n>=0x100000){regions.push_back({a,n});sum+=n;}
  }
  map<QByteArray,QList<QJsonObject>> bySkin;
  vector<U> masks;
  for(auto item:profiles){
   auto profile=item.toObject();auto skin=QByteArray::fromHex(profile["skin"].toString().toLatin1());
   if(skin.size()!=50||profile["name"].toString().isEmpty())continue;
   bySkin[skin]<<profile;masks.push_back(q(skin.constData()+16));
  }
  QString fileIssue=error;error.clear();
  progress=20;
  sort(masks.begin(),masks.end());masks.erase(unique(masks.begin(),masks.end()),masks.end());
  // Each reader owns a contiguous slice. Merge in address order before
  // checking live clocks, owner identity and uniqueness across the full scan.
  struct Slice {
   map<U,QByteArray> fingerprints;
   QList<U> exact;
   WalletSet candidates;
   vector<Hero> cand;
   map<U,vector<U>> owners,heads;
   vector<Observation> observed;
  };
  struct Block{U a,n,off;};
  constexpr U block=1024*1024;
  vector<Block> jobs;
  for(auto [a,n]:regions)for(U off=0;off<n;off+=block)jobs.push_back({a,n,off});
  int workers=min(3,max(1,QThread::idealThreadCount()/3));
  vector<Slice> slices(workers);
  atomic<U> done{0};atomic<bool> excess{false},aborted{false};
  auto scanPart=[&](int worker){
   auto &[fingerprints,exact,candidates,cand,owners,heads,observed]=slices[worker];
   vector<char> b(block+3400);
   for(size_t index=jobs.size()*worker/workers;index<jobs.size()*(worker+1)/workers;++index){
    if(cancel||aborted||excess||!alive()){aborted=true;return;}
    auto [a,n,off]=jobs[index];
   U z=min(n-off,block+3400);
   if(rd(a+off,b.data(),z)){
    for(U i=0;i<min(z,block);i+=8){
     const char*p=b.data()+i;U val=q(p);
     if(val>>60==8&&I(val)&&I(val)<1000000&&i+3298<=z&&
        q(p+3216)>=1092&&q(p+3216)<(1ull<<48)&&q(p+3160)>=65536&&q(p+3160)<=65536*100ull&&
        q(p+3192)>=16384&&q(p+3192)<=262144&&(q(p+3248)||q(p+3256)||q(p+3264))){
      if(observed.size()<8192)observed.push_back({a+off+i+3248,val,q(p+3216),0,0});
     }
     if(!masks.empty()&&(val==masks.front()||(masks.size()>1&&binary_search(masks.begin()+1,masks.end(),val)))&&i+40<z&&
        (i<16||bySkin.count(QByteArray::fromRawData(p-16,50)))){
      // A common mask (including zero) must not trigger a system call for every word.
      U addr=a+off+i-16;char tmp[156];
      if(rd(addr-88,tmp,sizeof tmp)&&q(tmp+56)>0){
       QByteArray fingerprint(tmp+88,50);
       if(bySkin.count(fingerprint)){
        if(exact.size()>=2048){excess=true;return;}
        exact<<addr;fingerprints[addr]=fingerprint;
        if(q(tmp+32)<=262144)cand.push_back({addr,q(tmp+56)});
       }
      }
     }
     if(!(i%64)&&val>>60==8&&I(val)>0&&I(val)<1000000&&(i+1312>z||classPage(p)||statPage(p)))heads[val].push_back(a+off+i);
     if(val>>60==8&&i>=24&&i+32<=z&&coinShape(p))candidates[{val,q(p-8)}].append(a+off+i-24);
     if(i+slotStride+8>z||!d(p+44)||d(p+44)>9999||d(p+40)>1)continue;
     val=q(p+slotStride);
     if(val>>60!=8||I(val)>1000000||!I(val)||!items.contains(q(p+48)))continue;
     owners[val].push_back(a+off+i+48);
    }
   }
   else ++blocksMissed;
    U count=min(n-off,block);
    int percent=20+int((done.fetch_add(count)+count)*65/max<U>(1,sum));
    int last=progress.load();
    while(last<percent&&!progress.compare_exchange_weak(last,percent)){}
   }
  };
  vector<thread> pool;
  for(int i=1;i<workers;i++){
   try{pool.emplace_back(scanPart,i);}catch(const system_error&){scanPart(i);}
  }
  scanPart(0);for(auto &t:pool)t.join();
  auto &fingerprints=slices.front().fingerprints;
  auto &exact=slices.front().exact;
  auto &candidates=slices.front().candidates;
  auto &cand=slices.front().cand;
  auto &owners=slices.front().owners;
  auto &heads=slices.front().heads;
  auto &observed=slices.front().observed;
  for(int i=1;i<workers;i++){
   auto &v=slices[i];fingerprints.merge(v.fingerprints);exact.append(v.exact);
   cand.insert(cand.end(),v.cand.begin(),v.cand.end());
   observed.insert(observed.end(),v.observed.begin(),v.observed.end());
   for(auto &[key,loc]:v.candidates)candidates[key].append(loc);
   for(auto &[key,loc]:v.owners)owners[key].insert(owners[key].end(),loc.begin(),loc.end());
   for(auto &[key,loc]:v.heads)heads[key].insert(heads[key].end(),loc.begin(),loc.end());
  }
  if(excess||exact.size()>2048){error="角色特征匹配过多";return;}
  if(aborted||cancel||!alive()){error="扫描中止";return;}
  progress=86;
  candidatesFound=int(masks.empty()?observed.size():cand.size());
  if(!observed.empty()&&observed.size()<8192){
   auto readClock=[&](Observation &o)->U{
    U current=0,t=0;
    if(!rd(o.addr-3248,&current,8)||current!=o.owner||!rd(o.addr-32,&t,8))return 0;
    return t;
   };
   for(auto &o:observed)o.first=readClock(o);
   Sleep(240);
   for(auto &o:observed)o.second=readClock(o);
   Sleep(240);
   map<pair<U,QByteArray>,vector<Observation>> groups;
   for(auto &o:observed){
    o.last=readClock(o);
    if(!o.first||o.second<=o.first||o.last<=o.second||
       (o.second-o.first)%1092||(o.last-o.second)%1092)continue;
    char skin[50];if(!rd(o.addr,skin,sizeof skin))continue;
    groups[{o.owner,QByteArray(skin,50)}].push_back(o);
   }
   for(auto &[key,records]:groups){
    QList<Hero> group;
    if(!verifyGroup(records,group))continue;
    if(direct){error="检测到多个活动角色，暂停连接。";return;}
    direct=true;heroes=group;
    for(auto r:group)fingerprints[r.a]=key.second;
    moving=int(group.size());candidatesFound=int(observed.size());
   }
  }
  if(!direct&&masks.empty()){error=fileIssue.isEmpty()?QString("未识别角色"):fileIssue;return;}
  // Re-sample the same candidates when the game was briefly idle.
  for(int pass=0;pass<3&&!cand.empty()&&heroes.size()<3;pass++){
   if(cancel||!alive()){error="扫描中止";return;}
   progress=86+pass*2;
   for(auto &r:cand)if(!rd(r.a-32,&r.time,8))r.time=0;
   Sleep(pass?500:240);
   QList<Hero> sampleHeroes;int advanced=0;
   for(auto r:cand){
    char v[156];
    if(!r.time||!rd(r.a-88,v,sizeof v)||memcmp(v+88,fingerprints[r.a].constData(),50))continue;
    U time=q(v+56);
    if(time<=r.time)continue;
    ++advanced;
    if(time-r.time<65536*4&&((time-r.time)%1092==0)){r.time=time;sampleHeroes<<r;}
   }
   moving=max(moving.load(),advanced);
   if(sampleHeroes.size()>heroes.size())heroes=sampleHeroes;
  }
  if(heroes.size()<3&&!exact.empty()&&!cancel){
   progress=91;
   auto readRecord=[&](U addr,U &owner)->U{
    char v[156];U entity=0;
    if(!rd(addr-3248,&entity,8)||!entity||(owner&&owner!=entity)||
       !rd(addr-88,v,sizeof v)||q(v)!=65536||memcmp(v+88,fingerprints[addr].constData(),50))return 0;
    auto it=owners.find(entity);
    if(it==owners.end()||it->second.size()<12)return 0;
    owner=entity;return q(v+56);
   };
   vector<Observation> samples;
   for(auto addr:exact){
    Observation obs{addr,0,0,0,0};obs.first=readRecord(addr,obs.owner);
    if(obs.first)samples.push_back(obs);
   }
   corroborated=int(samples.size());
   if(samples.size()>=3){
    Sleep(350);for(auto &o:samples)o.second=readRecord(o.addr,o.owner);
    Sleep(350);for(auto &o:samples)o.last=readRecord(o.addr,o.owner);
    QList<Hero> group;
    alternateOwner=verifyGroup(samples,group);
    if(alternateOwner)heroes=group;
   }
  }
  activeCount=heroes.size();
  for(auto r:heroes)latest=max(latest,r.time);
  if(heroes.empty()){
   if(recent==3)error="最近角色背包格式不兼容，请导出报告。";
   else if(recent==2||recent==6)error="最近角色文件解析失败，请等待保存完成后重试。";
   else if(exact.empty())error="未发现匹配的角色特征，请核对游戏版本和当前存档。";
   else if(cand.empty())error="角色归属核对失败，请导出诊断报告。";
   else if(!moving)error="角色计时未推进，请切回游戏并保持运行。";
   else error="角色计时步长不匹配，请导出诊断报告。";
   return;
  }
  if(heroes.size()<3||heroes.size()>20){error=QString("计时推进的角色副本为 %1 个，请确认角色、进入单人国度后再扫描。").arg(heroes.size());return;}
  who.skin=fingerprints[heroes.first().a];
  for(auto r:heroes)if(fingerprints[r.a]!=who.skin){error="检测到多个活动角色，暂停连接。";return;}
  U entity=alternateOwner;
  if(!resolveOwner(entity)){error="活动角色归属不一致，请等加载完成。";return;}
  if(!bySkin.count(who.skin)&&direct){
   bySkin[who.skin]<<QJsonObject{{"name","活动角色（只读）"},{"runtimeOnly",true},{"partial",true}};
  }
  bool fallback=alternateOwner!=0;
  alternateOwner=entity;
  if(bySkin[who.skin].size()>1){
   // Other inventories, including stale realms, cannot vote on this identity.
   QSet<QPair<U,I>> live;
   for(U addr:owners[entity]){
    char raw[24];if(rd(addr-16,raw,24))live.insert({q(raw+16),d(raw+4)});
   }
   bySkin[who.skin]=matchingProfiles(bySkin[who.skin],live);
  }
  if(bySkin[who.skin].size()!=1){error="角色特征相同，无法安全区分存档。";return;}
  auto profile=bySkin[who.skin].first();matched=profile;who.name=profile["name"].toString();
  for(auto v:profile["seeds"].toArray()){auto a=v.toArray();who.seeds.insert(q(QByteArray::fromHex(a[0].toString().toLatin1())),I(a[1].toInteger()));}
  // For the initial outfit require all three distinct instances, including read-only gear.
  if(profile["count"].toInt()==3&&who.seeds.uniqueKeys().size()==3)who.required=3;
  progress=92;
  // Class and wallet storage are sibling components of the hero.
  findInsight(heads[entity]);
  classPages=int(insight.classes.size());
  xpDetected=xpReady();
  if(fallback&&(!insight.owner||insight.owner!=entity||insight.classes.size()<8)){
   error="备用匹配缺少职业归属验证";return;
  }
  bool savedSeeds=!who.seeds.isEmpty();
  auto locateBags=[&](){
  QList<Bag> best;U bestMedian=0, runnerUp=0, bestMax=0;
  for(auto &[owner,locs]:owners){
   if(owner!=entity||locs.size()<12)continue;
   map<U,QList<U>> lanes;
   for(auto a:locs)lanes[a%slotStride].append(a);
   QList<Bag> candidate;
   for(auto &[key,v]:lanes){
    for(int j=0;j<v.size();){
     // Adjacent simulation copies can occupy the same lane, only 32 slots apart.
     // A repeated sequence of saved instances starts a new copy, even without padding.
     int k=j;
     QSet<QPair<U,I>> seen;
     for(;k<v.size()&&v[k]-v[j]<slotStride*185;++k){
      char raw[24];if(!rd(v[k]-16,raw,24))continue;
      const QPair<U,I> token{q(raw+16),d(raw+4)};
      if(!who.seeds.contains(token.first,token.second))continue;
      if(seen.size()>=who.required&&seen.contains(token)){
       int repeated=1;
       for(int z=k+1;z<v.size()&&z<k+who.required&&v[z]-v[k]<slotStride*16;++z){
        if(rd(v[z]-16,raw,24)&&seen.contains({q(raw+16),d(raw+4)}))++repeated;
       }
       if(repeated>=who.required)break;
      }
      seen.insert(token);
     }
     if(k-j>=who.required){
      int matches=0;for(int x=j;x<k;x++){char raw[24];if(rd(v[x]-16,raw,24)&&who.seeds.contains(q(raw+16),d(raw+4)))matches++;}
      if(matches>=who.required){candidate<<Bag{owner,v[(j+k)/2],j?v[j]:0,k<v.size()?v[k]:~U(0)};matching=max(matches,matching);}
     }
     j=k;
    }
   }
   matchesFound=matching;bagPages=int(candidate.size());
   if(candidate.size()>=4&&candidate.size()<=36){
    bags=candidate;auto snapNow=sample();QList<U> times;
    for(auto &[id,g]:snapNow.groups)for(auto&r:g.rows){
     QList<U> t;for(auto loc:r.locations){U stamp=0;if(rd(loc+slotStride+8,&stamp,8)&&stamp>630000000000000000ull&&stamp<660000000000000000ull)t<<stamp;}
     if(t.size()*2>snapNow.copies){sort(t.begin(),t.end());times<<t[t.size()/2];}
    }
    bagCopies=snapNow.copies;timestamps=int(times.size());
    if(times.size()<who.required)continue;
    sort(times.begin(),times.end());U med=times[times.size()/2];
    if(med>bestMedian){runnerUp=max(runnerUp,bestMax);bestMedian=med;bestMax=times.last();best=candidate;}
    else runnerUp=max(runnerUp,times.last());
   }
  }
  bags=best;
  if(bags.empty()){
   if(matchesFound<who.required)error="可匹配的背包物品不足";
   else if(bagPages<4||bagPages>36)error="背包记录组数异常";
   else if(bagCopies<4)error="背包布局未取得一致结果";
   else error="背包物品时间记录不足";
   return;
  }
  if(runnerUp&&bestMedian<=runnerUp){bags.clear();error="旧国度与新国度的背包无法区分";return;}
  if(profile["partial"].toBool()&&!direct&&!checkPartial(fallback,sample()))bags.clear();
  };
  if(savedSeeds)locateBags();
  if(bags.empty()&&direct&&ownerValid()){
   // Reconstruct anchor sets only from repeated item instances of the
   // selected entity. Exclude starter seeds and repeated addresses.
   map<pair<U,I>,QSet<U>> instances;
   for(auto addr:owners[entity]){
    char raw[24];if(!rd(addr-16,raw,24)||!d(raw+4))continue;
    instances[{q(raw+16),d(raw+4)}].insert(addr);
   }
   who.seeds.clear();who.required=4;
   for(auto &[key,refs]:instances)if(refs.size()>=4)who.seeds.insert(key.first,key.second);
   if(who.seeds.size()>=4){
    error.clear();matching=0;locateBags();
    if(!bags.empty()&&confirmedStacks(sample())>=4)liveItems=true;
    else bags.clear();
   }
  }
  if(!direct&&bags.empty()){if(error.isEmpty())error="没有找到足够一致的背包记录";return;}
  if(!ownerValid()){error="活动角色归属不一致";return;}
  error.clear();
  if(!inventoryOnly){
   U owner=entity;
   wallet=chooseWallet(candidates,owner);
   // An unrelated all-zero structure may also match. Only resolve an ambiguity
   // with a unique nonzero save match across every replica. Wallet and player generations can differ.
   int saved=profile["saveCoins"].toInt(-1);
   if(wallet.bases.empty()&&saved>0){
    WalletSet verifiedWallets;
    for(const auto &[key,loc]:candidates){
     if(key.first!=owner||loc.size()<4||loc.size()>20)continue;
     wallet={owner,key.second,loc};
     if(balance()==saved)verifiedWallets[key]=loc;
    }
    wallet=chooseWallet(verifiedWallets,owner);
    if(wallet.owner && (wallet.hidden>>32)!=(owner>>32) &&
       (wallet.bases.size()<8 || wallet.bases.size()!=sample().copies))wallet={};
   }
  }
  walletDetected=balance()>=0;
  progress=100;
 }
 bool heartbeat(bool waitNext=false){return checkClock(waitNext?4:0);}
 bool checkClock(int remaining){
  U newest=0;int good=0,unchanged=0;for(auto &r:heroes){
   if(alternateOwner){
    U current=0;
    if(!rd(r.a-3248,&current,8)||current!=alternateOwner)return false;
   }
   char v[156];if(!rd(r.a-88,v,sizeof v)||memcmp(v+88,who.skin.constData(),50))continue;
   U now=q(v+56);
   if(now<r.time||now-r.time>65536*12||!now)continue;
   if(now==r.time)++unchanged;
   if(now>r.time){good++;r.time=now;newest=max(now,newest);}
  }
  // A confirmation can land in the same frame as the polling timer.
  // Only resample identical, valid clocks. Never retry the write.
  if(remaining&&(good<3||newest<=latest)&&good+unchanged>=3&&good+unchanged==heroes.size()){
   Sleep(38);
   return alive()&&checkClock(remaining-1);
  }
  if(good<3||newest<=latest)return false;
  latest=newest;verified=good;return true;
 }
 Sample sample(){
  Sample s;map<Stack,map<int,QList<U>>> votes;
  using Lane=map<Stack,pair<int,U>>;
  using Identity=vector<pair<U,I>>;
  map<pair<U,Identity>,vector<Lane>> layouts;
  QSet<U> seenAddresses;
  constexpr int radius=170;
  QByteArray bytes(slotStride*(2*radius+2),Qt::Uninitialized);
  for(auto &bag:bags){
   U start=bag.anchor-radius*slotStride-Layout::SlotItem;
   if(!rd(start,bytes.data(),bytes.size()))continue;
   map<Stack,pair<int,U>> found;
   QSet<QPair<U,I>> known;
   for(int j=0;j<=radius*2;j++){
    const U item=start+slotStride*j+Layout::SlotItem;
    if(item<bag.first||item>=bag.limit)continue;
    const char*p=bytes.constData()+slotStride*j;
    if(q(p+slotStride)!=bag.owner)continue;
    U id=q(p+48);auto it=items.constFind(id);
    if(it==items.cend()||d(p+44)<1||d(p+44)>I(it->cap)||d(p+40)>1)continue;
    Stack token{id,d(p+36)};
    if(who.seeds.contains(id,token.seed))known.insert({id,token.seed});
    if(found.count(token))found[token]={0,0};
    else found[token]={int(d(p+44)),start+slotStride*j};
   }
   if(known.size()<who.required)continue;
   vector<pair<U,I>> ids;bool overlap=false;
   for(auto &[key,r]:found)if(r.first){
    if(seenAddresses.contains(r.second)){overlap=true;break;}
    ids.emplace_back(key.id,key.seed);
   }
   if(overlap||ids.size()<size_t(who.required))continue;
   for(auto &[key,r]:found)if(r.first)seenAddresses.insert(r.second);
   // Starter items all use seed zero. A reload may leave the previous
   // three-item snapshot in the same owner pool. Separate its creation time.
   U batch=0;
   if(who.required==3){
    QList<U> stamps;
    for(auto &[key,r]:found)if(r.first&&who.seeds.contains(key.id,key.seed)){
     U stamp=0;
     if(rd(r.second+slotStride+8,&stamp,8)&&stamp>630000000000000000ull&&stamp<660000000000000000ull)stamps<<stamp;
    }
    if(stamps.size()!=3)continue;
    sort(stamps.begin(),stamps.end());batch=stamps[1];
   }
   layouts[{batch,ids}].push_back(std::move(found));
  }
  // A partial inventory can overlap the confirmed list. It cannot vote on absent stacks.
  const vector<Lane>* complete=nullptr;size_t largest=0;
  const U currentBatch=layouts.empty()?0:layouts.rbegin()->first.first;
  for(auto &[key,lanes]:layouts){
   if(key.first!=currentBatch)continue;
   if(lanes.size()<4)continue;
   if(lanes.size()>largest){complete=&lanes;largest=lanes.size();}
   else if(lanes.size()==largest)complete=nullptr;
  }
  if(!complete)return s;
  for(const auto &found:*complete){
   s.copies++;
   for(const auto &[key,r]:found)if(r.first)votes[key][r.first]<<r.second;
  }
  if(s.copies<4)return s;
  for(auto &[key,vals]:votes)for(auto &[n,loc]:vals)if(loc.size()*2>s.copies){
   auto &g=s.groups[key.id];g.total+=n;g.rows<<Row{key.id,key.seed,n,loc};
  }
  if((inventoryOnly||liveItems)&&confirmedStacks(s)<4)return {};
  return s;
 }
};


struct Choice{U id;I seed;int n;};
Row lookup(const Sample&s,Choice c){
 auto g=s.groups.find(c.id);if(g!=s.groups.end())for(const auto&r:g->second.rows)if(r.seed==c.seed)return r;
 return {};
}
int sendOne(Live&s,Choice c,int goal){
 if(!s.items.contains(c.id)||s.items.value(c.id).locked||goal<1||goal>s.items.value(c.id).cap||goal==c.n||!s.alive())return 0;
 bool keep=s.wh!=nullptr;auto v=s.sample();auto r=lookup(v,c);
 for(int wait=0;wait<4&&v.copies>=4&&r.count==c.n&&r.locations.size()<v.copies;++wait){
  Sleep(30);v=s.sample();r=lookup(v,c);
 }
 if(v.copies<4||r.count!=c.n||r.locations.size()*3<v.copies*2||!s.writable())return 0;
 // Compare each stack again immediately before writing. The simulation
 // may have already propagated the new count to another frame.
 int ok=0;
 for(U p:r.locations)if(!s.matches(r,p,c.n)){if(!keep)s.closeWrite();return 0;}
 for(U p:r.locations){
  if(s.put(r,p,goal))++ok;
  else if(!s.matches(r,p,goal))break;
 }
 if(!keep)s.closeWrite();
 return ok;
}
struct App:QWidget{
 Live s;
 QCheckBox localOnly{"确认当前为私人单人国度"};
 QLabel realmStatus{"等待国度"};
 QString realmFile;
 qint64 sessionStart=0,pairedAt=0;
 int bagMisses=0;
 bool allowLive()const{
  return ready&&!busy&&!misses&&!selected["runtimeOnly"].toBool()&&localOnly.isChecked()&&!realmFile.isEmpty()
      &&pairedAt>sessionStart&&QDateTime::currentMSecsSinceEpoch()-pairedAt<45000;
 }
 // A simultaneous local character + realm save is corroboration, not a network mode flag.
 // Never attach a previous session's save to the next character.
 bool checkRealm(){
  if(selected["runtimeOnly"].toBool())return QDateTime::currentMSecsSinceEpoch()-sessionStart<45000;
  QFileInfo player(selected["path"].toString());
  auto stamp=player.lastModified().toMSecsSinceEpoch();
  auto now=QDateTime::currentMSecsSinceEpoch();
  if(stamp>sessionStart&&stamp>pairedAt&&stamp<=now&&now-stamp<45000){
   QStringList hits;
   for(auto f:player.dir().entryInfoList({"Realm_*.cerimal"},QDir::Files|QDir::NoSymLinks)){
    auto t=f.lastModified().toMSecsSinceEpoch();
    if(t>sessionStart&&qAbs(t-stamp)<=1000)hits<<f.fileName();
   }
   if(hits.size()==1){
    if(!realmFile.isEmpty()&&realmFile!=hits.first())return false;
    realmFile=hits.first();pairedAt=stamp;
    realmStatus.setText("本地国度 · "+realmFile.mid(6,8));
   }else if(hits.size()>1||now-stamp>2500){
    if(!realmFile.isEmpty())return false;
   }
  }
  return !pairedAt||now-pairedAt<45000;
 }
 // Remember choices only; never reuse an address after a relocation.
 struct PendingRates{
  DWORD pid=0;
  QString path,skin,realm;
  int xp=1,trait=1,profession=0;
  QElapsedTimer elapsed;
  bool samePlayer(DWORD id,const QJsonObject &profile)const{
   return pid&&pid==id&&!profile["runtimeOnly"].toBool()&&!path.isEmpty()&&!skin.isEmpty()
     &&profile["path"].toString()==path&&profile["skin"].toString()==skin;
  }
 } pending;
 QPushButton cancelResume{"取消自动恢复"};
 int traitWait=0;
 void forgetRates(){pending={};cancelResume.hide();}
 void rememberRates(){
  if(pending.pid||!anyRate()||!ready||!linked||linked!=s.pid||!s.alive()||!localOnly.isChecked()
     ||realmFile.isEmpty()||pairedAt<=sessionStart||selected["runtimeOnly"].toBool())return;
  pending.pid=linked;pending.path=selected["path"].toString();pending.skin=selected["skin"].toString();
  pending.realm=realmFile;pending.xp=rate;pending.trait=traitFactor;
  pending.profession=s.insight.active;pending.elapsed.start();
  cancelResume.show();
 }
 void resumeRates(){
  if(!pending.pid||busy||editing)return;
  if(!pending.samePlayer(linked,selected)||s.pid!=linked||pending.elapsed.hasExpired(90000)
     ||(!realmFile.isEmpty()&&realmFile!=pending.realm)){
   forgetRates();note.setText("角色、国度已变化或等待超时，已取消自动恢复。");return;
  }
  if(realmFile.isEmpty()||pairedAt<=sessionStart||misses||!s.ownerValid())return;
  if(s.inventoryOnly){forgetRates();return;}
  auto z=s.classProgress();
  if(pending.trait>1&&z.id&&z.id!=pending.profession)pending.trait=1;
  bool canXP=pending.xp>1&&s.xpReady();
  bool canTrait=pending.trait>1&&z.id&&z.id==pending.profession&&z.total<60000&&s.consistent(z);
  if(!canXP&&!canTrait&&(pending.xp>1||pending.trait>1))return;
  if(!checkRealm()||realmFile!=pending.realm)return;
  if(!localOnly.isChecked())localOnly.setChecked(true);
  if(!allowLive())return;
  if(canXP){
   int requested=pending.xp;pending.xp=1;
   rate=requested;
   if(!s.enableXP(rate)){stopXP();forgetRates();note.setText("经验倍率恢复失败，请核对后手动启用。");return;}
  }
  if(canTrait){
   s.clearInsight();
   if(s.boost(pending.trait)){traitFactor=pending.trait;pending.trait=1;}
  }
  if(pending.xp==1&&pending.trait==1){
   forgetRates();note.setText("已核对原角色和国度。仅恢复仍匹配的倍率，不补算断开期间的收益。");
  }
 }
 void detachLive(bool reconnect=false){
  if(reconnect)rememberRates();else forgetRates();
  retryAt=QDateTime::currentMSecsSinceEpoch()+1200;
  reset(true);s.closeWrite();s.bags.clear();s.wallet={};controls();
  status.setText("连接暂停 · 上次角色");note.setText("角色、国度或背包已变化，正在重新识别。");
 }
 QLabel purse{"余额未连接"};
 QSpinBox gold,silver,copper;QPushButton coinBtn{"修改余额"};
 bool initialized=false;int lastBalance=-1;QString nextRows;int sameRows=0;
 void syncWallet(){
  int n=ready&&!busy&&!misses?s.balance():-1;
  purse.setText(!ready?"余额未连接":n<0?"余额未确认":("当前 "+price(n)));
  if(n>=0&&!initialized){gold.setValue(n/10000);silver.setValue(n/100%100);copper.setValue(n%100);initialized=true;}
  lastBalance=n;coinBtn.setEnabled(allowLive()&&n>=0&&!busy&&!editing&&!pending.pid);
 }
 void coins(){
  int old=lastBalance,target=amountOf(gold.value(),silver.value(),copper.value());
  if(!allowLive()||editing||busy||misses||pending.pid||old<0||s.balance()!=old){note.setText("余额有变化，请等待读数稳定。");return;}
  if(!target||target==old){note.setText("请输入不同的目标余额，至少保留 1 铜。");return;}
  editing=true;controls();
  bool confirmed=QMessageBox::question(this,"核对当前余额",QString("%1\n游戏当前余额应为 %2\n目标总额为 %3\n\n请核对游戏显示。仅限单人国度，期间请勿买卖。余额不符请取消。确认修改？").arg(s.who.name,price(old),price(target)),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;
  if(!confirmed||!allowLive()||!checkRealm()||misses||pending.pid||s.balance()!=old){editing=false;controls();note.setText("已取消或余额已变化，未写入。");return;}
  int expected=s.wallet.bases.size(),n=s.changeCoins(old,target);
  if(n<=0){
   editing=false;controls();
   note.setText(n<0?"余额未能完全恢复。停止交易并检查备份，请勿重复写入。":"未确认修改，重新打开背包核对余额后再定位。");
   return;
  }
  note.setText("正在复核余额，请勿买卖。");
  QTimer::singleShot(420,this,[this,n,expected,target]{
   editing=false;controls();
   note.setText(ready&&n==expected&&s.balance()==target?"余额回读一致。关闭再打开游戏背包以刷新显示。":"余额未完全确认。请停止操作并核对游戏，工具不会自动重试。");
  });
 }
 QComboBox role,kind;
 QTabBar categories;
 bool hasBatchRows=false;
 QLineEdit search;
 QLabel status{"未连接"},info,chosen{"请选择一组物品"},note;
 QProgressBar bar;
 QLabel scanLine,previous;
 int attempts=0;
 QString failure,lastFailureStats,menuResult="未操作";
 qint64 elapsedMs=0;
 static QString stage(int n){
  if(n<8)return "读取构建和本地角色";
  if(n<12)return "核对游戏进程";
  if(n<18)return "校验版本文件";
  if(n<20)return "准备扫描";
  if(n<86)return "扫描角色和物品";
  if(n==91)return "复核角色和背包归属";
  if(n<92)return "匹配活动角色";
  if(n<100)return "核对背包和余额";
  return "扫描完成";
 }
 QString scanSummary(int n)const{
  return QString("第 %1 次 · %2 · %3% · %4 秒").arg(attempts).arg(stage(n)).arg(n).arg((busy?clock.elapsed():elapsedMs)/1000.,0,'f',1);
 }
 void paintScan(){
  int n=s.progress.load();
  bar.setValue(n);scanLine.setText(scanSummary(n));
 }
 void finishedScan(){
  elapsedMs=clock.elapsed();paintScan();
  if(ready)return;
  QString why=s.error;
  // Never include raw exceptions or arbitrary paths in the diagnostic record.
  const QStringList reasons={"可匹配的背包物品不足","背包记录组数异常","背包布局未取得一致结果","背包物品时间记录不足","备用匹配缺少职业归属验证","独立背包验证缺少四组一致物品","活动角色归属不一致","活动角色没有可核对的背包记录","最近角色背包格式不兼容","最近角色文件解析失败","部分解析的角色归属无法确认","角色特征匹配过多","角色归属核对失败","角色与背包归属不一致","未发现匹配的角色特征","角色计时未推进","角色计时步长不匹配","运行组件缺失","无法启动内置运行环境","游戏构建不兼容","读取游戏文件权限不足","找不到游戏配置文件","存档读取组件启动失败","回读超时","没有可用的本地版本目录","角色文件解析失败","版本目录中没有角色文件","未找到唯一可读的游戏进程","无法核对游戏路径","版本不匹配","未识别角色","扫描中止","检测到多个活动角色","角色特征相同","旧国度与新国度的背包无法区分","没有找到足够一致的背包记录","配置错误"};
  QString reason="扫描中断或进程变化";
  for(const auto &tag:reasons)if(why.startsWith(tag)){reason=tag;break;}
  if(why.startsWith("已解析"))reason="没有匹配的活动角色";
  if(why.startsWith("计时推进"))reason=QString("活动角色副本数异常 (%1)").arg(s.heroes.size());
  failure=scanSummary(s.progress.load())+" · "+reason;
  lastFailureStats=scanStats();
  previous.setText("上次失败   "+failure);
 }
 QString scanStats()const{
  const QStringList stages={"无","文件读取失败","文件校验或角色头失败","背包解析失败","部分背包可识别","完整解析","名称编码失败","时间相同无法区分"};
  auto issue=s.issue.load();
  QString detail=issue>0?QString("最近异常背包 · 第 %1 条记录未通过校验\n").arg(issue):issue<0?"最近异常背包 · 尾部未通过校验\n":"";
  return detail+QString("本地目录 %1  解析角色 %2  解析失败 %3  部分解析 %4  最近角色文件 %5\n"
                 "候选 %6  计时推进 %7  活动 %8  读取失败块 %9  归属候选 %10\n"
                 "物品匹配 %11  背包记录组 %12  一致副本 %13  时间记录 %14  职业记录 %15  独立物品 %16\n")
   .arg(s.folders.load()).arg(s.parsed.load()).arg(s.failed.load()).arg(s.partial.load()).arg(stages.value(s.recent.load(),"未知"))
   .arg(s.candidatesFound.load()).arg(s.moving.load()).arg(s.activeCount.load()).arg(s.blocksMissed.load()).arg(s.corroborated.load())
   .arg(s.matchesFound.load()).arg(s.bagPages.load()).arg(s.bagCopies.load()).arg(s.timestamps.load()).arg(s.classPages.load()).arg(s.anchors.load());
 }
 QString reportText()const{
  QString state=busy?"扫描中":ready?(realmFile.isEmpty()?"等待国度保存":"已匹配"):!linked?"等待游戏":linked==MAXDWORD?"游戏进程不唯一或权限不足":"等待重试";
  if(ready&&s.direct)state+=" · 实时角色";
  if(ready&&s.inventoryOnly)state+=" · 仅背包";
  return QString("CarryPlus 1.5.14 / 37081、36880、36823\n状态  %1\n当前扫描  %2\n").arg(state,attempts?scanSummary(s.progress.load()):QString("尚未扫描"))
   +QString("主菜单操作 %1\n").arg(menuResult)+scanStats()+QString("实时角色 %1  实时物品锚点 %2  金币 %3  经验 %4\n").arg(s.direct.load()).arg(s.liveItems.load()).arg(s.walletDetected.load()).arg(s.xpDetected.load())+"\n上次失败  "+(failure.isEmpty()?QString("无"):failure)+"\n"+lastFailureStats;
 }
 void exportReport(){
  auto dir=QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
  if(dir.isEmpty()||!QDir(dir).exists())dir=QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  QFile file(QDir(dir).filePath("CarryPlus-"+QUuid::createUuid().toString(QUuid::Id128).left(8)+".txt"));
  auto data=reportText().toUtf8();
  if(dir.isEmpty()||!file.open(QIODevice::WriteOnly|QIODevice::NewOnly)||file.write(data)!=data.size()||!file.flush()){
   QMessageBox::warning(this,"导出失败","无法保存报告，请检查桌面写入权限。");return;
  }
  file.close();QMessageBox::information(this,"脱敏诊断报告已保存",QDir::toNativeSeparators(file.fileName()));
 }
 QTableWidget grid;
 QSpinBox value;
 QCheckBox skipQuantity{"修改已有物品数量时不再询问"};
 QPushButton scan{"重新识别"},reload{"刷新列表"},cap{"填入上限"},write{"修改这一组"};
 QFutureWatcher<void> watcher;
 QTimer timer;
 bool busy=false,ready=false,editing=false;
 int misses=0;
 QList<Choice> entries;

 QTabBar tabs;QComboBox xpRate;QPushButton xpButton{"启用经验倍率"};QLabel reading{"经验未连接"},amount{"目标数量"};
 int lastXP=-1,gain=0;
 QLabel traitText;QPushButton traitButton{"启用职业倍率"};QComboBox traitRate;
 QCheckBox showPoints{"悬浮点数"};
 QLabel points{nullptr,Qt::Tool|Qt::FramelessWindowHint|Qt::WindowTransparentForInput|
                         Qt::WindowDoesNotAcceptFocus|Qt::WindowStaysOnTopHint};
 void updatePoints(const Live::Progress &z){
  HWND game=GetForegroundWindow();DWORD pid=0;RECT area{};POINT corner{};
  if(!showPoints.isChecked()||traitFactor<=1||!z.id||z.id!=s.insight.active||
     pending.pid||!localOnly.isChecked()||!game||!GetWindowThreadProcessId(game,&pid)||
     pid!=linked||pid!=s.pid||IsIconic(game)||!GetClientRect(game,&area)||
     area.bottom<240||!ClientToScreen(game,&corner)){
   points.hide();return;
  }
  const QString value=traitWait||z.total!=s.insight.before?QStringLiteral("同步中"):QString::number(z.current);
  QString line=className(z.id)+"  "+value;
  if(points.text()!=line){points.setText(line);points.adjustSize();}
  if(!points.isVisible())points.show();
  SetWindowPos(HWND(points.winId()),HWND_TOPMOST,corner.x+area.right/40,corner.y+area.bottom/6,
               0,0,SWP_NOSIZE|SWP_NOACTIVATE);
 }
 int traitFactor=1;
 bool anyRate()const{return rate>1||traitFactor>1;}
 void stopTrait(){traitWait=0;s.clearInsight();traitFactor=1;updateXP();}
 void stopBoth(){if(traitFactor>1)stopTrait();if(rate>1)stopXP();}
 QString className(int id)const{
  static const QStringList names=QString("无 掠夺者 割喉者 剑斗士 牧师 鞭笞者 驱魔人 炎术师 冰霜法师 驭雷者 蛮兵 守护者 圣骑士 圣殿骑士 神秘 刺客 幽魂 龙骑兵 女巫 诡术师 蛇使 狂战士 野蛮人 枪骑兵 弓箭手 游侠 旧法师 哨兵 神射手 军阀 骑士 圣战骑士 旧咒卫 刀锋大师 预言者 死灵法师 朝圣者 僧人 苦行者 柔术师 瘟疫使者 旧炎术师 塞利姆").split(' ');
  return names.value(id);
 }
 void toggleTrait(){
  if(traitFactor>1){stopTrait();return;}
  if(!allowLive()||editing||busy)return;
  auto z=s.classProgress();if(!z.id)return;
  int v=traitRate.currentData().toInt();editing=true;controls();
  bool yes=QMessageBox::question(this,"确认职业倍率",QString("%1 · %2 · 职业洞察 %3 倍\n仅限私人单人国度。稳定后补发额外点数，可能随游戏保存。请先备份，消费点数、换职业或离开前关闭。继续吗？").arg(s.who.name,className(z.id)).arg(v),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;
  editing=false;controls();
  if(!yes||!allowLive()||!checkRealm()||!s.heartbeat(true)||s.classProgress().id!=z.id||s.classProgress().total!=z.total)return;
  traitFactor=v;
  if(!s.boost(v)){stopTrait();note.setText("职业进度未稳定或已到上限。请核对职业后再试。");}
  controls();
 }
 int rate=1;QElapsedTimer clock;QString speed;
 bool adding()const{return tabs.currentIndex()==1;}
 void updateXP(){
  bool on=rate>1;
  auto z=ready&&!busy&&!misses?s.classProgress():Live::Progress{};
  updatePoints(z);
  traitText.setText(z.id?QString("%1 · 职业洞察  当前 %2  /  累计 %3  ·  %4 ×").arg(className(z.id)).arg(z.current).arg(z.total).arg(traitFactor):"职业洞察 · 等待装备职业武器或重新扫描");
  if(traitFactor>1&&z.id){
   const auto &b=s.insight;
   if(z.total>b.before)traitText.setText(traitText.text()+" · 等待同步");
   else if(b.extra)traitText.setText(traitText.text()+QString(" · 上次 +%1，补发 %2").arg(b.earned).arg(b.extra));
  }
  traitButton.setText(traitFactor>1?"关闭职业倍率":"启用职业倍率");
  traitRate.setEnabled(traitFactor==1&&pending.trait==1&&!busy&&!editing);
  traitButton.setEnabled(!busy&&!editing&&(traitFactor>1||(pending.trait==1&&z.id&&allowLive())));
  xpButton.setText(on?"关闭经验倍率":"启用经验倍率");xpRate.setEnabled(!on&&pending.xp==1&&!busy&&!editing);
  xpButton.setEnabled((on||(pending.xp==1&&!s.inventoryOnly&&allowLive()&&(!s.direct||s.xpDetected)))&&!busy&&!editing);role.setEnabled(false);scan.setEnabled(linked&&linked!=MAXDWORD&&!anyRate()&&!busy&&!editing);
  bool available=!pending.pid&&selected.contains("digest")&&!busy&&!editing&&!anyRate();
  backup.setEnabled(available);restore.setEnabled(available&&backed&&!ready);
  restore.setToolTip(!backed?"请先手动备份当前角色":"请先返回标题主菜单或关闭游戏");
  if(!ready||busy){reading.setText("尚未连接");return;}
  QString text=lastXP<0?"存档经验未确认":QString("存档经验 %1").arg(lastXP);
  if(gain>0)text+=QString(" · 较上次 +%1").arg(gain);
  reading.setText(text+QString(" · %1 ×").arg(rate));
 }
 void stopXP(){
  int failed=s.resetXP(rate);rate=1;updateXP();
  if(failed&&(!ready||pending.pid)){note.setText("原经验记录已失效，等待新记录通过校验。");return;}
  if(failed)QMessageBox::warning(this,"未完全恢复","部分倍率字段未能复原，请退出国度重新进入后核对。");
 }
 void toggleXP(){
  if(rate>1){stopXP();return;}
  if(s.inventoryOnly||(s.direct&&!s.xpDetected)||!allowLive()||editing||busy)return;
  if(!s.xpReady()){note.setText("活动角色的经验倍率未恢复为 1 或读数不稳定，请稍后重试。");return;}
  int v=xpRate.currentData().toInt();
  if(QMessageBox::question(this,"确认经验倍率",QString("将 %1 的经验倍率设为 %2 倍。请确认在单人国度，修改可能自动保存。离开前请先关闭倍率。请以游戏中实际增加的经验为准。").arg(s.who.name).arg(v),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes||!allowLive())return;
  if(!checkRealm()||!s.heartbeat(true))return;
  rate=v;if(!s.enableXP(rate)){stopXP();note.setText("经验字段不可用，已停止。");}updateXP();
 }


#include "Auto.inc"
#include "CarryDialog.inc"
 // Follow a lagging inventory snapshot without issuing a second write.
 struct StackReview{
  Choice stack{};int goal=0,minimum=0;QString name,message;QElapsedTimer age;
  void update(const Sample &cur,QLabel &note){
   if(!goal)return;
   if(note.text()!=message){goal=0;return;}
   auto r=lookup(cur,stack);
   const int hits=r.locations.size();
   QString prefix=QString("%1   %2 → %3").arg(name).arg(stack.n).arg(goal);
   if(cur.copies>=minimum&&cur.copies>=4&&r.count==goal&&hits==cur.copies){
    message=prefix+"，内存回读一致。请等待自动保存，重进核实。";goal=0;
   }else if(cur.copies>=minimum&&cur.copies>=4&&r.count==goal&&hits*3>=cur.copies*2){
    minimum=cur.copies;
    message=prefix+QString("，%1/%2 份记录已更新。").arg(hits).arg(cur.copies);
    if(age.hasExpired(30000)){message+="请重开背包核对，勿重复写入。";goal=0;}
    else message+="正在只读核对，请勿重复修改。";
   }else{
    message="数量变化或记录不足，请重开背包核对。不会自动重试。";goal=0;
   }
   note.setText(message);
  }
 } review;
 QPushButton batchBtn{"批量修改"};
 struct Target{Choice c;int goal;};
 bool validBatch(const QList<Target> &list,const Sample &snap)const{
  if(list.empty()||snap.copies<(s.who.required==3?9:4))return false;
  QSet<QPair<U,I>> keys;
  for(auto t:list){
   auto c=t.c;auto r=lookup(snap,c);
   auto item=s.items.value(c.id);
   if(!s.items.contains(c.id)||item.locked||!c.n||c.n==t.goal||t.goal<1||t.goal>item.cap||
      r.count!=c.n||r.locations.size()!=snap.copies||keys.contains({c.id,c.seed}))return false;
   keys.insert({c.id,c.seed});
  }
  return true;
 }
 void commitBatch(QList<Target> list){
  auto fail=[&](QString why){editing=false;controls();note.setText(why);};
  if(!editing||adding()||!allowLive()||pending.pid||bagMisses||!checkRealm()||!s.heartbeat(true)){
   fail("连接发生变化，未写入。");return;
  }
  const auto snap=s.sample();
  if(!validBatch(list,snap)){fail("数量或背包记录发生变化，未写入。请刷新后重新选择。");return;}
  const bool keep=s.wh!=nullptr;
  if(!s.writable()){fail("无法获得写入权限。");return;}
  for(auto t:list){
   auto r=lookup(snap,t.c);
   for(U p:r.locations)if(!s.matches(r,p,t.c.n)){
    if(!keep)s.closeWrite();
    fail("物品归属或数量变化，未写入。");return;
   }
  }
  int attempted=0;bool halted=false;
  for(auto t:list){
   auto r=lookup(snap,t.c);
   ++attempted;
   for(U p:r.locations)if(!s.put(r,p,t.goal)&&!s.matches(r,p,t.goal)){halted=true;break;}
   if(halted)break;
  }
  if(!keep)s.closeWrite();
  note.setText("正在核对批量修改结果，请勿使用或移动物品。");
  auto start=sessionStart;
  QTimer::singleShot(420,this,[this,list,attempted,start]{
   editing=false;controls();
   if(!allowLive()||sessionStart!=start||bagMisses){note.setText("连接变化，请在游戏中核对已提交的数量。");return;}
   auto cur=s.sample();int confirmed=0;QStringList unsure;
   for(int i=0;i<attempted;i++){
    const auto t=list[i];auto r=lookup(cur,t.c);
    if(cur.copies>=4&&r.count==t.goal&&r.locations.size()==cur.copies)++confirmed;
    else unsure<<QString("%1（%2 → %3）").arg(s.items.value(t.c.id).name).arg(t.c.n).arg(t.goal);
   }
   displaySample(cur);controls();
   QString result=QString("批量修改共 %1 组，回读一致 %2 组，未执行 %3 组。").arg(list.size()).arg(confirmed).arg(list.size()-attempted);
   if(!unsure.empty())result+="请核对 "+unsure.mid(0,3).join("、")+"，不会自动重试。";
   else result+="请等待自动保存。";
   note.setText(result);
  });
 }
 void batchDialog(){
  if(adding()||editing||!allowLive()||pending.pid||bagMisses)return;
  review.goal=0;editing=true;controls();const auto start=sessionStart;
  QDialog dlg(this);dlg.setWindowTitle("批量修改 · "+s.who.name);dlg.resize(760,530);
  auto layout=new QVBoxLayout(&dlg);
  layout->addWidget(new QLabel("勾选要修改的组，逐行填写目标总数，或使用统一数量。只显示筛选内已持有的可修改物品。"));
  auto bar=new QHBoxLayout;layout->addLayout(bar);
  QCheckBox all("全选");QSpinBox common;common.setRange(1,9999);QPushButton fill("统一填写"),maximum("填各自上限");
  bar->addWidget(&all);bar->addStretch();bar->addWidget(&common);bar->addWidget(&fill);bar->addWidget(&maximum);
  QTableWidget table(0,5);table.setHorizontalHeaderLabels({"分类","物品名称","当前","上限","目标总数"});
  table.horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);table.setColumnWidth(0,155);
  table.setColumnWidth(4,125);table.verticalHeader()->hide();table.verticalHeader()->setDefaultSectionSize(44);
  table.setEditTriggers(QAbstractItemView::NoEditTriggers);table.setAlternatingRowColors(true);layout->addWidget(&table);
  QList<Choice> choices;QList<QSpinBox*> inputs;
  for(int i=0;i<entries.size();i++){
   auto c=entries[i];auto t=s.items.value(c.id);
   if(grid.isRowHidden(i)||!c.n||t.locked||grid.item(i,2)->text()=="请刷新"||grid.item(i,4)->text()=="待稳定")continue;
   int j=table.rowCount();choices<<c;table.insertRow(j);
   QStringList cells={t.cat,t.name,QString::number(c.n),QString::number(t.cap)};
   for(int col=0;col<4;col++)table.setItem(j,col,new QTableWidgetItem(cells[col]));
   table.item(j,0)->setCheckState(Qt::Unchecked);
   auto spin=new QSpinBox;spin->setRange(1,t.cap);spin->setValue(c.n);inputs<<spin;table.setCellWidget(j,4,spin);
   connect(spin,&QSpinBox::valueChanged,&dlg,[&,j]{table.item(j,0)->setCheckState(Qt::Checked);});
  }
  connect(&all,&QCheckBox::toggled,&dlg,[&](bool on){for(int i=0;i<choices.size();i++)table.item(i,0)->setCheckState(on?Qt::Checked:Qt::Unchecked);});
  auto fillChecked=[&](bool maxEach){
   for(int i=0;i<choices.size();i++)if(table.item(i,0)->checkState()==Qt::Checked)
    inputs[i]->setValue(maxEach?inputs[i]->maximum():min(common.value(),inputs[i]->maximum()));
  };
  connect(&fill,&QPushButton::clicked,&dlg,[&]{fillChecked(false);});
  connect(&maximum,&QPushButton::clicked,&dlg,[&]{fillChecked(true);});
  layout->addWidget(new QLabel("统一数量超出上限时按各自上限填写。提交前请核对，部分写入后中断不会自动撤销。"));
  QDialogButtonBox buttons(QDialogButtonBox::Cancel);buttons.button(QDialogButtonBox::Cancel)->setText("取消");
  auto go=buttons.addButton("确认批量修改",QDialogButtonBox::AcceptRole);go->setObjectName("save");
  layout->addWidget(&buttons);QList<Target> list;
  auto update=[&]{
   list.clear();
   for(int i=0;i<choices.size();i++)if(table.item(i,0)->checkState()==Qt::Checked&&inputs[i]->value()!=choices[i].n)
    list.append(Target{choices[i],inputs[i]->value()});
   go->setEnabled(!list.empty());go->setText(QString("确认修改 %1 组").arg(list.size()));
  };
  connect(&table,&QTableWidget::itemChanged,&dlg,update);
  for(auto spin:inputs)connect(spin,&QSpinBox::valueChanged,&dlg,update);
  connect(&buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
  connect(&buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
  for(auto button:dlg.findChildren<QPushButton*>())button->setAutoDefault(false);
  update();
  if(dlg.exec()!=QDialog::Accepted||start!=sessionStart||list.empty()){editing=false;controls();return;}
  commitBatch(list);
 }

 void apply(Choice c,int goal){
  review.goal=0;
  editing=true;controls();auto name=s.items[c.id].name;
  if(s.who.required==3&&s.sample().copies<9){
   editing=false;controls();note.setText("初始背包副本不足，暂不写入。请回标题后点「随身背包」保存目标总数。");return;
  }
  int n=sendOne(s,c,goal);
  if(!n){editing=false;note.setText("没有写入。请检查背包数量、权限和连接，刷新后再试。");controls();return;}
  status.setText("等待回读");note.setText("请暂时不要使用或移动这组物品。");
  QTimer::singleShot(360,this,[this,c,goal,name]{
   editing=false;if(!ready){note.setText("连接中断，无法确认写入结果。请在游戏内检查。");controls();return;}
   auto cur=s.sample();status.setText("已连接");
   review={c,goal,0,name,note.text(),{}};review.age.start();review.update(cur,note);
   displaySample(cur);controls();
  });
 }
 App(){
  setWindowTitle("恶意不息  /  实时背包  ·  37081、36880、36823  /  1.5.14");resize(1060,830);
  setStyleSheet(R"(QTabBar::tab{background:#203241;padding:10px 22px;color:#b7c9d3} QTabBar::tab:selected{background:#285447;color:white;border-bottom:2px solid #8ce2c4} QWidget{background:#101923;color:#e4ecf2;font:10pt "Microsoft YaHei UI";} QLabel#title{font-size:19pt;font-weight:bold;color:#f1d7a6} QLabel#status{color:#83e0c2} QLabel#note{color:#a4bed0} QLineEdit,QComboBox,QSpinBox,QPushButton{background:#213444;border:1px solid #395164;border-radius:5px;padding:7px 11px;} QPushButton:hover{background:#30546a} QPushButton:disabled,QSpinBox:disabled{background:#182735;color:#748899} QPushButton#save:enabled{background:#8ce2c4;color:#0d2324;font-weight:bold} QTableWidget{background:#12212e;alternate-background-color:#192b3a;selection-background-color:#245849;selection-color:white;border:1px solid #263c4c} QHeaderView::section{background:#213444;color:#bfceda;padding:8px;border:none} QProgressBar{border:none;background:#22303b} QProgressBar::chunk{background:#76d6ba})");
  setStyleSheet(styleSheet()+R"(
   QCheckBox { spacing: 7px; }
   QCheckBox::indicator:unchecked { width: 12px; height: 12px; border: 1px solid #a2bfd5; border-radius: 3px; background: #203343; }
   QCheckBox::indicator:unchecked:hover { border-color: #8ce2c4; background: #30546a; }
   QCheckBox:checked { color: #8ce2c4; }
  )");
  auto main=new QVBoxLayout(this);main->setContentsMargins(22,18,22,18);main->setSpacing(7);
  auto line=[&](){auto l=new QHBoxLayout;main->addLayout(l);return l;};
  auto l=line();auto title=new QLabel("实时背包   /   PLUS · 金币");title->setObjectName("title");l->addWidget(title);l->addStretch();l->addWidget(&info);status.setObjectName("status");l->addWidget(&status);
  role.addItem(selected.value("name").toString("等待识别"));
  l=line();l->addWidget(&backup);l->addWidget(&restore);l->addWidget(&snapshot);l->addWidget(&source);l->addStretch();l->addWidget(&realmStatus);l->addWidget(&cancelResume);cancelResume.hide();l->addWidget(&localOnly);
  connect(&cancelResume,&QPushButton::clicked,this,[this]{forgetRates();note.setText("已取消待恢复的倍率。");if(!busy)controls();});
  localOnly.setToolTip("仅在私人单人国度勾选，检测到本次本地自动保存后才开放实时修改。切换后重新确认。");
  connect(&localOnly,&QCheckBox::toggled,this,[this](bool on){if(!on){forgetRates();stopBoth();}controls();});
  connect(&backup,&QPushButton::clicked,this,[this]{manual(false);});
  connect(&restore,&QPushButton::clicked,this,[this]{manual(true);});
  l=line();l->addWidget(&role);l->addWidget(&scan);l->addWidget(&reload);search.setPlaceholderText("搜索名称");l->addWidget(&search,1);kind.addItems({"全部物品","所有食物","全部消耗品","全部资源","其他物品","熟食","饮品","口粮","食材","制作","强化","种植","宝石","余烬","供品","药剂与消耗品","投掷物","扩展材料","奇物","特殊物品","其他（只读）"});l->addWidget(&kind);
  l=line();l->addWidget(&purse);l->addStretch();l->addWidget(new QLabel("目标总额"));gold.setRange(0,9999);silver.setRange(0,99);copper.setRange(0,99);
  for(auto*spin:{&gold,&silver,&copper}){spin->setMinimumWidth(100);l->addWidget(spin);}
  gold.setSuffix(" 金");silver.setSuffix(" 银");copper.setSuffix(" 铜");l->addWidget(&coinBtn);connect(&coinBtn,&QPushButton::clicked,this,[this]{coins();});
  l=line();l->addWidget(&scanLine);l->addStretch();auto diag=new QPushButton("导出脱敏诊断报告");l->addWidget(diag);
  connect(diag,&QPushButton::clicked,this,[this]{exportReport();});
  previous.setTextFormat(Qt::PlainText);previous.setWordWrap(true);previous.setStyleSheet("color:#ffd395");main->addWidget(&previous);
  bar.setFixedHeight(8);bar.setTextVisible(false);bar.setValue(0);main->addWidget(&bar);
  l=line();tabs.addTab("背包数量");tabs.addTab("材料增加");tabs.setExpanding(false);l->addWidget(&tabs);auto carry=new QPushButton("随身背包 · 主菜单");l->addWidget(carry);connect(carry,&QPushButton::clicked,this,[this]{carryMenu();});l->addStretch();
  l->addWidget(&skipQuantity);
  skipQuantity.setToolTip("仅针对背包数量和已有材料的增加。取消勾选即可恢复确认提示。");
  skipQuantity.setChecked(QSettings("CarryPlus","NRFTW36823").value("skipQuantityConfirm",false).toBool());
  connect(&skipQuantity,&QCheckBox::toggled,this,[](bool skip){
   QSettings("CarryPlus","NRFTW36823").setValue("skipQuantityConfirm",skip);
  });
  l=line();reading.setObjectName("status");l->addWidget(&reading);l->addStretch();for(int r:{2,3,5,10})xpRate.addItem(QString("%1 ×").arg(r),r);l->addWidget(&xpRate);l->addWidget(&xpButton);
  connect(&tabs,&QTabBar::currentChanged,this,[this]{amount.setText(adding()?"增加数量":"目标数量");if(ready)populate();note.setText(adding()?"新增未持有物品请返回主菜单，再点「随身背包」。＊ 为暂译，部分仅存在于资源中。":"选择已有物品后填写目标数量。");});
  auto verifyXP=new QPushButton("核对存档经验");l->addWidget(verifyXP);
  connect(verifyXP,&QPushButton::clicked,this,[this]{
   if(busy||editing||!ready||misses||selected["runtimeOnly"].toBool())return;
   auto data=carryCall({{"action","read"}});
   int v=data["saveXP"].toInt(-1);
   if(v<0||data["name"]!=selected["name"]||data["skin"]!=selected["skin"]||data["saveCoins"].toInt(-2)!=s.balance()){
    lastXP=-1;gain=0;updateXP();note.setText("存档结构或余额不匹配，请等自动保存后再核对。");return;
   }
   gain=lastXP>=0&&v>=lastXP?v-lastXP:0;lastXP=v;updateXP();
   note.setText("仅显示上次自动保存的经验，增量按两次读数计算。升级或跨多次奖励时请以游戏为准。");
  });
  connect(&xpButton,&QPushButton::clicked,this,[this]{toggleXP();});
  l=line();l->addWidget(&traitText);l->addStretch();for(int r:{2,3,5,10})traitRate.addItem(QString("%1 ×").arg(r),r);
  points.setAttribute(Qt::WA_ShowWithoutActivating);
  points.setAttribute(Qt::WA_QuitOnClose,false);
  points.setWindowTitle("CarryPlus · 职业点");
  points.setStyleSheet("background:#101923;color:#82ecd2;padding:3px 7px;font:bold 14px 'Microsoft YaHei UI';");
  showPoints.setToolTip("职业倍率开启时，在前台游戏窗口左上方显示当前可用职业点。");
  showPoints.setChecked(QSettings("CarryPlus","NRFTW36823").value("showPoints",true).toBool());
  connect(&showPoints,&QCheckBox::toggled,this,[this](bool on){
   QSettings("CarryPlus","NRFTW36823").setValue("showPoints",on);updateXP();
  });
  l->addWidget(&showPoints);l->addWidget(&traitRate);l->addWidget(&traitButton);
  connect(&traitButton,&QPushButton::clicked,this,[this]{toggleTrait();});
  categories.setObjectName("categories");categories.setAccessibleName("物品分类");
  categories.setExpanding(false);categories.setDrawBase(false);
  categories.setUsesScrollButtons(true);categories.setElideMode(Qt::ElideNone);
  categories.setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
  categories.setStyleSheet(R"(
   QTabBar#categories::tab{padding:6px 11px;background:#162734;color:#bdd0dd;border-bottom:2px solid #263e4e;}
   QTabBar#categories::tab:hover{background:#264359;color:white;}
   QTabBar#categories::tab:selected{background:#224c47;color:#adf7e2;border-bottom:2px solid #8ce2c4;}
   QTabBar#categories QToolButton{background:#263e4e;color:white;padding:0;border:0;}
  )");
  for(int i=0;i<kind.count();++i)categories.addTab(kind.itemText(i));
  main->addWidget(&categories);
  connect(&categories,&QTabBar::currentChanged,&kind,&QComboBox::setCurrentIndex);
  grid.setColumnCount(5);grid.setHorizontalHeaderLabels({"物品名称","分类","当前数量","上限","数量地址样本"});grid.horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);grid.setColumnWidth(4,175);grid.verticalHeader()->setDefaultSectionSize(34);grid.verticalHeader()->hide();grid.setSelectionBehavior(QAbstractItemView::SelectRows);grid.setSelectionMode(QAbstractItemView::SingleSelection);grid.setShowGrid(false);grid.setAlternatingRowColors(true);grid.setEditTriggers(QAbstractItemView::NoEditTriggers);main->addWidget(&grid,1);syncCategories();
  l=line();chosen.setObjectName("status");l->addWidget(&chosen,1);l->addWidget(&amount);value.setMinimum(1);value.setMinimumWidth(100);value.setAlignment(Qt::AlignCenter);l->addWidget(&value);l->addWidget(&cap);write.setObjectName("save");l->addWidget(&write);l->addWidget(&batchBtn);connect(&batchBtn,&QPushButton::clicked,this,[this]{batchDialog();});
  note.setWordWrap(true);note.setMinimumHeight(48);note.setObjectName("note");note.setText("进入单人国度后自动识别角色和背包。请选择已有物品，再输入目标数量。修改可能随游戏自动保存。");main->addWidget(&note);
  connect(&scan,&QPushButton::clicked,this,[this]{forgetRates();begin();});
  connect(&watcher,&QFutureWatcher<void>::finished,this,[this]{speed=QString::number(clock.elapsed()/1000.0,'f',1)+" 秒";busy=false;ready=s.error.isEmpty()&&s.alive()&&s.pid==linked;retryAt=QDateTime::currentMSecsSinceEpoch()+8500;if(ready){sessionStart=QDateTime::currentMSecsSinceEpoch();if(pending.pid&&!pending.samePlayer(linked,s.matched))forgetRates();attach(s.matched);realmStatus.setText(selected["runtimeOnly"].toBool()?"只读":"等待本地自动保存");}finishedScan();status.setText(ready?"已连接":!selected.contains("digest")?"等待角色匹配":"连接暂停 · 上次角色");note.setText(ready?"仅限私人单人国度。确认上方勾选并等待本次角色与国度共同保存后，才可实时修改。":s.error);if(ready){populate();if(selected["runtimeOnly"].toBool())note.setText("已定位运行中的角色，未匹配到本地角色文件，仅显示实时数据。");else if(s.direct&&selected["partial"].toBool())note.setText("已根据活动角色独立识别各项。存档操作不可用。");else if(s.inventoryOnly)note.setText("仅背包模式。已核对物品归属，金币、倍率和存档操作不可用。");else if(selected["partial"].toBool())note.setText("背包仅部分解析。已禁用存档操作，请核对角色和实时物品。");}controls();});

  connect(&kind,&QComboBox::currentIndexChanged,this,[this]{filter();grid.scrollToTop();});
  connect(&search,&QLineEdit::textChanged,this,[this]{filter();});
  connect(&grid,&QTableWidget::currentCellChanged,this,[this]{select();});
  connect(&cap,&QPushButton::clicked,this,[this]{value.setValue(value.maximum());});
  connect(&value,&QSpinBox::valueChanged,this,[this]{controls();});
  connect(&reload,&QPushButton::clicked,this,[this]{populate();});
  connect(&write,&QPushButton::clicked,this,[this]{submit();});
  connect(&timer,&QTimer::timeout,this,[this]{tick();});timer.start(500);controls();
 }
 void reset(bool keepPending=false){
  if(!keepPending)forgetRates();
  review.goal=0;traitWait=0;misses=0;
  realmFile.clear();pairedAt=sessionStart=0;bagMisses=0;realmStatus.setText("等待国度");
  {QSignalBlocker lock(&localOnly);localOnly.setChecked(false);}
  lastXP=selected["saveXP"].toInt(-1);gain=0;initialized=false;lastBalance=-1;sameRows=0;nextRows.clear();ready=false;stopBoth();entries.clear();grid.setRowCount(0);hasBatchRows=false;syncCategories();status.setText("未连接");bar.setValue(0);info.clear();select();
 }
 int index()const{int n=grid.currentRow();return n>=0&&n<entries.size()&&!grid.isRowHidden(n)?n:-1;}
 void controls(){
  bool idle=!busy&&!editing;int i=index();localOnly.setEnabled(ready&&idle&&!misses&&!selected["runtimeOnly"].toBool());bool ok=!bagMisses&&allowLive()&&idle&&i>=0&&!s.items.value(entries[i].id).locked&&grid.item(i,2)->text()!="请刷新"&&grid.item(i,4)->text()!="待稳定";
  scan.setEnabled(idle);role.setEnabled(idle);reload.setEnabled(ready&&idle);
  grid.setEnabled(!editing);search.setEnabled(!editing);kind.setEnabled(!editing);categories.setEnabled(!editing);cap.setEnabled(ok);value.setEnabled(ok);bool absent=ok&&entries[i].n==0;bool full=ok&&adding()&&entries[i].n>=s.items[entries[i].id].cap;
  write.setText(adding()?(absent?"请回主菜单新增":"增加到这一组"):"修改这一组");
  write.setEnabled(ok&&!full&&(adding()||entries[i].n!=value.value()));
  batchBtn.setVisible(!adding());batchBtn.setEnabled(idle&&!bagMisses&&!pending.pid&&allowLive()&&hasBatchRows);
  tabs.setEnabled(idle);updateXP();syncWallet();
 }
 void select(){
  int i=index();if(i>=0){auto c=entries[i];auto t=s.items[c.id];chosen.setText("【"+t.cat+"】"+t.name+(t.locked?"（只读）":"")+QString("   ·   当前 %1").arg(c.n));value.setRange(1,adding()?max(1,t.cap-c.n):t.cap);value.setValue(adding()?1:c.n);}
  else {chosen.setText("请选择一组物品");}controls();
 }
 // Keep stable indices shared with the dropdown. Counts are stack rows,
 // not total units. Include empty categories before a bag is connected.
 void syncCategories(const QHash<QString,int> &counts={}){
  QSignalBlocker lock(&categories);
  int active=kind.currentIndex();
  categories.setTabVisible(active,true);
  categories.setCurrentIndex(active);
  for(int i=0;i<kind.count();++i){
   auto label=kind.itemText(i);
   const int n=counts.value(label);
   categories.setTabVisible(i,counts.isEmpty()||i==0||i==active||n>0);
   if(i==0)label="全部";
   if(i==1)label="全部食物";
   if(!counts.isEmpty())label+="  "+QString::number(n);
   if(categories.tabText(i)!=label)categories.setTabText(i,label);
   categories.setTabToolTip(i,kind.itemText(i)+(counts.isEmpty()?QString():QString(" · %1 组").arg(n)));
  }
 }
 void filter(){
  static const QHash<QString,QString> pages={
   {"熟食","所有食物"},{"饮品","所有食物"},{"口粮","所有食物"},{"食材","所有食物"},
   {"药剂与消耗品","全部消耗品"},{"种植","全部消耗品"},{"投掷物","全部消耗品"},
   {"制作","全部资源"},{"强化","全部资源"},{"扩展材料","全部资源"},{"供品","全部资源"},
   {"宝石","其他物品"},{"余烬","其他物品"},{"奇物","其他物品"},{"特殊物品","其他物品"}
  };
  QHash<QString,int> counts;hasBatchRows=false;
  const auto query=search.text().trimmed();
  for(int i=0;i<entries.size();i++){
   auto m=s.items.value(entries[i].id);
   const auto page=pages.value(m.cat);
   bool fits=!kind.currentIndex()||kind.currentText()==m.cat||kind.currentText()==page;
   bool match=(m.name+" "+m.eng).contains(query,Qt::CaseInsensitive);
   if(match){
    ++counts[kind.itemText(0)];++counts[m.cat];
    if(!page.isEmpty())++counts[page];
   }
   grid.setRowHidden(i,!fits||!match);
   if(fits&&match&&!m.locked&&entries[i].n)hasBatchRows=true;
  }
  if(!entries.empty()&&counts.isEmpty())counts.insert(kind.itemText(0),0);
  syncCategories(counts);
  if(index()<0){grid.setCurrentCell(-1,-1);}select();
 }
 void begin(){
  reset(true);clock.start();busy=true;controls();misses=0;
  s.closeWrite();if(s.h){CloseHandle(s.h);s.h=nullptr;}s.pid=0;s.insight={};s.wallet={};s.matched={};s.who={};s.heroes.clear();s.bags.clear();s.latest=0;s.error.clear();s.progress=1;s.direct=false;s.liveItems=false;s.xpDetected=false;s.walletDetected=false;s.alternateOwner=0;s.corroborated=0;s.candidatesFound=0;s.activeCount=0;s.moving=0;s.blocksMissed=0;s.inventoryOnly=false;s.matchesFound=0;s.bagPages=0;s.bagCopies=0;s.timestamps=0;s.classPages=0;s.anchors=0;s.partial=0;s.issue=0;s.recent=0;s.folders=0;s.parsed=0;s.failed=0;++attempts;paintScan();
  status.setText("正在只读定位");note.setText("正在核对版本、角色和背包。请留在同一国度，进度见上方。");
  s.matching=s.verified=0;int id=0;watcher.setFuture(QtConcurrent::run([this,id]{s.locate(id);}));
 }
 void populate(){
  displaySample(s.sample());
 }
 void displaySample(const Sample &b){
  if(b.copies<4){grid.setRowCount(0);entries.clear();hasBatchRows=false;syncCategories();info.setText("背包未确认");return;}QSignalBlocker lock(&grid);
  grid.setRowCount(0);entries.clear();
  // Hidden read-only items remain in the live sample for identity and quorum checks.
  for(auto &[id,g]:b.groups)if(!s.items.value(id).hidden)for(auto&r:g.rows)entries<<Choice{id,r.seed,r.count};
  int total=entries.size(),locked=0;for(auto e:entries)if(s.items.value(e.id).locked)locked++;if(adding())for(auto id:s.items.keys())if(!s.items.value(id).locked&&!b.groups.count(id))entries<<Choice{id,0,0};
  sort(entries.begin(),entries.end(),[&](Choice a,Choice b){
   auto x=s.items.value(a.id),y=s.items.value(b.id);
   if(x.locked!=y.locked)return !x.locked;
   if(x.cat!=y.cat)return x.cat.localeAwareCompare(y.cat)<0;
   if(x.name!=y.name)return x.name.localeAwareCompare(y.name)<0;
   return tie(a.id,a.seed)<tie(b.id,b.seed);
  });
  info.setText(QString("%1    ·    %2 组已持有    ·    其中 %3 组只读").arg(speed).arg(total).arg(locked));
  for(auto c:entries){int i=grid.rowCount();grid.insertRow(i);auto t=s.items[c.id];auto r=lookup(b,c);
   QStringList row={t.name+(t.extra?" ＊":""),t.cat,c.n?QString::number(c.n):"未检测到",t.locked?"—":QString::number(t.cap),t.locked?"只读":(c.n?(r.locations.size()*3>=b.copies*2?hexloc(r.locations.first()+Layout::SlotQuantity):"待稳定"):"—")};
   for(int k=0;k<5;k++){auto z=new QTableWidgetItem(row[k]);z->setTextAlignment(Qt::AlignCenter);z->setToolTip(t.eng);grid.setItem(i,k,z);}
  }
  filter();
 }
 void tick(){
  if(pending.pid&&pending.elapsed.hasExpired(90000)){forgetRates();note.setText("倍率恢复已超时，请手动启用。");}
  if(busy){paintScan();return;}if(!ready)return;
  if(!s.alive()||!s.heartbeat()){
   ++misses;
   if(!s.alive())detachLive();
   else if(misses>=(anyRate()?16:3))detachLive(true);
   else {if(anyRate())note.setText("角色状态暂不可用，已暂停写入，等待复活。");controls();}
   return;
  }
  const int gap=misses;
  misses=0;
  s.refreshClassSet();
  if(!checkRealm()){detachLive(pairedAt&&QDateTime::currentMSecsSinceEpoch()-pairedAt>=45000);return;}
  if(gap&&anyRate())note.setText("已重新确认当前角色，继续监测倍率。");
  if(gap>=3&&traitFactor>1){
   const auto z=s.classProgress();
   if(!z.id||!s.consistent(z)){detachLive(true);return;}
   if(z.id==s.insight.active)s.clearInsight();
  }
  resumeRates();
  auto cur=s.sample();
  if(cur.copies<4){
   sameRows=0;++bagMisses;
   if(!s.direct&&bagMisses>=3){detachLive(true);return;}
   if(bagMisses==3&&!editing){grid.setRowCount(0);entries.clear();hasBatchRows=false;syncCategories();info.setText("背包未确认，请重新识别");}
  }else bagMisses=0;
  if(anyRate()&&!allowLive()){stopBoth();note.setText("连接状态变化，两种倍率均已关闭。");}
  if(rate>1&&!s.enableXP(rate)){detachLive(true);return;}
  if(traitFactor>1){
   auto z=s.classProgress();
   if(!z.id||!s.consistent(z)){
    // Do not amplify a partial frame or submit a failed write again.
    // Older snapshots can lag until the next autosave. Keep the baseline
    // for a plausible gain, but still require unanimity before writing.
    const auto &b=s.insight;
    const bool settling=z.id&&z.id==b.active&&z.total>b.before
      &&z.current-b.baseCurrent==z.total-b.before;
    if(++traitWait>=(settling?96:24)){detachLive(true);return;}
    if(traitWait==2)note.setText("职业数据同步中，保留倍率并等待稳定。");
   }else{
    if(traitWait>=2)note.setText("职业数据已同步。");
    traitWait=0;
    if(!s.boost(traitFactor)){stopTrait();note.setText("职业或点数发生变化，已停止职业倍率，请核对。");}
   }
  }
  controls();if(editing||bagMisses)return;
  review.update(cur,note);
  QString summary;int seen=0;bool update=false;
  for(auto &[id,g]:cur.groups)if(!s.items.value(id).hidden)for(auto &r:g.rows){
   summary+=QString("%1/%2/%3/%4;").arg(id).arg(r.seed).arg(r.count).arg(r.locations.size()*3>=cur.copies*2?1:0);
   seen++;
  }
  if(summary==nextRows)sameRows++;else{nextRows=summary;sameRows=1;}
  int oldRows=0;for(int i=0;i<entries.size();i++)if(entries[i].n){
   oldRows++;auto r=lookup(cur,entries[i]);if(r.count!=entries[i].n||grid.item(i,2)->text()=="请刷新"||(grid.item(i,4)->text()=="待稳定")!=(r.locations.size()*3<cur.copies*2))update=true;
  }
  if(sameRows>=2&&(update||oldRows!=seen)){
   int j=index(),wanted=value.value();Choice sel=j>=0?entries[j]:Choice{};populate();
   if(j>=0)for(int i=0;i<entries.size();i++){auto c=entries[i];if(c.id==sel.id&&c.seed==sel.seed&&c.n==sel.n){grid.setCurrentCell(i,0);value.setValue(wanted);break;}}
   controls();return;
  }
  for(int i=0;i<entries.size();i++){auto &c=entries[i];if(c.n==0&&!cur.groups.count(c.id))continue;auto r=lookup(cur,c);
   if(r.count!=c.n||(c.n==0&&cur.groups.count(c.id))){grid.item(i,2)->setText("请刷新");if(i==index())write.setEnabled(false);}
  }
 }
 bool confirmQuantity(const QString &name,int before,int goal){
  if(skipQuantity.isChecked())return true;
  QMessageBox box(QMessageBox::Question,"确认修改数量",
   QString("%1   /   %2    %3 → %4\n\n仅限单人国度。修改可能自动保存，确认写入？").arg(s.who.name,name).arg(before).arg(goal),
   QMessageBox::Yes|QMessageBox::No,this);
  box.setTextFormat(Qt::PlainText);
  box.button(QMessageBox::Yes)->setText("确认修改");
  box.button(QMessageBox::No)->setText("取消");
  box.setDefaultButton(QMessageBox::No);
  auto remember=new QCheckBox("记住我的选择，以后修改已有物品数量不再询问");
  box.setCheckBox(remember);
  if(box.exec()!=QMessageBox::Yes)return false;
  if(remember->isChecked())skipQuantity.setChecked(true);
  return true;
 }
 void submit(){
  int i=index();if(i<0||editing||bagMisses||!allowLive()||s.items.value(entries[i].id).locked)return;
  auto c=entries[i];int goal=value.value()+(adding()?c.n:0);auto name=s.items[c.id].name;
  if(adding()&&!c.n){carryMenu(name);return;}
  editing=true;controls();
  bool yes=confirmQuantity(name,c.n,goal);
  if(!yes||!allowLive()||!checkRealm()||bagMisses||!s.heartbeat(true)){
   editing=false;controls();if(yes)note.setText("角色或背包尚未稳定，未写入。请等游戏恢复运行再试。");return;
  }
  apply(c,goal);
 }
 void closeEvent(QCloseEvent *e)override{s.cancel=true;watcher.waitForFinished();stopBoth();e->accept();}
};
int main(int argc,char**argv){QApplication app(argc,argv);app.setStyle("Fusion");
 bool test=app.arguments().contains("--check")||app.arguments().contains("--audit");
 if(!test){
  App w;w.show();QTimer::singleShot(0,&w,[&w]{w.startAuto();});return app.exec();
 }
 selected=carryCall({{"action","read"}});
 if(!selected.contains("digest"))return 9;
 App w;
 if(app.arguments().contains("--check"))return w.role.count()==1&&!w.role.currentText().isEmpty()&&carryCall({{"action","read"}}).contains("digest")&&!w.write.isEnabled()&&!w.s.h&&!w.s.wh?0:1;
 if(app.arguments().contains("--audit")){
  w.s.locate(1);if(!w.s.error.isEmpty()||w.s.wh)return 2;
  w.ready=true;QFile log("scan-check.txt");if(!log.open(QFile::WriteOnly))return 3;
  QTextStream out(&log);
  for(int j=0;j<4;j++){
   Sleep(750);if(!w.s.heartbeat())return 4;
   w.populate();auto snap=w.s.sample();
   auto cls=w.s.classProgress();
   out<<"xpReady "<<w.s.xpReady()<<" saveXP "<<selected["saveXP"].toInt(-1)<<"\n";
   out<<"class "<<cls.id<<" "<<cls.current<<" "<<cls.total<<" "<<w.s.insight.classes.size()<<"\n";
   out<<w.s.who.name<<" "<<w.s.balance()<<" "<<snap.copies<<" "<<w.entries.size()<<"\n";
   int visible=0;
   for(auto &[id,g]:snap.groups)if(!w.s.items.value(id).hidden)visible+=int(g.rows.size());
   if(w.grid.rowCount()!=visible||w.entries.size()!=visible||snap.copies<4)return 5;
   int i=0;for(auto c:w.entries){
    auto r=lookup(snap,c);bool locked=w.s.items.value(c.id).locked;
    if(r.count!=c.n||r.locations.size()!=snap.copies||w.grid.item(i,2)->text().toInt()!=c.n)return 6;
    w.grid.setCurrentCell(i,0);
    if(locked&&(w.write.isEnabled()||w.value.isEnabled()))return 7;
    out<<QByteArray((char*)&c.id,8).toHex()<<" "<<c.seed<<" "<<c.n<<" "<<locked<<"\n";i++;
   }
  }
  return w.s.wh?8:0;
 }
 w.show();return app.exec();}
