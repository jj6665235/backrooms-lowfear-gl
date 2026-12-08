# Backrooms — 第一人称低恐后室（OpenGL 3.3 / C++）

计算机图形图像处理课程上机作业：使用 **C++ + OpenGL 3.3 + GLAD + GLFW + GLM**，以纯程序化方式
（无引擎、无外部模型/贴图/音频）生成一个可自由探索的 **第一人称低恐后室（Backrooms）** 场景。

![后室走廊](docs/images/shot_01_corridor.png)

---

## 1. 效果与内容概览

| 项目 | 说明 |
| --- | --- |
| 场景 | 每次启动随机生成的后室迷宫：132 条走廊、74 个转角、31 个分支、121 个房间格 |
| 地形 | 平坦地面 + 上坡/下坡连接段（每格高度差 0.9 m，坡度约 15°） |
| 材质 | 墙面/地毯/矿棉天花板/荧光灯/木门/金属/纸箱/纸张 **全部在片元着色器中由程序生成** |
| 光照 | 每个荧光灯同时是一块自发光面板与一个带距离衰减的点光源（最多同时 16 个） |
| 氛围 | 指数平方雾、损坏闪烁的灯管、发霉水渍、湿地毯、远处不动的黑色人影、绿色安全出口灯 |
| HUD | 左上角 FPS 与相机坐标、右上角俯视小地图、窗口标题栏同步刷新、暗角 |
| 交互 | WASD 移动、鼠标视角、Shift 加速、F1 释放鼠标、Esc 退出；圆形碰撞体不可穿墙 |

### 1.1 场景截图（共 8 张，不同区域与光照条件）

> 下列图片全部由程序内置截图模式（`--shot`）直接从帧缓冲导出，画面中的 FPS、相机坐标与右上角小地图
> 都是程序真实绘制的内容。同样的 8 张图也插在 `docs/项目说明文档.docx` 的“七、场景截图”（图 1–图 8）
> 中，原始 PNG 位于 [`docs/images/`](docs/images)。报告同时提供 PDF 版 [项目说明文档.pdf](docs/项目说明文档.pdf)（GitHub 可直接预览，共 14 页、8 张截图）。

<table>
<tr>
<td width="50%"><img src="docs/images/shot_01_corridor.png" alt="图1 长走廊" width="100%"><br>
<sub><b>图 1</b>　长走廊：两侧旧墙纸、地面纸张与地毯拼缝，吊顶荧光灯把走廊切成明暗段落</sub></td>
<td width="50%"><img src="docs/images/shot_02_ramp_down.png" alt="图2 下坡连接段" width="100%"><br>
<sub><b>图 2</b>　下坡连接段：两级 0.9 m 高差，相机沿坡道下降，天花板随坡倾斜</sub></td>
</tr>
<tr>
<td width="50%"><img src="docs/images/shot_03_junction.png" alt="图3 未开灯的转角" width="100%"><br>
<sub><b>图 3</b>　未开灯的转角：附近灯具都没亮，只有远处漏过来的一点光，场景中最暗的区域之一</sub></td>
<td width="50%"><img src="docs/images/shot_04_junction.png" alt="图4 明亮的三向分支" width="100%"><br>
<sub><b>图 4</b>　明亮的三向分支：吊顶灯连续排布，左侧墙面纵向水渍，地面有深色湿斑</sub></td>
</tr>
<tr>
<td width="50%"><img src="docs/images/shot_05_dead_end.png" alt="图5 死胡同" width="100%"><br>
<sub><b>图 5</b>　死胡同：尽头一扇关闭的木门，门上方是绿色安全出口灯，墙边放着一把倒下的椅子</sub></td>
<td width="50%"><img src="docs/images/shot_06_dark.png" alt="图6 暗走廊与光池" width="100%"><br>
<sub><b>图 6</b>　暗走廊与光池：只有部分区域被照亮，明暗边界处能看到雾的散射</sub></td>
</tr>
<tr>
<td width="50%"><img src="docs/images/shot_07_figure.png" alt="图7 走廊尽头的人影" width="100%"><br>
<sub><b>图 7</b>　走廊尽头的人影：黑色人形站在安全出口门下，两侧荧光灯勾出轮廓，靠近时平滑淡出</sub></td>
<td width="50%"><img src="docs/images/shot_08_corridor_2.png" alt="图8 另一侧走廊与转角" width="100%"><br>
<sub><b>图 8</b>　另一侧走廊与转角：整体照度更低，地面湿斑更明显，右侧近处有一扇侧门</sub></td>
</tr>
</table>

截图文件清单：[图 1 长走廊](docs/images/shot_01_corridor.png) · [图 2 下坡连接段](docs/images/shot_02_ramp_down.png) · [图 3 未开灯的转角](docs/images/shot_03_junction.png) · [图 4 明亮的三向分支](docs/images/shot_04_junction.png) · [图 5 死胡同](docs/images/shot_05_dead_end.png) · [图 6 暗走廊与光池](docs/images/shot_06_dark.png) · [图 7 走廊尽头的人影](docs/images/shot_07_figure.png) · [图 8 另一侧走廊与转角](docs/images/shot_08_corridor_2.png)

