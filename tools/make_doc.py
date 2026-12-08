# -*- coding: utf-8 -*-
"""Generate docs/项目说明文档.docx (the written report for the assignment).

Run:  python tools/make_doc.py
Requires python-docx (no other dependency).  The eight screenshots are read
from docs/images/ and embedded in the document.
"""
import os

from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, 'docs')
IMG = os.path.join(DOCS, 'images')
OUT = os.path.join(DOCS, '项目说明文档.docx')

SEED = '20261208'

# ---------------------------------------------------------------------------
#  font helpers
# ---------------------------------------------------------------------------
def set_run_font(run, ascii_font='Times New Roman', east='宋体', size=None,
                 bold=None, color=None):
    run.font.name = ascii_font
    rpr = run._element.get_or_add_rPr()
    rfonts = rpr.find(qn('w:rFonts'))
    if rfonts is None:
        rfonts = rpr.makeelement(qn('w:rFonts'), {})
        rpr.append(rfonts)
    rfonts.set(qn('w:ascii'), ascii_font)
    rfonts.set(qn('w:hAnsi'), ascii_font)
    rfonts.set(qn('w:eastAsia'), east)
    if size is not None:
        run.font.size = Pt(size)
    if bold is not None:
        run.bold = bold
    if color is not None:
        run.font.color.rgb = color


def style_font(style, ascii_font, east, size, bold=False, color=None):
    style.font.name = ascii_font
    style.font.size = Pt(size)
    style.font.bold = bold
    if color is not None:
        style.font.color.rgb = color
    rpr = style.element.get_or_add_rPr()
    rfonts = rpr.find(qn('w:rFonts'))
    if rfonts is None:
        rfonts = rpr.makeelement(qn('w:rFonts'), {})
        rpr.append(rfonts)
    rfonts.set(qn('w:ascii'), ascii_font)
    rfonts.set(qn('w:hAnsi'), ascii_font)
    rfonts.set(qn('w:eastAsia'), east)


TIGHT = {'on': False}

doc = Document()
section = doc.sections[0]
section.page_width = Cm(21.0)
section.page_height = Cm(29.7)
section.left_margin = Cm(2.6)
section.right_margin = Cm(2.6)
section.top_margin = Cm(2.5)
section.bottom_margin = Cm(2.3)

# page number footer
_footer_p = section.footer.paragraphs[0]
_footer_p.alignment = WD_ALIGN_PARAGRAPH.CENTER
_r1 = _footer_p.add_run('第 ')
set_run_font(_r1, 'Times New Roman', '宋体', 9)
_fld_run = _footer_p.add_run()
_fld_begin = OxmlElement('w:fldChar')
_fld_begin.set(qn('w:fldCharType'), 'begin')
_fld_instr = OxmlElement('w:instrText')
_fld_instr.set(qn('xml:space'), 'preserve')
_fld_instr.text = 'PAGE'
_fld_end = OxmlElement('w:fldChar')
_fld_end.set(qn('w:fldCharType'), 'end')
_fld_run._r.append(_fld_begin)
_fld_run._r.append(_fld_instr)
_fld_run._r.append(_fld_end)
set_run_font(_fld_run, 'Times New Roman', '宋体', 9)
_r2 = _footer_p.add_run(' 页')
set_run_font(_r2, 'Times New Roman', '宋体', 9)

style_font(doc.styles['Normal'], 'Times New Roman', '宋体', 10.5)
style_font(doc.styles['Heading 1'], 'Times New Roman', '黑体', 16, True,
           RGBColor(0x1F, 0x1F, 0x1F))
style_font(doc.styles['Heading 2'], 'Times New Roman', '黑体', 13, True,
           RGBColor(0x2A, 0x2A, 0x2A))
style_font(doc.styles['Heading 3'], 'Times New Roman', '黑体', 11.5, True,
           RGBColor(0x33, 0x33, 0x33))


def para(text='', size=10.5, bold=False, align=None, space_after=6,
         space_before=0, indent_chars=0, east='宋体', ascii_font='Times New Roman',
         color=None, line_spacing=1.45):
    p = doc.add_paragraph()
    if align is not None:
        p.alignment = align
    pf = p.paragraph_format
    pf.space_after = Pt(4 if TIGHT['on'] else space_after)
    pf.space_before = Pt(space_before)
    pf.line_spacing = 1.30 if TIGHT['on'] else line_spacing
    if indent_chars:
        pf.first_line_indent = Pt(size * indent_chars)
    run = p.add_run(text)
    set_run_font(run, ascii_font, east, size, bold, color)
    return p


