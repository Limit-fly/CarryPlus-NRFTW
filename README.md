# CarryPlus for No Rest for the Wicked

非官方 Windows 单人背包工具，适用于游戏测试版 **37081、36880 或 36823**。可扫描随身物品，在国度中修改已有堆叠的数量，或回标题主菜单新增未持有物品。支持金币修改，普通经验和职业特质点倍率可独立设置。

**[下载 Windows 工具包](https://github.com/Limit-fly/CarryPlus-NRFTW/releases/latest)** · [使用说明和恢复步骤](使用说明.txt)

无需登录 Steam，仅限兼容 37081、36880 或 36823 构建的本地私人单人国度。自动定位活动角色，分别识别背包、金币、经验和职业特质点。无法匹配本地角色时只读。扫描失败可导出脱敏诊断报告。完整解压后运行 `CarryPlus.exe`。修改前建议手动备份角色存档。

## 构建

Windows x64，Qt 6.12.1 MinGW 64 位，GCC 15.1，CPython 3.12 x64。将 Qt 和 MinGW 的 bin 加入 PATH，在项目根目录使用 PowerShell。

```powershell
New-Item -ItemType Directory -Force build
Set-Location build
qmake ../CarryPlus.pro
mingw32-make -j4 release
windeployqt --release --compiler-runtime release/CarryPlus.exe
Copy-Item ../data release -Recurse -Force
python -m pip install --no-deps --only-binary=:all: --target release/data/trainer zstandard==0.26.0
python ../runtime.py release
```

本地检查可将环境变量 CARRY_GAME 和 CARRY_FILE 分别设为游戏主程序和角色文件的绝对路径。运行 CarryPlus.exe --check 检查载入。进入自己的单人国度后用 --audit 只读采样四次。返回码 0 表示程序内部检查通过。当前目录的 scan-check.txt 含私人角色信息，请勿上传。

原创代码采用 [GPL-3.0-only](LICENSE)。[第三方组件与源码](THIRD_PARTY.md)。游戏和用户存档不随包分发。

## 1.5.14 更新说明

修复相邻背包记录被合并后，单项或批量修改显示成功但数量回退的问题。
适配 37081 新背包布局，修复能识别角色但背包为空的问题。按正在运行的游戏选择对应的存档目录和字典。保留 36880 和 36823 支持。请完整解压到新目录，关闭旧版后启动。

1.5.11 更新说明
修复部分角色能读取背包却无法识别金币的问题。遇到多个候选余额时，仅在存档余额非零且能唯一匹配时启用修改。若仍未连接，请等自动保存后重新识别。

## 1.5.10 更新说明
按游戏背包页筛选食物、消耗品、资源或其他物品，也可按细分类查找。奇物、宝石和余烬在「其他物品」中。总分类和细分类有重叠，数字表示组数。部分暂译物品在游戏内可能缺少名称或图标。
物品表头上方新增分类标签。点击切换，数字表示匹配搜索的物品组数。点「全部」取消分类筛选。标签放不下时可用左右箭头翻看，或用顶部下拉框选择。
在「背包数量」中筛选后点「批量修改」。勾选多组后统一填写或逐行输入目标总数，逐行输入会自动勾选。同名物品按组独立修改。核对目标后点击确认。中途若有变化会停止，已写入的部分不会自动撤销。
修改数量后，若只有部分记录同步，工具会显示已更新的份数，最多继续只读核对 30 秒。请勿重复写入。若菜单仍显示旧值，请重新打开背包确认。
开启职业倍率后可用「悬浮点数」查看职业点。复活后最多等待 90 秒自动恢复倍率，等待期间的收益不补算。离开国度或换角色前，请关闭倍率或取消自动恢复。