---

## 2. 与作业要求的对应关系

### 3.1 技术性约束

| 要求 | 实现 |
| --- | --- |
| 使用 C++ 版 OpenGL，禁止引擎/渲染框架/模型加载库 | 仅 `GLAD + GLFW + GLM`，`third_party/` 中即为这三个库源码，没有任何引擎或 assimp |
| 顶点/片元着色器必须是独立 `.vert/.frag`，运行时从磁盘读取编译 | `shaders/scene.vert`、`scene.frag`、`hud.vert`、`hud.frag`；由 `Shader` 类用 `ifstream` 读取并 `glCompileShader` 编译，`.cpp` 中不含任何 GLSL 字符串 |
| 几何全部由代码生成；禁止外部图片/模型/贴图/音频 | 仓库内无任何图片/模型/音频资源；`Level::buildGeometry` 逐面生成顶点（约 12 000 个顶点），贴图由 `scene.frag` 的哈希/值噪声/周期函数实时生成 |
| 墙纸、地毯、天花板、灯斑纹理运行时算法生成 | 值噪声 `vnoise` + 多层分形 `fbm` + 哈希随机 + `sin` 周期条纹，见 `scene.frag` |

### 3.2 场景与相机

| 要求 | 实现 |
| --- | --- |
| 每次启动随机生成布局 | 未指定 `--seed` 时以时钟初始化随机种子；使用随机化深度优先搜索生成完美迷宫，再随机打通 14% 的墙形成环路与分支 |
| 下坡/上坡、平地 | 沿迷宫生成树做 BFS，每步高度保持或 ±1 层（0.9 m），连接段生成为斜坡四边形；本次种子统计：上坡 17 段、下坡 26 段，其余为平地 |
| 不少于 6 条走廊、多个转角、至少 1 个分支 | 本次种子：走廊 132 条、转角 74 处、三向分支 31 处（每次生成均远超下限） |
| 空间连通、可走通、不掉出地面/穿出天花板/走进几何体内部 | 迷宫生成树保证连通；地面高度由 `Level::floorHeightAt` 与几何完全一致地解析计算，相机每帧贴地；`--walktest` 自动巡检 121/121 格可达、120/120 路径点走通 |
| 第一人称相机，WASD 移动 | `Camera`（课程提供的 `Camera.h`）+ WASD/鼠标 + 平移速度 2.15 m/s（Shift 3.9 m/s） |
| 碰撞或边界约束，不能穿墙/穿模 | 所有墙面生成时同步登记为 2D 线段，道具为 AABB；圆形碰撞体半径 0.33 m，4 次迭代推出；`--walktest` 撞击测试最近距离恰好 0.330 m |
| 场景中得有雾 | 指数平方雾（`1 - exp(-(d·density)²)`），并叠加灯光散射项，见 `scene.frag` |

### 3.3 渲染基线

| 要求 | 实现 |
| --- | --- |
| 至少 2 个来源明确的点光源/面光源，按距离衰减 | 每个荧光灯面板（自发光四边形）对应一个同位置点光源，`1/(1+0.22d+0.078d²)` 衰减，按距离取最近的 16 个送入着色器 |
| 窗口或标题栏显示当前 FPS 与相机坐标，周期刷新 | 标题栏每 0.25 s 刷新 `Backrooms GL | FPS 60 | XYZ (x, y, z) | seed …`；画面左上角同样显示 FPS 与坐标 |
| 窗口右上角显示俯视小地图 | `Hud::addMinimap` 绘制平面图、灯位、玩家位置与朝向，随窗口尺寸自适应 |

### 3.4 禁止内容

无强闪、无血腥、无肢体：灯管闪烁幅度受限（≥ 0.30 亮度、平滑噪声），远处人影只会随距离**淡出**，不会突然出现或扑向镜头。

---

## 3. 构建与运行

### 3.1 依赖

* Windows 10/11 x64
* 支持 OpenGL 3.3 的显卡驱动（本项目在 RTX 4060 / NVIDIA 560.94 上测试）
* 二选一：
  * **MinGW-w64**（推荐，脚本已内置 `build.ps1`），或
  * **Visual Studio 2022 + CMake**（仓库自带 `CMakeLists.txt`）

第三方库全部以源码形式放在 `third_party/`：GLFW 3.4、glad（GL 3.3 core）、GLM 0.9.8.5。

### 3.2 方式 A：MinGW 一键构建

```powershell
# 需要把 MinGW 的 bin 目录加入 PATH（例如 C:\mingw64\bin）
cd backrooms_lowfear
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Console
build\BackroomsGL.exe
```

`build.ps1` 会先把 GLFW 源码编译成 `build\libglfw3.a`，再编译 glad 与项目源码。
也可以直接双击 `build.bat`。

### 3.3 方式 B：Visual Studio 2022 + CMake

```powershell
cd backrooms_lowfear
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\BackroomsGL.exe
```

