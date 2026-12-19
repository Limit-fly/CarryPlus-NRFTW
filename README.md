# CarryPlus for No Rest for the Wicked

非官方 Windows 单人背包工具，适用于游戏测试版 **36823**。可扫描随身物品，在国度中修改已有堆叠的数量，或回标题主菜单新增未持有物品。支持金币修改和击杀经验倍率。

**[下载 Windows 工具包](https://github.com/Limit-fly/CarryPlus-NRFTW/releases/latest)** · [使用说明和恢复步骤](使用说明.txt) · [371 种物品实测表](verification.csv)

## 快速使用

1. 备份自己的存档。安装 CPython 3.12 x64 并加入 PATH。完整解压 win64 压缩包，双击 CarryPlus.exe，无需放入游戏目录。
2. 选择游戏程序和自己的 Character_*.cerimal，核对角色名称。进入单人国度后点击「定位背包」，核对已有数量再操作。装备等只读记录仅供查看。
3. 添加没有的材料时，先回标题主菜单，等保存完成，确认有对应空位，再点「随身新增 · 主菜单」。该功能备份并更新角色文件。重新进入原国度生效。

请勿用于联机。实时修改可能随游戏保存，可能造成回档或崩溃。自动备份只覆盖主菜单新增。遇到版本不符、物品结构未知或可匹配记录不足时请停止。

## 验证范围

同一角色和单人国度。首条铁矿石从 1 改为 2 再恢复到 1。以原有 60 条记录为基线，测试构建分七批追加 63、53、52、52、52、50、49 种，每种 1 个。首次进入与重进各连续采样四次，比对标识、实例、数量和只读状态，并检查退出后的存档。371 种均匹配，含 63 种宝石和 8 种余烬。清理后恢复 60 条，余额不变。

公开版使用运行时角色选择。该二进制另在第七批和清理后实机复扫，分别匹配 109 和 60 条。公开版新增模块也用本地副本逐项验证 371 种。未逐个测试物品的使用效果，其他存档结构及后续版本兼容性未知。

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
```

本地检查可将环境变量 CARRY_GAME 和 CARRY_FILE 分别设为游戏主程序和角色文件的绝对路径。运行 CarryPlus.exe --check 检查载入。进入自己的单人国度后用 --audit 只读采样四次。返回码 0 表示程序内部检查通过。当前目录的 scan-check.txt 含私人角色信息，请勿上传。

原创代码采用 [GPL-3.0-only](LICENSE)。[第三方组件与源码](THIRD_PARTY.md)。游戏和用户存档不随包分发。

## 1.0.1 金币与击杀经验实测

修复游戏同步余额后工具误报失败的问题。启用和停止经验倍率时逐份回读，遇到游戏写回旧值时有限重试。新增「核对存档经验」。

使用调用同一套读写函数的测试程序，在 36823 单人国度内把 12 铜改为 1 金 1 银 1 铜，再恢复到 12 铜。重新打开背包确认金额。每次从同一击杀前进度开始，击杀同一只鼠，核对游戏画面及返回主菜单后的角色存档。

| 设置 | 击杀前 | 击杀后 | 实得 |
| --- | ---: | ---: | ---: |
| 1× 对照 | 22 | 23 | 1 |
| 2× | 22 | 24 | 2 |
| 3× | 22 | 25 | 3 |
| 5× | 22 | 27 | 5 |
| 10× | 22 | 32 | 10 |

以上为同一低等级角色的单次击杀样本。任务、跨级、其他经验来源和增益叠加尚未验证。存档读数取决于游戏保存时机，具体操作见使用说明。