def _drop_trailing_empty_paragraphs():
    """Remove empty paragraphs (and stray page-break paragraphs) at the end of
    the body so that page_break_before does not leave a blank page behind."""
    body = doc.element.body
    for child in reversed(list(body.iterchildren())):
        if child.tag == qn('w:sectPr'):
            continue
        if child.tag == qn('w:p'):
            if not child.findall('.//' + qn('w:t')) and not child.findall('.//' + qn('w:drawing')):
                body.remove(child)
                continue
        break


def heading(text, level=1, new_page=False):
    if new_page:
        _drop_trailing_empty_paragraphs()
    h = doc.add_heading(level=level)
    if new_page:
        h.paragraph_format.page_break_before = True
    run = h.add_run(text)
    if level == 1:
        set_run_font(run, 'Times New Roman', '黑体', 16, True)
        h.paragraph_format.space_before = Pt(16)
        h.paragraph_format.space_after = Pt(8)
    elif level == 2:
        set_run_font(run, 'Times New Roman', '黑体', 13, True)
        h.paragraph_format.space_before = Pt(12)
        h.paragraph_format.space_after = Pt(6)
    else:
        set_run_font(run, 'Times New Roman', '黑体', 11.5, True)
        h.paragraph_format.space_before = Pt(9)
        h.paragraph_format.space_after = Pt(4)
    return h


def bullet(text, size=10.5):
    p = doc.add_paragraph(style='List Bullet')
    p.paragraph_format.space_after = Pt(3)
    p.paragraph_format.line_spacing = 1.35
    run = p.add_run(text)
    set_run_font(run, 'Times New Roman', '宋体', size)
    return p


def code_block(lines, size=9):
    p = doc.add_paragraph()
    p.paragraph_format.space_before = Pt(4)
    p.paragraph_format.space_after = Pt(8)
    p.paragraph_format.line_spacing = 1.0
    p.paragraph_format.left_indent = Cm(0.4)
    for i, ln in enumerate(lines):
        run = p.add_run(ln + ('\n' if i < len(lines) - 1 else ''))
        set_run_font(run, 'Consolas', '宋体', size)
    return p


def table(rows, widths=None, header=True, size=9, align_center=True):
    t = doc.add_table(rows=len(rows), cols=len(rows[0]))
    t.style = 'Table Grid'
    t.alignment = WD_TABLE_ALIGNMENT.CENTER
    for r, row in enumerate(rows):
        for c, cell_text in enumerate(row):
            cell = t.cell(r, c)
            cell.text = ''
            p = cell.paragraphs[0]
            p.paragraph_format.space_after = Pt(1)
            p.paragraph_format.space_before = Pt(1)
            p.paragraph_format.line_spacing = 1.15
            run = p.add_run(cell_text)
            set_run_font(run, 'Times New Roman', '宋体', size,
                         bold=(header and r == 0))
            if align_center and (c > 0 or header):
                p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    for ri, row in enumerate(t.rows):
        trPr = row._tr.get_or_add_trPr()
        trPr.append(trPr.makeelement(qn('w:cantSplit'), {}))
        if header and ri == 0:
            trPr.append(trPr.makeelement(qn('w:tblHeader'), {}))
    if widths:
        for row in t.rows:
            for idx, w in enumerate(widths):
                row.cells[idx].width = Cm(w)
    doc.add_paragraph().paragraph_format.space_after = Pt(2)
    return t


def figure(name, caption, width=16.0):
    path = os.path.join(IMG, name)
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(6)
    p.paragraph_format.space_after = Pt(2)
    p.add_run().add_picture(path, width=Cm(width))
    cap = doc.add_paragraph()
    cap.alignment = WD_ALIGN_PARAGRAPH.CENTER
    cap.paragraph_format.space_after = Pt(10)
    run = cap.add_run(caption)
    set_run_font(run, 'Times New Roman', '宋体', 9, False, RGBColor(0x44, 0x44, 0x44))


def page_break():
    p = doc.add_paragraph()
    p.add_run().add_break(WD_BREAK.PAGE)


# ---------------------------------------------------------------------------
#  cover
# ---------------------------------------------------------------------------
for _ in range(3):
    doc.add_paragraph()

p = doc.add_paragraph()
p.alignment = WD_ALIGN_PARAGRAPH.CENTER
run = p.add_run('计算机图形图像处理  上机作业')
set_run_font(run, 'Times New Roman', '黑体', 15, True)

doc.add_paragraph()

p = doc.add_paragraph()
p.alignment = WD_ALIGN_PARAGRAPH.CENTER
p.paragraph_format.space_before = Pt(18)
p.paragraph_format.space_after = Pt(6)
run = p.add_run('基于 OpenGL 的第一人称低恐后室场景')
set_run_font(run, 'Times New Roman', '黑体', 24, True)

