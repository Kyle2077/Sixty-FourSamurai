# Sixty-Four Samurai · 侍魂 64 增强版

[English](README.md) · **简体中文**　|　[下载 1.0.1 · Windows x64 MSI](https://github.com/Kyle2077/Sixty-FourSamurai/releases/tag/ss64-enhancements-v1.0.1)

这是为**初代《侍魂 64》**制作的非官方增强包。11 名常规角色都可以切换卡通渲染。挥刀时能看到刀光与残像，踩过积雪会留下脚印，摔在吊桥上还能震开身边的浓雾。使用前请先安装[原作者的 Sixty-Four Samurai](https://github.com/RaddSpencer/Sixty-FourSamurai/releases)。

<p align="center">
  <a href="docs/images/enhancements/winter.png"><img src="docs/images/enhancements/winter.png" width="740" alt="霸王丸和娜可露露在飘雪的村庄对峙，脚下的积雪间露出蓝色冰面"></a><br>
  <em>霸王丸对阵娜可露露 · 冬日村庄</em>
</p>

## 增强包 1.0.1

- **实验性 60 帧战斗**保留人物和镜头插值。中间帧会复用未移动的背景图层，减少重复投影和草叶顶点上传。
- **选人和对战**使用预编译的角色着色器，减少确认角色时的停顿。卡通描边和场景绘制也减少了重复计算。
- **组合键**沿用双方各自的按键设置。旧手柄配置中的自定义按键与默认组合键冲突时，优先保留自定义按键。A+B、C+D、B+C、A+B+C 默认依次对应 LB、LT、RB、RT，一号玩家键盘默认为 O、L、Y、H。
- **从 1.0.0 升级**时，请退出游戏，运行新版 MSI 并选择原安装目录。安装程序会核对原版备份。要更换目录，请先卸载旧版增强包。

## 安装与启动

1. 安装[原版游戏](https://github.com/RaddSpencer/Sixty-FourSamurai/releases)，确认初代可以启动，然后退出游戏。增强包已在原版 **0.1.0 beta 2** 上测试。
2. 运行 `64samurai_enhence.msi`（未签名）。选择直接包含 `SamuraiShodown64.exe` 的可写文件夹。安装程序会备份原文件，装入增强版主程序、完整角色模型和场景素材。
3. 用原来的快捷方式启动游戏。按 **Tab** 或 **Esc** 打开菜单。默认语言为简体中文，可在 **游戏 → 菜单语言 / Menu language** 切换英文。
4. 离线对战时，将 **显示 → 图形模式** 设为 **增强**，再进入 **显示 → SS64 增强设置** 调整各项效果。

增强包沿用已有的游戏数据，保留按键、存档和已有设置，二代《侍魂 64 之阿修罗斩魔传》程序保持原样。安装包不含 ROM 压缩包、BIOS 或原声音乐。

## 同一帧的红叶林

同一段对战输入，同一帧，左右两张都使用高分辨率渲染。可以对照霸王丸和牙神幻十郎的轮廓、场边的草丛，以及两人脚下的落叶和阴影。

| 原版模型 · 关闭场景增强 | 卡通渲染 · 开启场景增强 |
| :---: | :---: |
| ![原版模型的霸王丸与牙神站在平坦的林间空地上](docs/images/enhancements/maple-off.png) | ![相同站位下，角色轮廓、投影、立体草和红叶清晰可见](docs/images/enhancements/maple-on.png) |

## 战斗与场景实机画面

| 橘右京 · 刀光与残像 | 风间苍月 · 水柱 |
| :---: | :---: |
| ![橘右京挥出蓝色刀光，空中留下一连串半透明残像](docs/images/enhancements/ukyo.png) | ![苍月在街道上唤出水柱，水花从柱身向外飞溅](docs/images/enhancements/sogetsu.png) |
| **雾桥 · 体积雾** | **牙神外街 · 扬尘** |
| ![雾气沿吊桥的木板和人物腿部缓缓流动](docs/images/enhancements/fog-bridge.png) | ![霸王丸和牙神同时向前冲刺，身后扬起尘土](docs/images/enhancements/dust.png) |

可以到吊桥上试一次投技。对手砸到桥面时，落点周围的雾会散开，远处的雾仍按原来的节奏流动。在红叶林里冲刺，卷起的叶子会落到新的位置。到了雪地，走路和侧移都能在积雪上留下痕迹，裸露的冰面则保持光滑。

## 设置与快捷键

![中文 SS64 增强设置菜单，角色模型已选 Toon Shading](docs/images/enhancements/menu-zh.png)

| 按键 | 对战中的功能 |
| --- | --- |
| `7` | 在原版模型（Original）和卡通渲染（Toon Shading）之间切换 |
| `8` | 切换高清场景与植被 |
| `9` | 切换大气效果 |
| `0` | 切换场景光照与阴影 |
| `+` / `−` | 调整刀光的不透明度 |

**看不到脚印或落叶交互？** 确认已同时开启 **场景增强**、**高清场景与植被** 和 **环境特效**。关闭场景增强总开关会保留各子项设置。要看苍月的新水柱，还需开启 **战斗特效增强** 和 **苍月水柱替换**。

**离线对战**可在 **游戏** 菜单中开启 **60 帧战斗（实验性）**。它在相邻动作之间补一帧 3D 画面，保持原有战斗节奏，显示会延迟约一帧。还可以自定义组合键，或在规则选项中将霸王丸、牙神和右京的超必杀技输入改为 `236+BC`。

## 如何还原

请保留游戏目录里的 `SS64-Original-20261220` 备份文件夹。退出游戏，进入 **Windows 设置 → 应用 → 已安装的应用**，卸载 **Sixty-Four Samurai Enhancements** 即可还原。要移动或卸载原版游戏时，请先卸载增强包。

<details>
<summary><strong>在 Windows 上编译 integrated 分支</strong></summary>

准备自己的 ROM 压缩包，将环境变量 `SS64_TOOLS` 指向原版安装包解压后的 `files` 目录。在仓库根目录打开 PowerShell，运行以下命令。

```powershell
./build.ps1 -Rom ./sams64.zip -Bios ./hng64.zip
./lab/buildLocal/SamuraiShodown64.exe
```

将已安装的增强版目录中的 `.d3m`、`.hdm`、`.ground`、`.wood` 和 `.leaves` 文件复制到新编译的主程序旁，即可加载完整素材。草丛和落叶的位置数据已包含在源码中。

参阅[回归测试说明](tests/README.md)和[安装器工程](tools/enhancements)。打包脚本使用 WiX 4.0.6，需要传入 `-Payload`、`-Clang`（MinGW clang++.exe）、`-Wix`（wix.dll）和 `-WixUI`（WixToolset.UI.wixext.dll）。

</details>

## 项目与致谢

本项目基于 [RaddSpencer 的 Sixty-Four Samurai](https://github.com/RaddSpencer/Sixty-FourSamurai)。[原版英文指南](docs/BASE-GAME.md)保留了安装、操作、练习模式与联机说明。另见[原项目致谢](docs/BASE-GAME.md#credits-and-licences)、[项目许可证](LICENSE.md)和[第三方许可](licenses)。

本增强包由玩家独立制作，与 SNK 无官方关联。相关商标归各自权利人所有。