CMake 会自动把 `shaders/` 复制到可执行文件旁边（程序也会在工作目录、exe 目录及其上一级目录中查找 `shaders`）。

### 3.4 命令行参数

| 参数 | 作用 |
| --- | --- |
| `--seed N` | 指定随机种子，复现同一套布局 |
| `--shot <dir>` | 无窗口地渲染 8 张文档截图到目录后退出 |
| `--walktest [--waypoints K]` | 无窗口自检：连通性、寻路、撞墙、贴地 |
| `--width W --height H` | 窗口/截图分辨率（默认 1280×720） |

示例：

```powershell
build\BackroomsGL.exe --seed 20261208                 # 复现文档中的地图
build\BackroomsGL.exe --shot docs\images --seed 1     # 重新截一套图
build\BackroomsGL.exe --walktest                      # 自检
```

### 3.5 操作

| 按键 | 功能 |
| --- | --- |
| `W A S D` | 前后左右移动 |
| 鼠标 | 转动视角（启动后自动捕获鼠标） |
| `Shift` | 加速跑 |
| `F1` | 释放鼠标（方便切换窗口） |
| `Esc` | 退出 |

---

## 4. 目录结构

```
backrooms_lowfear/
├─ CMakeLists.txt          # VS2022 / CMake 构建
├─ build.ps1 / build.bat   # MinGW 一键构建
├─ shaders/
│  ├─ scene.vert / scene.frag   # 场景顶点/片元着色器（程序化材质、光照、雾）
│  └─ hud.vert  / hud.frag      # 2D 叠加层（HUD、小地图、暗角）
├─ src/
│  ├─ main.cpp             # 窗口、主循环、输入、碰撞、截图与自检
│  ├─ Level.h / Level.cpp  # 随机布局、几何生成、灯光、碰撞线段、视角点
│  ├─ Hud.h / Hud.cpp      # 位图字体 HUD、小地图、暗角
│  ├─ PngWriter.h/.cpp     # 无依赖 PNG 写出（zlib stored 块）
│  ├─ FontBits.h           # 由 tools/gen_font.py 生成的 12×24 位图字体
│  ├─ Camera.h / Shader.h  # 课程提供的头文件
├─ docs/
│  ├─ 项目说明文档.docx     # 提交用说明文档（含 8 张场景截图与设计意图）
│  ├─ 项目说明文档.pdf      # 同一文档的 PDF 导出，便于直接预览
│  └─ images/              # 场景截图
├─ third_party/            # GLFW 3.4、glad、GLM 源码
└─ tools/                  # 字体/截图等辅助脚本
```

---

## 5. 实现要点

* **布局**：121 个格子的随机化 DFS 迷宫 → 额外打通 14% 的墙形成环路和分支 → BFS 分配楼层高度
  （相邻格高差 ≤ 1 层）→ 生成地面、天花板、墙体、斜坡连接段、门、灯具、道具。
* **几何**：每个顶点带 位置、法线、材质编号、房间基准高度、烘焙环境光遮蔽（AO）共 9 个 float；
  全部由 `addQuad` / `addBoxFaces` 逐面生成。
* **材质**（`scene.frag`）：以世界坐标为输入，用哈希随机、值噪声与 5 层 `fbm` 生成墙纸竖纹、
  水渍、踢脚线、地毯纤维、拼缝、湿斑（同一函数同时输出高光强度，湿处更亮更反光）、矿棉板与
  吊顶网格、灯管明暗、木纹门板与门把手、金属拉丝与锈迹、纸箱瓦楞、纸张印刷线。
* **光照**：Blinn-Phong + 固定衰减；每帧按到相机的距离取最近的 16 个灯，避免 uniform 数组溢出；
  损坏灯管用平滑噪声做小幅闪烁（最低 0.30 倍亮度，不产生强闪）。
* **雾**：指数平方雾 + 灯光散射累积，使远处走廊呈现暖灰色雾霭。
* **HUD**：位图字体按行合并成矩形批量绘制；小地图按世界坐标映射，绘制可行走区域、连接、
  灯位、玩家位置与朝向；最后叠加暗角（先画面罩再画文字，保证读数清晰）。
* **截图**：`glReadPixels` 取帧缓冲后由内置 PNG 写出器保存（zlib 无压缩块 + CRC32/Adler32），
  因此项目不依赖任何图像库。

## 6. 自检结果

```
$ build\BackroomsGL.exe --seed 20261208 --walktest
seed 20261208: cells 121, corridors 132, corners 74, branches 31, ramps up 17 / down 26
reachable cells: 121 / 121
walked 13852 frames, waypoints 120 / 120, closest approach to a wall 1.430 m, largest height step 0.015 m
wall push test: 2335 blocked frames, closest approach 0.330 m (radius 0.33)
result: PASS
```

## 7. 第三方许可

`third_party/` 中 GLFW（zlib/libpng 许可）、glad（MIT/CC0）、GLM（MIT）均保留原始许可文件。
其余代码为本作业原创。