p = doc.add_paragraph()
p.alignment = WD_ALIGN_PARAGRAPH.CENTER
run = p.add_run('—— 项目说明文档 ——')
set_run_font(run, 'Times New Roman', '楷体', 14)

for _ in range(5):
    doc.add_paragraph()

info = [
    ('课程名称', '计算机图形图像处理'),
    ('作业题目', '利用 vibe coding 制作第一视角的低恐后室场景'),
    ('技术路线', 'C++ / OpenGL 3.3 / GLAD / GLFW / GLM'),
    ('姓　　名', '＿＿＿＿＿＿＿＿'),
    ('学　　号', '＿＿＿＿＿＿＿＿'),
    ('班　　级', '＿＿＿＿＿＿＿＿'),
    ('完成日期', '＿＿＿＿年＿＿月＿＿日'),
]
t = doc.add_table(rows=len(info), cols=2)
t.alignment = WD_TABLE_ALIGNMENT.CENTER
for r, (k, v) in enumerate(info):
    for c, txt in enumerate((k, v)):
        cell = t.cell(r, c)
        cell.width = Cm(4.0 if c == 0 else 8.0)
        p = cell.paragraphs[0]
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER if c == 0 else WD_ALIGN_PARAGRAPH.LEFT
        p.paragraph_format.space_after = Pt(4)
        p.paragraph_format.space_before = Pt(4)
        run = p.add_run(txt)
        set_run_font(run, 'Times New Roman', '宋体', 11)

# ---------------------------------------------------------------------------
#  1 项目概述
# ---------------------------------------------------------------------------
heading('一、项目概述', 1, new_page=True)

para('本作业实现了一个可自由行走的第一人称“后室（Backrooms）”场景。程序使用 C++ 调用 '
     'OpenGL 3.3 Core Profile，配合 GLAD 加载函数、GLFW 创建窗口与输入、GLM 做矩阵与向量运算，'
     '没有引入任何游戏引擎、渲染框架或模型／场景加载库。场景中的几何、材质、光照全部由代码在运行时'
     '生成：顶点数据由 CPU 程序化生成，墙面与地毯等贴图由片元着色器按世界坐标实时计算，'
     '工程内不存在任何图片、模型、贴图或音频资源文件。', indent_chars=2)

para('每次启动程序都会重新随机生成布局：在 11×11 的网格上生成一个迷宫，再随机打通部分墙体形成环路与'
     '分支，并为每个格子分配楼层高度，使得场景中同时存在平地、上坡与下坡；房间之间通过坡道连接，'
     '玩家可以在其中连续行走而不会掉出地面或穿进墙体。', indent_chars=2)

heading('1.1 运行环境与依赖', 2)
table([
    ['项目', '内容'],
    ['操作系统', 'Windows 10 / 11 x64'],
    ['图形接口', 'OpenGL 3.3 Core Profile（测试环境：NVIDIA RTX 4060，驱动 560.94）'],
    ['第三方库', 'GLFW 3.4、glad（GL 3.3 core loader）、GLM 0.9.8.5，均以源码形式随工程提供'],
    ['构建方式', 'MinGW-w64 + g++（build.ps1 / build.bat）或 Visual Studio 2022 + CMake'],
    ['可执行文件', 'build\\BackroomsGL.exe'],
], widths=[3.6, 12.4])

heading('1.2 程序结构', 2)
table([
    ['文件', '职责'],
    ['src/main.cpp', '窗口与 OpenGL 初始化、主循环、输入、碰撞、HUD 数据、截图模式与自检模式'],
    ['src/Level.h/.cpp', '随机迷宫生成、楼层高度分配、几何顶点生成、灯光布置、碰撞线段与道具、镜头点'],
    ['src/Hud.h/.cpp', '位图字体排版、FPS 与坐标显示、右上角俯视小地图、画面暗角'],
    ['src/PngWriter.h/.cpp', '不依赖任何图像库的 PNG 写出（zlib stored 块 + CRC32／Adler32）'],
    ['src/FontBits.h', '由 tools/gen_font.py 预生成的 12×24 点阵字库'],
    ['src/Camera.h / Shader.h', '课程提供的头文件，分别负责第一人称相机与着色器编译'],
    ['shaders/scene.vert/.frag', '场景着色器：程序化材质、点光源、雾、色调映射'],
    ['shaders/hud.vert/.frag', '二维叠加层着色器：HUD 颜色与小地图、暗角'],
], widths=[4.4, 11.6], align_center=False)

