#include <QtWidgets>
#undef main
#undef NOMINMAX
#define main guiMain
#include "../CarryPlus.cpp"
#undef main
int qMain(int argc,char**argv){
 QApplication app(argc,argv);QTemporaryDir tmp;
 {
  QLabel note;Sample cur;cur.copies=9;
  Row row{7,11,13,{1,2,3,4,5,6,7,8}};
  cur.groups[7].rows={{7,12,99,{1,2,3,4,5,6,7,8,9}},row};
  App::StackReview review{{7,11,2},13,0,"food","",{}};
  review.age.start();review.update(cur,note);
  if(!review.goal||!note.text().contains("8/9"))return 41;
  auto previous=review;
  cur.groups[7].rows.last().locations<<9;
  review.update(cur,note);
  if(review.goal||!note.text().contains("回读一致"))return 42;
  note.setText("new");previous.update(cur,note);
  if(previous.goal||note.text()!="new")return 43;
  cur.copies=8;cur.groups[7].rows.last().locations.removeLast();
  previous={{7,11,2},13,9,"food","new",{}};previous.age.start();previous.update(cur,note);
  if(previous.goal||note.text().contains("回读一致"))return 44;
 }
 {
  App w;Sample snap;snap.copies=4;
  w.s.items.insert(1,Material{"food","food",99});
  w.s.items.insert(2,Material{"weapon","gear",1,"",false,true});
  snap.groups[1].rows={{1,21,3,{1,2,3,4}},{1,22,4,{5,6,7,8}}};
  snap.groups[2].rows={{2,23,1,{9,10,11,12}}};
  App::Target a{{1,21,3},9},b{{1,22,4},10};
  if(!w.validBatch({a,b},snap)||w.validBatch({a,a},snap)||w.validBatch({},snap))return 45;
  for(App::Target bad:QList<App::Target>{{{2,23,1},2},{{1,21,3},100},{{1,21,2},9},{{1,22,4},0},{{1,20,3},9}})
   if(w.validBatch({bad},snap))return 46;
  snap.groups[1].rows.last().locations.removeLast();
  if(w.validBatch({a,b},snap))return 47;
 }
 {
  App w;Sample bag;bag.copies=4;
  w.s.items.insert(1,Material{"蘑菇汤","熟食",99,"soup"});
  w.s.items.insert(2,Material{"铜矿石","制作",99,"copper"});
  w.s.items.insert(3,Material{"长剑","其他（只读）",1,"sword",false,true});
  w.s.items.insert(4,Material{"红宝石","宝石",99,"ruby"});
  bag.groups[1].rows={{1,12,5,{1,2,3,4}},{1,13,9,{5,6,7,8}}};
  bag.groups[2].rows={{2,15,2,{9,10,11,12}}};
  bag.groups[3].rows={{3,16,1,{13,14,15,16}}};
  w.displaySample(bag);
  auto visible=[&]{int n=0;for(int i=0;i<w.grid.rowCount();i++)if(!w.grid.isRowHidden(i))++n;return n;};
  const int craft=w.kind.findText("制作"),gems=w.kind.findText("宝石");
  w.categories.setCurrentIndex(craft);
  if(w.kind.currentIndex()!=craft||visible()!=1||!w.hasBatchRows)return 51;
  w.kind.setCurrentIndex(1);
  if(w.categories.currentIndex()!=1||visible()!=2)return 52;
  w.search.setText("copper");
  if(visible()||w.hasBatchRows||!w.categories.isTabVisible(craft))return 53;
  w.categories.setCurrentIndex(craft);
  if(visible()!=1)return 54;
  w.search.clear();w.kind.setCurrentText("其他（只读）");
  if(visible()!=1||w.hasBatchRows)return 55;
  w.tabs.setCurrentIndex(1);w.displaySample(bag);
  w.categories.setCurrentIndex(gems);
  if(visible()!=1||w.kind.currentIndex()!=gems)return 56;
  w.reset();if(!w.categories.isTabVisible(craft)||w.hasBatchRows)return 57;
 }
 {
  App w;Sample bag;bag.copies=4;
  w.s.loadCatalog();w.tabs.setCurrentIndex(1);w.displaySample(bag);
  if(w.entries.size()!=392)return 58;
  QSet<U> seen;
  const QMap<QString,int> expected={{"所有食物",97},{"全部消耗品",55},{"全部资源",155},{"其他物品",85}};
  for(auto it=expected.begin();it!=expected.end();++it){
   w.kind.setCurrentText(it.key());int n=0;
   for(int i=0;i<w.entries.size();++i)if(!w.grid.isRowHidden(i)){
    auto id=w.entries[i].id;
    if(seen.contains(id)||w.kind.findText(w.s.items.value(id).cat)<0)return 59;
    seen.insert(id);++n;
   }
   if(n!=it.value()||w.hasBatchRows)return 60;
  }
  if(seen.size()!=392)return 61;
 }
 QList<U> cluster;
 for(U index:{0,1,2,3,7,10,11,12})cluster.append(1000000+6080*index);
 for(U stray:{64,10000000}){
  auto pages=cluster;pages.insert(4,stray);
  Live::excludeIsolatedClassCopy(pages);
  if(pages!=cluster)return 26;
 }
 for(auto pages:{cluster+QList<U>{64,10000000},cluster+QList<U>{1000064},
                 cluster.mid(1)+QList<U>{64},cluster+QList<U>{1000000}}){
  std::sort(pages.begin(),pages.end());
  const auto original=pages;
  Live::excludeIsolatedClassCopy(pages);
  if(pages!=original)return 27;
 }
 App w;w.timer.stop();Live&s=w.s;w.linked=s.pid=GetCurrentProcessId();
 s.h=OpenProcess(PROCESS_VM_READ|SYNCHRONIZE,FALSE,s.pid);
 if(!s.h||!tmp.isValid())return 1;
 U frames[4][450]={},pages[8][102]={};
 s.insight.owner=s.alternateOwner=42;s.who.skin=QByteArray(50,0);s.direct=true;
 for(auto &f:frames){
  f[0]=42;f[395]=65536;f[402]=200000;
  s.heroes.append(Hero{U(f)+3248,200000,false});
 }
 s.latest=200000;
 for(auto &p:pages){
  p[0]=42;p[68]=1ull<<63;p[69]=0xA000A;p[101]=30;s.insight.classes.append(U(p));
 }
 auto file=[&](QString name,qint64 ms){
  QFile f(tmp.filePath(name+".cerimal"));
  if(!f.open(QFile::WriteOnly)||!f.setFileTime(QDateTime::fromMSecsSinceEpoch(ms),QFile::FileModificationTime))abort();
  return f.fileName();
 };
 auto now=QDateTime::currentMSecsSinceEpoch();
 w.sessionStart=now-9000;w.ready=true;
 selected={{"path",file("Character_A",now-7000)},{"skin",QString(100,'0')}};
 file("Realm_A",now-7000);w.localOnly.setChecked(true);
 if(!w.checkRealm()||!w.allowLive())return 2;
 auto tick=[&](){for(auto &f:frames)f[402]+=1092;w.tick();};
 if(!s.enableXP(5)||!s.boost(10))return 3;
 w.rate=5;w.traitFactor=10;
 for(int i=0;i<10;i++)w.tick();
 if(!w.ready||w.allowLive()||w.rate!=5||w.traitFactor!=10)return 4;
 tick();if(!w.allowLive()||w.traitFactor!=10||w.rate!=5)return 5;
 pages[3][101]=0;tick();tick();pages[3][101]=30;tick();
 if(w.traitFactor!=10||w.traitWait)return 6;
 for(auto &p:pages)p[69]=0xA0008;
 tick();if(w.traitFactor!=10||s.insight.baseCurrent!=8)return 7;
 for(int i=0;i<16;i++)w.tick();
 if(w.ready||!w.pending.pid||w.anyRate()||w.localOnly.isChecked())return 8;
 auto pending=w.pending;
 for(auto &f:frames)if(f[395]!=65536)return 9;
 // Relocate both component arrays as on a newly resolved entity.
 U movedFrames[4][450]={},movedPages[8][102]={};
 memcpy(movedFrames,frames,sizeof frames);memcpy(movedPages,pages,sizeof pages);
 s.heroes.clear();s.insight={};s.insight.owner=s.alternateOwner=77;
 for(auto &f:movedFrames){f[0]=77;s.heroes.append(Hero{U(f)+3248,s.latest,false});}
 for(auto &p:movedPages){p[0]=77;s.insight.classes.append(U(p));}
 auto step=[&](){for(auto &f:movedFrames)f[402]+=1092;w.tick();};
 w.ready=true;w.sessionStart=now-5000;
 w.resumeRates();if(w.anyRate())return 10;
 file("Character_A",now-3000);file("Realm_A",now-3000);
 for(auto &p:movedPages)p[69]=0xF000D;
 step();if(w.pending.pid||!w.allowLive()||w.rate!=5||w.traitFactor!=10||s.insight.before!=15||s.insight.extra)return 11;
 for(auto &p:movedPages)p[69]=0x10000E;
 step();Sleep(720);step();step();
 if(s.classProgress().total!=25||s.classProgress().current!=23)return 12;
 // Two older snapshots lag beyond the old 24-tick disconnect threshold.
 for(int i=0;i<6;i++)movedPages[i][69]=0x1A0018;
 for(int i=0;i<40;i++)step();
 if(!w.ready||w.rate!=5||w.traitFactor!=10||w.traitWait!=40)return 23;
 for(int i=0;i<8;i++)if(movedPages[i][69]!=(i<6?0x1A0018:0x190017))return 24;
 for(auto &p:movedPages)p[69]=0x1A0018;
 step();Sleep(720);step();step();
 if(!s.consistent({30,33,35})||w.traitWait||s.insight.extra!=9)return 25;
 // One old page is quarantined only with independent corroboration.
 U witness[102];memcpy(witness,movedPages[0],sizeof witness);
 s.insight.witness=U(witness);
 for(int i=1;i<8;i++)movedPages[i][69]=0x240022;
 step();if(s.insight.lagging||!w.traitWait)return 28;
 witness[69]=0x240022;
 step();Sleep(720);step();
 if(s.insight.lagging!=U(movedPages[0])||!s.consistent({30,43,45})
    ||movedPages[0][69]!=0x230021||witness[69]!=0x240022)return 29;
 movedPages[0][69]=0x2D002B;
 step();if(s.insight.lagging||s.insight.classes.size()!=8)return 30;
 // A ninth page in the same allocation may stay at the previous balance.
 s.insight.witness=0;witness[69]=0x2D002B;s.insight.classes.append(U(witness));
 for(int i=0;i<7;i++)movedPages[i][69]=0x3A0038;
 step();if(s.insight.lagging||!w.traitWait)return 31;
 movedPages[7][69]=0x3A0038;
 step();Sleep(720);step();step();
 if(s.insight.lagging!=U(witness)||witness[69]!=0x2D002B||
    !s.consistent({30,173,175})||s.insight.extra!=117)return 32;
 witness[69]=0xAF00AD;
 step();if(s.insight.lagging||s.insight.classes.size()!=9)return 33;
 w.stopBoth();if(w.anyRate())return 13;
 w.pending=pending;w.realmFile="Realm_B.cerimal";w.resumeRates();if(w.pending.pid||w.anyRate())return 14;
 w.realmFile=pending.realm;w.pending=pending;selected["path"]="other";w.resumeRates();if(w.pending.pid||w.anyRate())return 15;
 selected["path"]=pending.path;w.pending=pending;w.pending.pid++;w.resumeRates();if(w.pending.pid||w.anyRate())return 16;
 w.pending=pending;w.cancelResume.click();if(w.pending.pid)return 17;
 w.pending=pending;selected["runtimeOnly"]=true;w.resumeRates();if(w.anyRate()||w.pending.pid)return 18;
 for(auto &f:frames)if(f[395]!=65536)return 19;
 for(auto &p:pages)if(p[69]!=0xA0008)return 20;
 selected["runtimeOnly"]=false;
 w.pending=pending;selected["skin"]="changed";w.resumeRates();if(w.anyRate()||w.pending.pid)return 21;
 selected["skin"]=pending.skin;
 w.pending=pending;w.pending.profession=31;w.resumeRates();
 if(w.traitFactor!=1||w.rate!=5||w.pending.pid)return 22;
 w.stopBoth();
 return 0;
}
