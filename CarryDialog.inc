void carryMenu(QString initial={}){
 if(!selected.contains("digest")||!gamePid()||gamePid()!=linked){QMessageBox::information(this,"等待识别","请先进入单人国度识别角色，再返回主菜单。");return;}
 if(busy||editing||anyRate()){QMessageBox::information(this,"暂时不能新增","请先关闭经验或职业倍率并等待定位结束。");return;}
 if(ready||(s.alive()&&s.heartbeat())){QMessageBox::information(this,"请先返回主菜单","检测到角色仍在国度中。请先返回标题主菜单，等待保存完成。");return;}
 auto data=carryCall({{"action","read"}});
 if(!data.contains("error")&&(data["name"]!=selected["name"]||data["skin"]!=selected["skin"])){QMessageBox::warning(this,"角色变化","请进入单人国度等待重新识别");return;}
 if(data.contains("error")){menuResult="读取未通过";QMessageBox::warning(this,"无法读取角色",data["error"].toString());return;}
 QFile file(":/live.json");if(!file.open(QFile::ReadOnly))return;
 auto all=QJsonDocument::fromJson(file.readAll()).object()["items"].toObject();
 QDialog dlg(this);dlg.setWindowTitle("随身背包 · 所选角色");dlg.resize(700,570);
 QVBoxLayout ly(&dlg);ly.setContentsMargins(20,18,20,20);ly.setSpacing(12);
 auto head=new QLabel(QString("%1    /    角色文件中有 %2 组物品").arg(data["name"].toString()).arg(data["count"].toInt()));head->setObjectName("title");ly.addWidget(head);
 ly.addWidget(new QLabel("未持有物品可新增。小背包的可修改物品标有当前数量，填写目标总数。"));
 QLineEdit term;term.setPlaceholderText("搜索中文名称、分类或英文名");ly.addWidget(&term);
 QTableWidget list(0,3);list.setHorizontalHeaderLabels({"名称","分类","单组上限"});list.verticalHeader()->hide();
 list.horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);list.setColumnWidth(1,150);
 list.setSelectionBehavior(QAbstractItemView::SelectRows);list.setSelectionMode(QAbstractItemView::SingleSelection);
 list.setEditTriggers(QAbstractItemView::NoEditTriggers);list.setAlternatingRowColors(true);list.setShowGrid(false);ly.addWidget(&list,1);
 auto editable=data["editable"].toObject();
 auto owned=data["held"].toArray();
 for(auto k:all.keys()){
  if(owned.contains(k)&&!editable.contains(k))continue;
  int i=list.rowCount();list.insertRow(i);auto a=all[k].toArray();
  auto name=new QTableWidgetItem(a[0].toString()+(editable.contains(k)?QString("（已有 %1）").arg(editable[k].toInt()):QString())+(a.size()>4&&a[4].toBool()?" ＊":""));name->setData(Qt::UserRole,k);name->setToolTip(a[3].toString());list.setItem(i,0,name);
  list.setItem(i,1,new QTableWidgetItem(a[1].toString()));list.setItem(i,2,new QTableWidgetItem(QString::number(a[2].toInt())));
 }
 list.sortItems(0);
 QCheckBox safe("已回到主菜单、保存完成，且对应背包有空位。＊ 标记物品仅供测试。");ly.addWidget(&safe);
 QHBoxLayout row;ly.addLayout(&row);QLabel choice("请选择物品");row.addWidget(&choice,1);
 QSpinBox qty;qty.setRange(1,1);qty.setMinimumWidth(110);row.addWidget(&qty);
 QPushButton add("直接新增一次");add.setObjectName("save");add.setEnabled(false);row.addWidget(&add);
 QString key;
 auto update=[&]{add.setEnabled(!key.isEmpty()&&safe.isChecked());};
 connect(&safe,&QCheckBox::toggled,&dlg,update);
 connect(&list,&QTableWidget::currentCellChanged,&dlg,[&](int i){key.clear();if(i>=0&&!list.isRowHidden(i)){
  key=list.item(i,0)->data(Qt::UserRole).toString();choice.setText(list.item(i,0)->text());qty.setRange(1,list.item(i,2)->text().toInt());qty.setValue(editable.value(key).toInt(1));add.setText(editable.contains(key)?"保存目标总数":"直接新增一次");
 }else choice.setText("请选择物品");update();});
 connect(&term,&QLineEdit::textChanged,&dlg,[&](QString filter){
  list.setCurrentCell(-1,-1);
  for(int i=0;i<list.rowCount();i++){auto t=list.item(i,0);list.setRowHidden(i,!(t->text()+" "+list.item(i,1)->text()+" "+t->toolTip()).contains(filter.trimmed(),Qt::CaseInsensitive));}
 });
 term.setText(initial);
 connect(&add,&QPushButton::clicked,&dlg,[&]{
  if(key.isEmpty()||!safe.isChecked())return;
  bool change=editable.contains(key);
  if(change&&editable[key].toInt()==qty.value()){QMessageBox::information(&dlg,"数量相同","请填写不同的目标总数。");return;}
  auto operation=change?QString("将 %1 的总数改为 %2").arg(choice.text()).arg(qty.value()):QString("新增 %1 × %2").arg(choice.text()).arg(qty.value());
  if(QMessageBox::question(&dlg,"核对角色与数量",QString("%1\n%2。不会自动备份。请留在标题菜单直到完成。继续吗？").arg(data["name"].toString(),operation),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
  if(linked!=gamePid()||ready||(s.alive()&&s.heartbeat())){dlg.reject();return;}
  add.setEnabled(false);
  auto res=carryCall({{"action",change?"quantity":"add"},{"key",key},{"amount",qty.value()},{"digest",data["digest"]},{"mainmenu",true}});
  menuResult=res.contains("error")?QString("未确认完成，请先重新读取"):QString("%1已回读 · 记录数 %2 → %3").arg(change?"数量修改":"新增").arg(res["before"].toInt()).arg(res["after"].toInt());
  if(res.contains("error"))QMessageBox::warning(&dlg,"请核对角色文件",res["error"].toString());
  else QMessageBox::information(&dlg,"角色文件已回读",operation+"。"+menuResult+"。请重新进入原国度核对，选择旧云端进度会撤销本地新增。");
  dlg.accept();
 });
 dlg.exec();
}