# ---------------------------------------------------------------------------
#  2 场景生成
# ---------------------------------------------------------------------------
heading('二、场景的随机生成', 1, new_page=True)
TIGHT['on'] = True

heading('2.1 迷宫布局', 2)
para('布局生成在 11×11 的网格上进行，每个格子边长 6.4 m，可行走区域是截面 3.2 m×3.2 m 的走廊。'
     '先用随机化深度优先搜索（递归回溯）生成一棵覆盖全部 121 个格子的生成树，保证任意两点连通；'
     '再以 14% 的概率随机打通剩余的墙，使迷宫出现环路、更多分支与转角。', indent_chars=2)
para('以本次文档使用的种子 ' + SEED + ' 为例，生成结果为：走廊 132 段、转角 74 处、三向及以上分支 31 处，'
     '远超要求下限。', indent_chars=2)

heading('2.2 楼层高度与坡道', 2)
para('在生成树上做一次宽度优先遍历，为每个格子分配楼层等级（0／1／2）。每一步有 66% 的概率保持当前'
     '等级，17% 上升一级，17% 下降一级，因此相邻格子的高差不超过一级；一级为 0.9 m。'
     '若环路两端高差超过一级，则封掉该通路，避免出现无法通行的“台阶墙”。', indent_chars=2)
para('相邻格子位于不同楼层时，两格之间的连接段被建成一段坡道：地面与天花板都是倾斜的四边形，'
     '两侧墙体随之成为梯形。坡道长 3.2 m、爬升 0.9 m，坡度约 15°，行走时相机高度按同一解析函数'
     '平滑过渡，因此不会出现“贴地失败”或台阶抖动。本次种子共生成上坡 17 段、下坡 26 段，其余为平地。', indent_chars=2)

heading('2.3 连通性与可达性保证', 2)
para('由于布局由生成树扩展而来，所有格子天然连通；随机打通的环路只会增加连通性，不会破坏它。'
     '程序内置一个无需窗口的自检模式（--walktest），它在格子图上做一次遍历并统计可达格子数，'
     '再让“虚拟玩家”沿随机走廊实际行走 120 个路径点，逐帧检查与墙面的距离、地面高度跳变，'
     '最后从 48 个方向主动撞墙，确认碰撞响应始终把相机推回到安全半径之外。', indent_chars=2)
code_block([
    '$ BackroomsGL.exe --seed 20261208 --walktest',
    'reachable cells: 121 / 121',
    'walked 13852 frames, waypoints 120 / 120,',
    '    closest approach to a wall 1.430 m, largest height step 0.015 m',
    'wall push test: 2335 blocked frames, closest approach 0.330 m',
    'result: PASS',
])

heading('2.4 场景内容', 2)
para('在走廊之外，程序还生成了若干“生活痕迹”：少数死胡同尽头有一扇始终关闭的木门，'
     '部分门上方装有绿色安全出口指示灯；吊顶上按概率嵌有荧光灯面板；地面散落纸张，'
     '墙角可能出现文件柜、纸箱或倒放的椅子；远处一条走廊尽头站着一个静止的黑色人影。'
     '所有道具都由立方体拼成并参与碰撞。', indent_chars=2)

# ---------------------------------------------------------------------------
#  3 渲染实现
# ---------------------------------------------------------------------------
TIGHT['on'] = False
heading('三、渲染实现', 1, new_page=True)

heading('3.1 顶点数据与几何', 2)
para('每个顶点包含 9 个 float：位置（3）、法线（3）、材质编号（1）、房间基准高度（1）、'
     '烘焙好的环境光遮蔽系数（1）。几何由 addQuad / addBoxFaces 两个函数逐面生成：'
     '地面、天花板、墙体、坡道、门、灯具、纸张、道具，一次生成后上传为静态 VBO。'
     '一次完整生成约 12 000 个顶点、8 000 个三角形，对现代显卡而言开销极小。', indent_chars=2)
para('环境光遮蔽（AO）在生成阶段直接烘焙到顶点上：靠近墙角的顶点更暗（0.68 左右），'
     '远离墙面的顶点接近 1.0。这样墙脚与角落自然变暗，无需额外的阴影贴图。', indent_chars=2)

heading('3.2 着色器', 2)
para('顶点着色器与片元着色器是两个独立的 .vert／.frag 文件，放在工程根目录的 shaders 文件夹中，'
     '程序启动时用 Shader 类以文件流读取、在运行时编译链接；.cpp 中没有任何 GLSL 字符串常量。'
     '若从 IDE 启动，程序会依次在工作目录、可执行文件所在目录及其上两级目录中查找 shaders 目录，'
     '因此 build\\Debug\\BackroomsGL.exe 这种布局也能正确加载。', indent_chars=2)

