static QJsonObject carryCall(QJsonObject cmd){
 QProcess p;
 auto base=QCoreApplication::applicationDirPath()+"/data/bag23";
 p.setWorkingDirectory(base);
 p.start(QStandardPaths::findExecutable("python.exe"),{"-I","-B","-X","utf8",base+"/carry.py"});
 if(!p.waitForStarted(3000))return {{"error","无法启动本机 Python"}};
 p.write(QJsonDocument(cmd).toJson(QJsonDocument::Compact));p.closeWriteChannel();
 if(!p.waitForFinished(15000)){p.kill();p.waitForFinished();return {{"error","回读超时，请重新查看角色文件，勿重复提交"}};}
 auto result=QJsonDocument::fromJson(p.readAllStandardOutput()).object();
 if(result.isEmpty())return {{"error","未取得有效结果，勿重复提交。"+QString::fromUtf8(p.readAllStandardError()).right(240)}};
 return result;
}
void carryMenu(QString initial={}){
 if(busy||editing||rate!=1){QMessageBox::information(this,"暂时不能新增","请先停止经验倍率并等待定位结束。");return;}
 if(ready&&s.heartbeat()){QMessageBox::information(this,"请先返回主菜单","检测到角色仍在国度中。请先返回标题主菜单，等待保存完成。");return;}
 auto data=carryCall({{"action","read"}});
 if(!data.contains("error")&&(data["name"]!=selected["name"]||data["skin"]!=selected["skin"])){QMessageBox::warning(this,"角色变化","请重新启动并选择角色");return;}
 if(data.contains("error")){QMessageBox::warning(this,"无法读取角色",data["error"].toString());return;}
 QFile file(":/live.json");if(!file.open(QFile::ReadOnly))return;
 auto all=QJsonDocument::fromJson(file.readAll()).object()["items"].toObject();
 QDialog dlg(this);dlg.setWindowTitle("随身背包新增 · 所选角色");dlg.resize(700,570);
 QVBoxLayout ly(&dlg);ly.setContentsMargins(20,18,20,20);ly.setSpacing(12);
 auto head=new QLabel(QString("%1    /    角色文件中有 %2 组物品").arg(data["name"].toString()).arg(data["count"].toInt()));head->setObjectName("title");ly.addWidget(head);
 ly.addWidget(new QLabel("仅列出未持有物品。回主菜单后使用，每次新增一组，重新进入原国度生效。"));
 QLineEdit term;term.setPlaceholderText("搜索中文名称、分类或英文名");ly.addWidget(&term);
 QTableWidget list(0,3);list.setHorizontalHeaderLabels({"名称","分类","单组上限"});list.verticalHeader()->hide();
 list.horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);list.setColumnWidth(1,150);
 list.setSelectionBehavior(QAbstractItemView::SelectRows);list.setSelectionMode(QAbstractItemView::SingleSelection);
 list.setEditTriggers(QAbstractItemView::NoEditTriggers);list.setAlternatingRowColors(true);list.setShowGrid(false);ly.addWidget(&list,1);
 auto owned=data["held"].toArray();
 for(auto k:all.keys()){
  if(owned.contains(k))continue;
  int i=list.rowCount();list.insertRow(i);auto a=all[k].toArray();
  auto name=new QTableWidgetItem(a[0].toString()+(a.size()>4&&a[4].toBool()?" ＊":""));name->setData(Qt::UserRole,k);name->setToolTip(a[3].toString());list.setItem(i,0,name);
  list.setItem(i,1,new QTableWidgetItem(a[1].toString()));list.setItem(i,2,new QTableWidgetItem(QString::number(a[2].toInt())));
 }
 list.sortItems(0);
 QCheckBox safe("已回到主菜单、保存完成，且对应背包有空位。＊ 标记物品仅供测试。");ly.addWidget(&safe);
 QHBoxLayout row;ly.addLayout(&row);QLabel choice("请选择物品");row.addWidget(&choice,1);
 QSpinBox qty;qty.setRange(1,1);qty.setMinimumWidth(110);row.addWidget(&qty);
 QPushButton add("备份并新增一次");add.setObjectName("save");add.setEnabled(false);row.addWidget(&add);
 QString key;
 auto update=[&]{add.setEnabled(!key.isEmpty()&&safe.isChecked());};
 connect(&safe,&QCheckBox::toggled,&dlg,update);
 connect(&list,&QTableWidget::currentCellChanged,&dlg,[&](int i){key.clear();if(i>=0&&!list.isRowHidden(i)){
  key=list.item(i,0)->data(Qt::UserRole).toString();choice.setText(list.item(i,0)->text());qty.setRange(1,list.item(i,2)->text().toInt());qty.setValue(1);
 }else choice.setText("请选择物品");update();});
 connect(&term,&QLineEdit::textChanged,&dlg,[&](QString filter){
  list.setCurrentCell(-1,-1);
  for(int i=0;i<list.rowCount();i++){auto t=list.item(i,0);list.setRowHidden(i,!(t->text()+" "+list.item(i,1)->text()+" "+t->toolTip()).contains(filter.trimmed(),Qt::CaseInsensitive));}
 });
 term.setText(initial);
 connect(&add,&QPushButton::clicked,&dlg,[&]{
  if(key.isEmpty()||!safe.isChecked())return;
  if(QMessageBox::question(&dlg,"单次新增",QString("只更新 所选角色 的角色文件，新增 %1 × %2。\n请保持在标题主菜单，直到完成。继续吗？").arg(choice.text()).arg(qty.value()),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
  add.setEnabled(false);
  auto res=carryCall({{"action","add"},{"key",key},{"amount",qty.value()},{"digest",data["digest"]},{"mainmenu",true}});
  if(res.contains("error"))QMessageBox::warning(&dlg,"请核对角色文件",res["error"].toString());
  else QMessageBox::information(&dlg,"角色文件已回读",QString("%1 × %2 已写入。请重新进入原国度核对。不会自动重复。\n备份保存在\n%3").arg(choice.text()).arg(qty.value()).arg(res["backup"].toString()));
  dlg.accept();
 });
 dlg.exec();
}

