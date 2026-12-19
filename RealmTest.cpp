#include <QtWidgets>
#undef main
#undef NOMINMAX
#define main guiMain
#include "CarryPlus.cpp"
#undef main
int qMain(int argc,char**argv){
 QApplication app(argc,argv);
 QTemporaryDir dir;App w;
 QTextStream t(stdout);
 auto file=[&](QString name,int ms){QFile f(dir.filePath(name+".cerimal"));if(!f.open(QFile::WriteOnly)||!f.setFileTime(QDateTime::fromMSecsSinceEpoch(w.sessionStart+ms),QFile::FileModificationTime))abort();return f.fileName();};
 w.sessionStart=QDateTime::currentMSecsSinceEpoch()-10000;w.ready=true;
 selected["path"]=file("Character_1",-2000);file("Realm_A",-2000);
 w.localOnly.setChecked(true);
 if(!w.checkRealm()||w.allowLive())return 1;
 t<<"stale rejected"<<Qt::endl;
 file("Character_1",100);file("Realm_A",104);if(!w.checkRealm()||!w.allowLive())return 2;
 t<<"paired ok"<<Qt::endl;
 file("Character_1",3000);file("Realm_B",3001);
 if(w.checkRealm())return 3;
 w.detachLive();if(w.ready||w.localOnly.isChecked()||w.allowLive())return 4;
 t<<"switched session cleared"<<Qt::endl;
 w.sessionStart=QDateTime::currentMSecsSinceEpoch()-5000;w.ready=true;
 selected["path"]=file("Character_2",200);file("Realm_B",202);
 if(!w.checkRealm()||w.allowLive())return 5;
 w.localOnly.setChecked(true);if(!w.allowLive())return 6;
 t<<"new player re-confirmed"<<Qt::endl;
 file("Character_2",3000);file("Realm_A",3001);file("Realm_B",3002);
 if(w.checkRealm())return 7;
 t<<"ambiguous rejected"<<Qt::endl;
 return 0;
}