heading('3.3 程序化材质', 2)
para('所有贴图都在片元着色器中根据顶点的世界坐标实时生成，算法由哈希函数、值噪声（vnoise）、'
     '多层分形噪声（fbm）与周期函数组合而成，具体见下表。', indent_chars=2)
table([
    ['材质', '生成方式', '关键参数'],
    ['旧墙纸', '低频 fbm 生成大片水渍，纵向拉伸；细噪声做污渍；底部 0.15 m 为深色踢脚线；'
              'sin 周期函数叠加极淡的印刷竖纹', '污渍阈值 0.40–0.80，踢脚线高 0.15 m'],
    ['地毯', '高频噪声做纤维质感，低频 fbm 做大面积脏污，6.4 m 周期做拼缝；'
            '再用另一层 fbm 生成软边湿斑，湿处反光更强', '湿斑阈值 0.585–0.735，高光 150'],
    ['矿棉吊顶', '0.61 m 网格分块，每块用哈希取不同灰度；缝隙用 smoothstep 压暗；'
                'fbm 生成从上方渗下的水渍与环状水痕', '网格 0.61 m，缝隙宽 0.028'],
    ['荧光灯', '自发光材质，亮度随灯管长度方向做 sin 起伏并叠加细噪声', '自发光强度 2.35'],
    ['木门', '低频噪声沿竖直方向拉伸成木纹；周期函数做门板凹槽；局部做金属把手', '门板分格 0.14–0.86'],
    ['金属柜', '噪声做拉丝纹理，fbm 阈值做锈迹，高光较强', '高光指数 42'],
    ['纸箱', '噪声做瓦楞纸颗粒，周期函数做封箱胶带', '高光指数 8'],
    ['纸张', '噪声做纸面脏污，step 函数画印刷横线', '—'],
    ['人影', '极低反照率的深灰，叠加噪声，靠近时整体淡出', '—'],
], widths=[2.6, 9.6, 3.8], align_center=False)

heading('3.4 光照与衰减', 2)
para('每个荧光灯面板既是一块自发光四边形，也在同一位置放置一个点光源，因此光源位置与画面中可见的'
     '灯具严格对应（满足“来源明确”的要求）。光源使用 Blinn-Phong 模型，漫反射与高光都乘以距离衰减：', indent_chars=2)
code_block(['attenuation = 1 / (1 + 0.22·d + 0.078·d²)'])
para('为保证着色器中的 uniform 数组长度固定，每帧按到相机的距离排序，只把最近的 16 个光源送入着色器，'
     '更远的灯仍以自发光面板的形式可见。部分灯管被标记为“损坏”，其亮度按两个不同频率的正弦乘积缓慢'
     '起伏，最低降到 0.30 倍，模拟老旧灯管将熄未熄的状态。', indent_chars=2)

heading('3.5 雾与色调', 2)
para('雾采用指数平方模型：fogFactor = 1 − exp(−(d·density)²)，密度取 0.042。'
     '为了让灯光附近的雾更亮、更像空气散射，还会把每个光源的贡献累加进雾色中，'
     '因此走廊尽头的灯会形成柔和的光晕。最终颜色经曝光、Reinhard 式曲线压缩与 2.2 伽马校正输出，'
     '并叠加极弱的暖色偏移与逐像素胶片颗粒，避免大面积色带。', indent_chars=2)

# ---------------------------------------------------------------------------
#  4 相机与碰撞
# ---------------------------------------------------------------------------
heading('四、相机、移动与碰撞', 1, new_page=True)
para('相机采用课程提供的 Camera 类，使用偏航角—俯仰角模型生成视线方向，透视投影视角 45°，'
     '近裁剪面 0.05 m、远裁剪面 160 m。移动时只取水平方向的朝向向量，保证 WASD 始终沿地面行走，'
     '不会因为抬头而“飞起来”。行走时叠加幅度 0.022 m 的上下呼吸，速度 2.15 m/s，按住 Shift 提升到 3.9 m/s。', indent_chars=2)
para('碰撞在 XZ 平面上进行：所有墙体在生成时同步登记为二维线段（附指向房间内部的法线），'
     '道具登记为轴对齐包围盒。玩家被看作半径 0.33 m 的圆，每帧最多迭代 4 次，'
     '把圆心推离所有过近的线段与包围盒，最后再钳制在关卡范围内。由于地面的高度由与几何完全一致的解析函数'
     '给出，脚底高度始终贴合坡道，不会穿地或浮空。', indent_chars=2)

