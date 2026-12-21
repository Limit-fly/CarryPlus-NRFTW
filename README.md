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

## 1.5.6 更新说明
修复单份旧记录导致职业点补发超时的问题。新增「悬浮点数」。开启职业倍率后，游戏窗口在前台时显示当前可用职业点，可取消勾选。原生数字可能延迟，独占全屏下可打开职业树核对。显示「等待同步」时请保持当前职业，等待点数更新。复活或短暂卡顿时保留倍率设置。原地址失效后会自动重新定位，最多等待 90 秒。只有游戏进程、角色和本地国度重新核对通过后才会恢复，职业倍率还需职业一致。等待时可点「取消自动恢复」。暂停期间的收益不补算。换角色、联机或离开国度前，请手动关闭两项倍率或取消自动恢复。
