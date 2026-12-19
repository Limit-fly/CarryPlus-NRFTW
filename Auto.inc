 QPushButton backup{"备份存档"},restore{"恢复原本存档"};
 QLabel snapshot,source;
 DWORD linked=0;
 qint64 retryAt=0;
 bool backed=false;
 static DWORD gamePid(QString *path=nullptr){
  HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
  if(h==INVALID_HANDLE_VALUE)return MAXDWORD;
  DWORD pid=0;PROCESSENTRY32W e{};e.dwSize=sizeof e;
  if(Process32FirstW(h,&e))do{
   if(_wcsicmp(e.szExeFile,L"NoRestForTheWicked.exe"))continue;
   pid=pid?MAXDWORD:e.th32ProcessID;
  }while(Process32NextW(h,&e));
  else pid=MAXDWORD;
  CloseHandle(h);
  if(path&&pid&&pid!=MAXDWORD){
   HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
   if(!p)return MAXDWORD;
   wchar_t buf[32768];DWORD n=32768;
   bool ok=QueryFullProcessImageNameW(p,0,buf,&n);CloseHandle(p);
   if(!ok)return MAXDWORD;
   *path=QString::fromWCharArray(buf,n);
  }
  return pid;
 }
 static void bindPath(const QString &game,const QString &file){
  _wputenv_s(L"CARRY_GAME",reinterpret_cast<LPCWSTR>(game.utf16()));
  _wputenv_s(L"CARRY_FILE",reinterpret_cast<LPCWSTR>(file.utf16()));
 }
 QJsonObject request(QString action){
  return {{"action",action},{"name",selected["name"]},{"skin",selected["skin"]}};
 }
 void showBackup(QJsonObject result){
  backed=!result["snapshot"].toString().isEmpty();
  snapshot.setText(backed?"手动备份  "+result["stamp"].toString():result["exists"].toBool()?"备份不可用":"未手动备份");
  controls();
 }
 void attach(QJsonObject data){
  selected=data;
  if(data["runtimeOnly"].toBool()){
   bindPath(qEnvironmentVariable("CARRY_GAME"),{});
   role.clear();role.addItem("活动角色（只读）");source.clear();source.setToolTip({});
   backed=false;lastXP=-1;snapshot.setText("未关联存档");return;
  }
  QString file=data["path"].toString(),game=qEnvironmentVariable("CARRY_GAME");
  bindPath(game,file);
  QSettings settings("CarryPlus","NRFTW36823");
  settings.setValue("lastFile",data["partial"].toBool()?QString():file);settings.setValue("lastGame",game);
  auto folder=QFileInfo(file).absoluteDir();
  QString version=folder.dirName();folder.cdUp();folder.cdUp();
  source.setText(folder.dirName()+" / "+version);
  source.setToolTip(QDir::toNativeSeparators(file));
  role.clear();role.addItem(data["name"].toString());
  lastXP=data["saveXP"].toInt(-1);
  if(data["partial"].toBool()){
   backed=false;snapshot.setText("部分解析 · 禁用存档操作");controls();
  }else showBackup(carryCall(request("status")));
 }
 void poll(){
  if(busy||editing||QApplication::activeModalWidget())return;
  QString game;DWORD pid=gamePid(&game);
  if(pid!=linked){
   reset();s.closeWrite();linked=pid;retryAt=0;
   if(pid){
    selected={};backed=false;role.clear();role.addItem("等待识别");snapshot.clear();source.clear();
    bindPath(game,{});
   }
   controls();
  }
  if(!pid){status.setText(!selected.contains("digest")?"等待游戏启动":"游戏已退出 · 上次角色");return;}
  if(pid==MAXDWORD){status.setText("无法确认唯一游戏进程");return;}
  if(!ready&&QDateTime::currentMSecsSinceEpoch()>=retryAt)begin();
 }
 void manual(bool recover){
  if(busy||editing||anyRate()||!selected.contains("digest")||linked!=gamePid())return;
  if(recover&&(ready||!backed||(s.alive()&&s.heartbeat()))){note.setText("恢复前请先回标题主菜单，等待保存完成。");return;}
  auto state=carryCall(request("status"));showBackup(state);
  if(state.contains("error")||(recover&&!backed)){note.setText(state["error"].toString("未找到有效的手动备份。"));return;}
  QString msg=recover?"恢复至 "+state["stamp"].toString()+"，该角色之后的进度将丢失。请确保已回标题主菜单或关闭游戏，且同步已完成。":state["exists"].toBool()?"用最近落盘的角色进度替换原有手动备份？":"备份上一次游戏保存的角色进度？尚未保存的实时改动不会包含在内。";
  if(QMessageBox::question(this,recover?"恢复原本存档":"备份存档",role.currentText()+"\n"+msg,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
  if(linked!=gamePid()||busy||editing||(recover&&ready))return;
  auto cmd=request(recover?"restore":"backup");
  cmd["digest"]=state["digest"];cmd["snapshot"]=state["snapshot"];cmd["overwrite"]=state["exists"];cmd["mainmenu"]=recover;
  auto result=carryCall(cmd);
  if(result.contains("error")){note.setText(result["error"].toString());return;}
  showBackup(result);
  if(recover){lastXP=-1;gain=0;}
  note.setText(recover?"已恢复并校验角色文件。请重新进入国度。":"已备份并校验当前角色文件。");
  retryAt=QDateTime::currentMSecsSinceEpoch()+6000;
 }
 void startAuto(){
  if(!gamePid()){
   QSettings settings("CarryPlus","NRFTW36823");
   QString game=settings.value("lastGame").toString(),file=settings.value("lastFile").toString();
   if(QFileInfo::exists(game)&&QFileInfo::exists(file)){
    bindPath(game,file);auto data=carryCall({{"action","read"}});
    if(data.contains("digest"))attach(data);
   }
  }
  auto monitor=new QTimer(this);
  connect(monitor,&QTimer::timeout,this,[this]{poll();});monitor->start(1800);poll();
 }