heading('五、HUD 与调试信息', 1)
para('窗口标题栏每 0.25 秒刷新一次，显示当前 FPS、相机坐标 (x, y, z) 与本次随机种子，例如：', indent_chars=2)
code_block(['Backrooms GL | FPS 60 | XYZ (32.00, 1.66, 32.00) | seed 20261208'])
para('画面左上角用点阵字体绘制同样的 FPS 与坐标信息（截图因此自带读数）；右上角绘制俯视小地图：'
     '深色半透明底板、米黄色平面图（房间格与连接通道）、每个荧光灯的灯位点、'
     '以及代表玩家位置与朝向的红色标记。左下角显示随机种子与灯数量，'
     '交互模式下还会显示按键提示。最后叠加一层暗角，把视觉重心收拢到画面中央的走廊。', indent_chars=2)
para('所有 HUD 元素都是用同一条二维着色器绘制的纯色三角形，字体为 12×24 点阵，'
     '按行合并成矩形批量提交，一帧只有两次绘制调用。', indent_chars=2)

# ---------------------------------------------------------------------------
#  6 低恐氛围设计
# ---------------------------------------------------------------------------
heading('六、低恐氛围设计', 1, new_page=True)
para('“低恐”不等于不恐怖，而是让不安来自空间本身，而不是突然的惊吓。按照作业要求，'
     '本项目没有强闪、没有血腥与肢体，也不制造任何突然的音画冲击；所有氛围元素都以缓慢、'
     '可预期的方式变化。下面逐项说明设计意图与实现方式。', indent_chars=2)

items = [
    ('1. 泛黄的旧墙纸与水渍',
     '墙纸刻意做成 90 年代廉价办公空间的黄褐色，配合纵向流淌的水渍与墙脚发霉的暗斑。'
     '设计意图是“熟悉而不对”：玩家一眼能认出这是普通的室内空间，但所有细节都在暗示这里很久没有人维护，'
     '从而产生轻微的失序感。实现上使用低频 fbm 生成大小不一的水渍，再用细噪声叠加污点，'
     '底部 0.15 m 的深色踢脚线提供了稳定的水平参照，让空间显得更低、更压抑。'),
    ('2. 会缓慢起伏的荧光灯',
     '并非所有灯都是好的：约五分之一的灯被标记为“损坏”，亮度以两个不同频率的正弦乘积缓慢起伏，'
     '最低降到 0.30 倍，周期在数秒量级。设计意图是制造“电力不稳、无人维护”的暗示，'
     '同时严格遵守“禁止突然全屏强闪”的要求——变化足够慢、幅度足够小，不会造成视觉惊吓，'
     '却会让玩家下意识地不敢完全依赖照明。'),
    ('3. 指数平方雾与灯光散射',
     '雾密度 0.042，十米开外就开始明显衰减，二十米外几乎看不清尽头。雾色不是纯黑，而是带着灯光的暖灰，'
     '每个点光源都会向雾中贡献一点散射亮度。设计意图是“看不见尽头”：玩家无法一眼判断走廊有多长、'
     '通向哪里，空间因此显得比实际更大，也更像走不完。'),
    ('4. 潮湿的地毯与深色水渍',
     '地面用高频噪声做纤维质感，再用一层低频 fbm 生成边缘柔和的湿斑；湿斑处的反光强度从 0.04 提升到 0.9，'
     '在灯下会泛出一点湿漉漉的高光。设计意图是调动“触觉想象”：看到反光就会想到潮气、霉味与渗水，'
     '这比直接画一滩血更符合低恐的尺度。'),
    ('5. 天花板的水渍与吊顶',
     '抬头时能看到矿棉板拼缝、成片的黄褐色水渍和环状水痕。设计意图是在玩家习惯性平视之后，'
     '提供一个“抬头才发现不对”的第二层信息：水是从上面渗下来的，而上面是什么，场景并不回答。'),
    ('6. 死胡同的门与绿色安全出口灯',
     '少数走廊的尽头是一扇永远关闭的木门，门上方有一块绿色的安全出口指示灯，'
     '它是整个场景里唯一的冷色光源。设计意图是给出“出口就在前面”的错觉：门不可交互、'
     '推开也没有反应，玩家最终会意识到这只是一段布景；而冷色光与满场的暖黄形成对比，'
     '让那一点点绿色显得格外遥远。'),
    ('7. 走廊尽头静止的黑色人影',
     '在最长的几条走廊尽头，站着一个由长方体拼成的人形剪影，它永远不会移动，也不会发出声音；'
     '当玩家靠近到 11 m 以内时会平滑地淡出，而不是突然消失或扑向镜头。设计意图是“不确定”：'
     '玩家会怀疑自己是不是看错了，这种自我怀疑比明确的威胁更持久；淡出而非惊吓，'
     '也确保它不会越过作业对“强恐”的禁令。'),
    ('8. 纸张、纸箱、文件柜与倒放的椅子',
     '地面上散落着纸页，墙角可能出现文件柜、堆叠的纸箱或一把倒下的椅子。'
     '设计意图是补全“这里曾经有人”的叙事：所有道具都保持静止，没有任何生活的声音，'
     '这种“刚离开不久”的痕迹与人去楼空的反差，是后室题材最典型的氛围来源。'),
    ('9. 暗角与胶片颗粒',
     '画面四角压暗，整体叠加极弱的逐像素颗粒。设计意图是把视觉重心收拢到走廊中央，'
     '同时用颗粒掩盖大面积渐变可能出现的色带，让画面更接近低照度摄像机拍到的素材，'
     '也让“这里是被记录下来的”这一层暗示成立。'),
]
for title, body in items:
    heading(title, 3)
    para(body, indent_chars=2)

