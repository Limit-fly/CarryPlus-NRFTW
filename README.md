# CarryPlus for No Rest for the Wicked

非官方 Windows 单人背包工具，适用于游戏测试版 **36880 或 36823**。可扫描随身物品，在国度中修改已有堆叠的数量，或回标题主菜单新增未持有物品。支持金币修改，普通经验和职业特质点倍率可独立设置。

**[下载 Windows 工具包](https://github.com/Limit-fly/CarryPlus-NRFTW/releases/latest)** · [使用说明和恢复步骤](使用说明.txt)

无需登录 Steam，仅限兼容 36880 或 36823 构建的本地私人单人国度。自动定位活动角色，分别识别背包、金币、经验和职业特质点。无法匹配本地角色时只读。扫描失败可导出脱敏诊断报告。完整解压后运行 `CarryPlus.exe`。修改前建议手动备份角色存档。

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

## 1.5.1 更新说明
修复确认修改与自动扫描碰巧落在同一帧时操作可能被忽略的问题。物品、余额和倍率在游戏时钟尚未推进时会短暂等待并复核一次。若角色、国度或读数不符，将停止操作，不会重复写入。请完整解压到新目录，关闭旧版后再启动。
