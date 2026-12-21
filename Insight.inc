// 36823 Quantum component pages. Only support the first entity in an
 // eight-entry page. Match the live hero and every page by generation + id.
 struct Insight {
  U witness=0,lagging=0;
  U owner=0;
  QList<U> classes,stats;
  int before=0,baseCurrent=0,seen=0,extra=0,earned=0;
  QElapsedTimer quiet;
  QElapsedTimer split;
  int active=0;
 } insight;
 static bool classPage(const char*p){
  unsigned id=d(p+808);
  if(!id||id>=43||!(q(p+64+16*id)>>63)||d(p+812)>1)return false;
  for(int j=0;j<43;j++){
   auto t=p+64+16*j;
   if(d(t+12)||get<quint16>(t+8)>get<quint16>(t+10)||get<quint16>(t+10)>60000)return false;
  }
  return true;
 }
 static bool statPage(const char*p){
  for(int off:{64,72,80})if(d(p+off)<65536||d(p+off)>65536*5000u)return false;
  return d(p+1308)<=1;
 }
 // A separate allocation can retain a single copy of the same entity.
 // Only discard one isolated edge outside a complete eight-page cluster.
 static void excludeIsolatedClassCopy(QList<U>& pages,U *witness=nullptr){
  constexpr U stride=760*8;
  if(pages.size()!=9)return;
  std::sort(pages.begin(),pages.end());
  const bool first=pages[1]-pages[0]>stride*32;
  const bool last=pages[8]-pages[7]>stride*32;
  if(first==last)return;
  auto group=pages.mid(first?1:0,8);
  for(int i=1;i<8;++i){
   U offset=group[i]-group[0];
   if(group[i]==group[i-1]||offset%stride||offset>stride*32)return;
  }
  if(witness)*witness=first?pages.first():pages.last();
  pages=group;
 }
 void findInsight(const vector<U>&refs){
  insight={};if(!alternateOwner||heroes.empty())return;
  U owner=alternateOwner;
  for(auto h:heroes){U v=0;if(!rd(h.a-3248,&v,8)||v!=owner)return;}
  insight.owner=owner;
  char v[1312];
  for(U a:refs){
   if(a%64||!rd(a,v,sizeof v)||q(v)!=owner)continue;
   if(classPage(v))insight.classes<<a;
   if(statPage(v))insight.stats<<a;
  }
  auto grouped=[](const QList<U>& list,U stride,int minimum=8){
   if(list.size()<minimum||list.size()>12)return false;
   for(U a:list)if((a-list.first())%stride||a-list.first()>stride*32)return false;
   return true;
  };
  // A verified active entity can have seven class pages and no matching stat pages.
  // Keep the original paired-page requirement for legacy discovery.
  if(direct){
   excludeIsolatedClassCopy(insight.classes,&insight.witness);
   if(!grouped(insight.classes,760*8,7)){insight={};return;}
   refreshClassSet();
   if(!consistent(classProgress()))insight={};
  }else if(!grouped(insight.classes,760*8)||!grouped(insight.stats,1256*8)||insight.stats.size()!=insight.classes.size())insight={};
 }
 struct Progress{int id=0,current=0,total=0;};
 // Accept eight agreeing pages in one cluster, or seven with an isolated
 // read-only witness. Never write to the stale page until it catches up.
 void refreshClassSet(){
  auto &b=insight;
  if(!direct||!b.owner||b.owner!=alternateOwner)return;
  auto z=classProgress();
  if(!z.id)return;
  const I value=I(z.current)|(I(z.total)<<16);
  auto readPair=[&](U a,I &pair){
   char v[816];
   if(!rd(a,v,sizeof v)||q(v)!=b.owner||!classPage(v)||d(v+808)!=I(z.id))return false;
   pair=d(v+72+16*z.id);return true;
  };
  I pair=0;
  if(b.lagging){
   if(!readPair(b.lagging,pair)||pair==value||int(pair>>16)>=z.total||
      z.total-int(pair>>16)!=z.current-int(pair&65535)){
    b.classes.append(b.lagging);b.lagging=0;
   }
   return;
  }
  if(b.witness){
   if(b.classes.size()!=8||!readPair(b.witness,pair)||pair!=value)return;
  }else if(b.classes.size()!=9)return;
  U stale=0;
  for(U a:b.classes){
   if(!readPair(a,pair))return;
   if(pair==value)continue;
   if(stale||int(pair>>16)>=z.total||z.total-int(pair>>16)!=z.current-int(pair&65535))return;
   if(!b.witness&&b.active&&(z.id!=b.active||int(pair>>16)>b.before||
       z.total-b.before!=z.current-b.baseCurrent))return;
   stale=a;
  }
  if(stale){b.classes.removeOne(stale);b.lagging=stale;}
 }
 Progress classProgress(int *splitClass=nullptr)const{
  if(splitClass)*splitClass=0;
  Progress z;char v[816];map<I,int> votes;
  for(U a:insight.classes){
   if(!rd(a,v,sizeof v)||q(v)!=insight.owner||!classPage(v))return {};
   int id=d(v+808);auto t=v+72+16*id;
   if(!z.id)z.id=id;
   if(z.id!=id)return {};
   ++votes[d(t)];
  }
  for(auto [pair,count]:votes)if(count*2>insight.classes.size())
   return {z.id,int(pair&65535),int(pair>>16)};
  // A reward can be halfway through propagation. Do not choose a side.
  if(splitClass&&votes.size()==2&&votes.begin()->second==votes.rbegin()->second)
   *splitClass=z.id;
  return {};
 }
 // Only amplify settled gains. Spending, respec, class changes and
 // incomplete frame sets never count as income.
 bool consistent(Progress z)const{
  char v[816];
  if(!z.id||!insight.owner||(alternateOwner?alternateOwner!=insight.owner:(bags.empty()||bags.first().owner!=insight.owner)))return false;
  for(const auto &hero:heroes){
   U owner=0;if(!rd(hero.a-3248,&owner,8)||owner!=insight.owner)return false;
  }
  for(U a:insight.classes){
   if(!rd(a,v,sizeof v)||q(v)!=insight.owner||!classPage(v)||d(v+808)!=I(z.id)
      ||d(v+72+16*z.id)!=(I(z.current)|(I(z.total)<<16)))return false;
  }
  return true;
 }
 bool boost(int factor){
  if(factor!=2&&factor!=3&&factor!=5&&factor!=10)return false;
  int splitClass=0;
  auto z=classProgress(&splitClass);auto &b=insight;
  if(splitClass&&splitClass==b.active&&b.owner==alternateOwner&&ownerValid()){
   if(!b.split.isValid())b.split.start();
   b.quiet.restart();
   return b.split.elapsed()<1500;
  }
  b.split.invalidate();
  if(!z.id||!b.owner||(alternateOwner?alternateOwner!=b.owner:(bags.empty()||bags.first().owner!=b.owner)))return false;
  if(!b.active){
   if(!consistent(z)||z.total>=60000)return false;
   b.active=z.id;b.before=b.seen=z.total;b.baseCurrent=z.current;
   b.extra=b.earned=0;b.quiet.start();return true;
  }
  int delta=z.total-b.before;
  // Spending settled points is not a gain. Keep the multiplier without
  // awarding anything or transferring the baseline to a different class.
  if(z.id==b.active&&!delta&&z.current<b.baseCurrent&&consistent(z)){
   b.baseCurrent=z.current;b.seen=b.before;b.extra=b.earned=0;return true;
  }
  if(z.id!=b.active||delta<0||z.current-b.baseCurrent!=delta)return false;
  if(!delta)return true;
  if(b.seen!=z.total){b.seen=z.total;b.quiet.restart();return true;}
  if(b.quiet.elapsed()<650||!consistent(z))return b.quiet.elapsed()<12000;
  int extra=min(60000-z.total,delta*(factor-1));
  // A concurrent XP multiplier owns the existing write handle until reset.
  bool keep=wh!=nullptr;
  if(!extra||!writable())return false;
  auto cleanup=qScopeGuard([&]{if(!keep)closeWrite();});
  I from=I(z.current)|(I(z.total)<<16);
  I to=I(z.current+extra)|(I(z.total+extra)<<16);
  // Advance the baseline first. A partial write stops the session, never retry it.
  b.before=b.seen=z.total+extra;b.baseCurrent=z.current+extra;
  for(U a:b.classes){
   char v[816];SIZE_T n=0;
   if(!rd(a,v,sizeof v)||q(v)!=b.owner||!classPage(v)||d(v+808)!=I(z.id))return false;
   I now=d(v+72+16*z.id);
   if(now==to)continue;
   if(now!=from||!WriteProcessMemory(wh,(void*)(a+72+16*z.id),&to,4,&n)||n!=4)return false;
  }
  // The game can copy an older frame during settlement. Only re-read here.
  for(int attempt=0;!consistent({z.id,b.baseCurrent,b.before});++attempt){
   if(attempt>=25||!alive())return false;
   Sleep(10);
  }
  b.earned=delta;b.extra=extra;
  return true;
 }
 void clearInsight(){
  insight.active=0;
  insight.split.invalidate();
 }