para('此外，程序通过以下方式确保不越过作业的禁令：灯管闪烁下限为 0.30 倍亮度且变化平缓；'
     '不出现全屏白闪；没有血液、肢体或任何暴力画面；人影只在远处出现并随接近而淡出；'
     '场景中不包含任何音频。', indent_chars=2, space_before=6)

# ---------------------------------------------------------------------------
#  7 截图
# ---------------------------------------------------------------------------
heading('七、场景截图', 1, new_page=True)
para('以下截图全部由程序内置的截图模式（--shot）直接读取帧缓冲生成，因此画面中的 FPS、'
     '相机坐标与右上角小地图都是程序真实绘制的内容，没有经过任何后期合成。'
     '八张图分别取自不同区域与不同光照条件。', indent_chars=2)

shots = [
    ('shot_01_corridor.png', '图 1  长走廊（种子 ' + SEED + '）：两侧旧墙纸、地面纸张与地毯拼缝清晰可见，'
                             '吊顶荧光灯把走廊切成明暗相间的段落，远处被雾吞没。'),
    ('shot_02_ramp_down.png', '图 2  下坡连接段：地面出现两级高差（各 0.9 m），相机沿坡道下降，'
                              '天花板随之倾斜，体现“每次启动必有上下坡”的要求。'),
    ('shot_03_junction.png', '图 3  未开灯的转角：该段走廊附近的灯具均未点亮，只有远处漏过来的一点光，'
                             '墙面与地面的细节几乎被吞掉，是场景中最暗的区域之一。'),
    ('shot_04_junction.png', '图 4  明亮的三向分支：吊顶灯连续排布，可以看到分支路口的空间关系，'
                             '左侧墙面有纵向水渍，地面有深色湿斑。'),
    ('shot_05_dead_end.png', '图 5  死胡同：尽头是一扇关闭的木门，门上方有绿色安全出口指示灯，'
                             '墙边放着一把倒下的椅子，是场景中少见的冷色光源区域。'),
    ('shot_06_dark.png', '图 6  暗走廊与光池：灯光只照亮部分区域，明暗边界处能看到雾的散射，'
                         '远处的地面与天花板的明暗关系被压缩。'),
    ('shot_07_figure.png', '图 7  走廊尽头的人影：黑色人形站在安全出口门下，两侧荧光灯把它的轮廓勾出，'
                           '靠近时它会平滑淡出。'),
    ('shot_08_corridor_2.png', '图 8  另一侧的走廊与转角：整体照度更低，地面湿斑更明显，'
                               '右侧近处有一扇侧门，天花板水渍在暗部仍然可辨。'),
]
for name, cap in shots:
    figure(name, cap)

# ---------------------------------------------------------------------------
#  8 要求对照
# ---------------------------------------------------------------------------
heading('八、与作业要求的对照', 1, new_page=True)

heading('8.1 技术性约束', 2)
table([
    ['作业要求', '本项目的实现'],
    ['使用 C++ 版 OpenGL，禁止游戏引擎、渲染框架、模型／场景加载库',
     '只使用 GLAD + GLFW + GLM，三者源码随工程提供；工程中不存在引擎、assimp 等依赖'],
    ['顶点与片元着色器必须是独立的 .vert／.frag，运行时读盘编译',
     'shaders 目录下 4 个着色器文件，由 Shader 类用 ifstream 读取后编译；.cpp 内无 GLSL 字符串'],
    ['场景几何全部由代码生成的顶点数据构成',
     'Level::buildGeometry 逐面生成约 12 000 个顶点，没有任何外部模型'],
    ['禁止外部图片、模型、贴图、音频；纹理必须运行时由算法生成',
     '工程中没有任何图片／音频资源；墙纸、地毯、吊顶、灯斑等全部由片元着色器的噪声与周期函数生成'],
], widths=[6.4, 9.6], align_center=False)

heading('8.2 场景与相机', 2)
table([
    ['作业要求', '本项目的实现'],
    ['每次启动随机生成布局', '未指定 --seed 时用时钟初始化随机种子，每次布局都不同'],
    ['须有下坡或上坡、平地', '相邻格高差 0.9 m，生成坡道；本次种子上下坡共 43 段，其余为平地'],
    ['不少于 6 条走廊、多个转角、至少 1 个分支', '走廊 132 段、转角 74 处、分支 31 处'],
    ['空间连通、可走通，不掉出地面／穿出天花板／进入几何体内部',
     '生成树保证连通；地面高度与几何用同一解析函数；自检走通 121/121 格、120/120 路径点'],
    ['第一人称相机，WASD 移动', 'Camera 类 + 鼠标视角 + WASD，Shift 加速'],
    ['须有碰撞或边界约束，不能穿墙、不能穿模',
     '墙体登记为二维线段、道具为 AABB，圆半径 0.33 m 迭代推出；撞击测试最近距离 0.330 m'],
    ['场景中得有雾', '指数平方雾，密度 0.042，并叠加灯光散射'],
], widths=[6.4, 9.6], align_center=False)

heading('8.3 渲染基线与提交', 2)
table([
    ['作业要求', '本项目的实现'],
    ['至少 2 个来源明确的点光源或面光源，按距离衰减',
     '每块荧光灯面板对应一个同位置点光源，衰减 1/(1+0.22d+0.078d²)；本次布局共 70 个灯'],
    ['窗口或标题栏显示 FPS 与相机坐标，周期刷新',
     '标题栏每 0.25 s 刷新；画面左上角同时显示 FPS 与坐标'],
    ['窗口右上角显示俯视小地图', 'Hud::addMinimap 绘制平面图、灯位、玩家位置与朝向'],
    ['禁止突然全屏强闪、血腥或肢体', '灯管闪烁最低 0.30 倍且平滑；无人影惊吓；无血腥内容'],
    ['撰写项目说明文档，说明场景与低恐设计，配不少于 6 张截图',
     '即本文档，含 8 张不同区域与光照条件的截图（图 1–图 8）'],
    ['源码与文档上传到公开代码仓库', '仓库地址见提交表／README'],
], widths=[6.4, 9.6], align_center=False)

# ---------------------------------------------------------------------------
#  9 运行说明
# ---------------------------------------------------------------------------
heading('九、运行与复现', 1, new_page=True)
heading('9.1 构建', 2)
para('方式一（MinGW-w64，推荐）：把 MinGW 的 bin 目录加入 PATH，进入工程目录执行 build.ps1 或双击 build.bat，'
     '脚本会先编译 third_party 中的 GLFW 源码生成静态库，再编译 glad 与项目源码，产物为 build\\BackroomsGL.exe。', indent_chars=2)
para('方式二（Visual Studio 2022 + CMake）：执行 cmake -S . -B build -G “Visual Studio 17 2022” -A x64，'
     '再执行 cmake --build build --config Release；CMake 会自动把 shaders 目录复制到可执行文件旁。', indent_chars=2)

heading('9.2 操作与命令行', 2)
table([
    ['操作 / 参数', '说明'],
    ['W A S D', '前后左右移动'],
    ['鼠标', '转动视角（启动后自动捕获鼠标）'],
    ['Shift', '加速跑'],
    ['F1', '释放鼠标'],
    ['Esc', '退出程序'],
    ['--seed N', '指定随机种子复现布局'],
    ['--shot dir', '无窗口渲染 8 张截图后退出'],
    ['--walktest', '无窗口自检（连通性、行走、撞墙）'],
], widths=[4.2, 11.8])

heading('9.3 复现本文档的截图', 2)
code_block([
    'build\\BackroomsGL.exe --seed ' + SEED + ' --shot docs\\images',
    '# 或直接观看同一张地图：',
    'build\\BackroomsGL.exe --seed ' + SEED,
])

para('说明：本项目的第三方库（GLFW、glad、GLM）均保留原始许可文件；其余代码与文档为本次作业原创。',
     indent_chars=2, space_before=10)

doc.save(OUT)
print('written', OUT)
