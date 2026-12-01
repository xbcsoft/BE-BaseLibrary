# Sciter 5.0.3.15 单行编辑框水平内边距（padding）吞边距与边缘点击补丁技术报告

- **目标引擎**：Sciter.JS `5.0.3.15`（Windows x86 32 位 & x64 64 位）
- **补丁方式**：纯二进制原地修补（**零新增 PE 节**、零 PE 头修改、输出文件与原版字节数完全一致，完全保留既有补丁如 64 位 `.fx64` 滚轮补丁）
- **适用控件**：仅作用于单行 `<input type="text">`（`ctl_type == 2`）与 `<input type="password">`（`ctl_type == 0xD`），不干涉 `<textarea>`（`0xB`）及其他控件

---

## 一、问题现象

1. **水平滚动吞边距**：给单行 `<input>` 直接设置左右 `padding`（如 `padding: 0 10px`）后，文本未超出宽度时左右留白正常；一旦文本超出编辑框宽度发生水平滚动，左右 `padding` 随即消失，文字与蓝色选中背景直接贴死左右边框。
2. **左滑回退不恢复**：将选中区或光标拖到右侧再拖回最左侧后，左侧 `padding` 无法复原，首字符依然贴死左边框。
3. **左侧边缘点击越界**：文本向左滚出后，点击左侧 `padding` 间隙会命中被滚出可视区的不可见字符。
4. **末尾间隙点击无法落到末字符之后（二次修正）**：在第一版补丁对单击坐标同时做左右夹紧后，滚动到文本最末尾时，点击右侧 `padding` 间隙会导致光标落在最后一个字符之前（无法聚焦到末字符之后）；加入一个字符后又恢复正常。

---

## 二、根因分析

### 1. 引擎吞边距根因（x86 / x64 逻辑一致）
在 `html::block` 水平布局度量函数（x86 `sub_100FB785` / x64 `sub_18016ABE0`）中，当 `overflow-x` 为可滚动类型（`<input>` 默认 `overflow-x: hidden-scroll`，值为 `4`）或 `box-sizing: border-box` 时，Sciter 会把水平 `padding`（以及 `border-box` 下的 `border`）转移到 `layout->inner_padding`（和 `layout->inner_border`），同时将外层 `padding` 归零。

但后续三处渲染与交互逻辑未同步计入 `insetL = inner_border.left + inner_padding.left` 与 `insetR = inner_border.right + inner_padding.right`：
1. **裁剪区计算（`get_clip_rect`）**：默认返回 `[0, 0, layout.w, layout.h]`，未将左右边界内缩 `insetL / insetR`，导致滚动后的文本与选中高亮画进了 `padding` 区域。
2. **光标可见区滚动（`edit_ctl::ensure_caret_visible`）**：将光标 X 坐标与 `[viewL, viewR]` 比较而非 `[viewL + insetL, viewR - insetR]`，导致向右滚动贴边、向左回退时 `scroll_x` 停在 `insetL` 而无法回到 `0`。
3. **鼠标落点命中（`edit_ctl::set_caret_from_point`）**：普通单击（`extend_selection == 0`）未对左侧 `padding` 间隙做夹紧。

### 2. 末尾间隙点击落到末字符前半区根因（CDB 实测）
第一版补丁在 Hook 3 中同时做了左右夹紧：`pt.x = clamp(pt.x, insetL, layout.w - insetR)`。在 32 位 `SciterUI.exe` 中通过 CDB 在 `sub_1004BA28`（`elem->vt[+0x50C]`）和 `sub_10135593`（Hook 2）下断点实测发现：

- 文本总宽 `594`，`viewR = 405`，`insetL = insetR = 7`，`visR = 398`，按 `End` 滚到最右端时 `scrollX = 197`（`max_scroll_x`），此时末字符 `框` 位于 `[381 .. 397]`，末字符之后光标在 `caretL = 397`。
- 点击最右侧 `padding` 间隙时原始 `pt.x = 403`：
  - 被右侧夹紧为 `pt.x = 398` 时，`sub_1004BA28` 经 `to_inner` 转换并叠加 `scrollX` 后传给 `sub_101027AF`（`text_layout::find_pos`）的值为 `FIND_POS x = 595`，命中落点落在 `框` 的左半区，光标被吸到 `框` 前面（`caretL = 381`）；
  - 不做右侧夹紧时，原始 `pt.x = 403` -> `FIND_POS x = 600`，精准命中 `框` 之后（`caretL = 397`）。
- **修正方案**：Hook 3 仅保留左侧夹紧（`pt.x < insetL -> pt.x = insetL`），移除右侧 `visR` 夹紧，使滚到最末尾时点击右侧 `padding` 间隙能够稳定落到最后一个字符之后。

---

## 三、补丁实现细节（零新增节）

### 公共辅助函数 `get_edit_insets(elem)`
遍历 `elem->behaviors` 链表，调用虚函数 `bhv->ctl_type()`：
- 若命中 `2`（`CTL_EDIT`）或 `0xD`（`CTL_PASSWORD`），读取 `layout = elem->layout`，返回：
  - `insetL = (int16)layout->inner_border.left + (int32)layout->inner_padding.left`
  - `insetR = (int16)layout->inner_border.right + (int32)layout->inner_padding.right`
- 否则返回 `insetL = 0, insetR = 0, layout = 0`（对 `<textarea>` 及所有非单行编辑框零副作用）。

---

### 1. 32 位版本（`sciter_5.0.3.15_fix.dll`）

- **文件大小**：`6,558,720` 字节（与原版完全一致，0 新增节）
- **原版 SHA-256**：`E61545FE82B77BAD8B6DCA4F4853237471BBDB53F4DA98C6A2366B5D0A706D01`
- **补丁 SHA-256**：`E21872936B99D58A8C209DAB3D17F31EC7B4A4C3DFA4F52FFC6D296AF9309FC2`

#### 结构体偏移（x86）
| 字段 | 偏移 | 说明 |
| --- | --- | --- |
| `this->elem` | `+0x8C` | `edit_ctl` 指向关联 DOM 元素 |
| `elem->layout` | `+0x9C` | 布局对象指针 |
| `elem->behaviors` | `+0xB8` | behavior 链表头 |
| `bhv->next` | `+0x14` | 下一个 behavior |
| `bhv->vt[+0x20]` | `+0x20` | `ctl_type()` |
| `layout->width` | `+0x08` | 宽度（`int32`） |
| `layout->inner_border.left / right` | `+0x34 / +0x38` | 内边框（`int16`） |
| `layout->inner_padding.left / right` | `+0x48 / +0x50` | 内边距（`int32`） |

#### 洞穴与 Hook 布局（全部位于 `.text` 原有零填充 / `0xCC` 填充洞穴）
| 区域 | RVA | File Offset | 占用 / 容量 | 用途 |
| --- | --- | --- | --- | --- |
| `CAVE_TAIL` | `0x00491D9A` | `0x0049119A` | `99 / 102 B` | `get_edit_insets` + `H1_TRAMP` + `H3_CLAMP1` |
| `CAVE_H2L` | `0x00427C8C` | `0x0042708C` | `13 / 20 B` | Hook 2 左边界滚动修正 |
| `CAVE_H2R` | `0x00427CAF` | `0x004270AF` | `13 / 17 B` | Hook 2 右边界滚动修正 |
| `CAVE_H3A` | `0x0043315D` | `0x0043255D` | `17 / 19 B` | Hook 3 入口（仅 `extend_selection == 0` 触发） |
| `CAVE_H3B` | `0x00427C50` | `0x00427050` | `16 / 16 B` | Hook 3 判空与读取 `layout.w` |
| `CAVE_H3C` | `0x0043F621` | `0x0043EA21` | `14 / 15 B` | Hook 3 左侧 `insetL` 夹紧 |
| `CAVE_H3D` | `0x004388E1` | `0x00437CE1` | `4 / 15 B` | Hook 3 还原寄存器并返回（不夹紧右侧） |
| **Hook 1** (`sub_100FEAB1`) | `0x000FEB06` | `0x000FDF06` | `8 / 8 B` | 跳转至 `H1_TRAMP`，内缩裁剪区左右边界 |
| **Hook 2** (`sub_10135593`) | `0x0013561F` | `0x00134A1F` | `31 / 31 B` | 原地调用 `get_edit_insets` 与 `CAVE_H2L/H2R` |
| **Hook 3** (`sub_1013578C`) | `0x001357B1` | `0x00134BB1` | `11 / 11 B` | 调用 `CAVE_H3A` 对单击 `pt.x` 做左侧夹紧 |

---

### 2. 64 位版本（`sciter64_5.0.3.15_fix.dll`）

- **文件大小**：`8,510,464` 字节（与原版完全一致，0 新增节，原 `.fx64` 节完全不动）
- **原版 SHA-256**：`3824C908B639D34C9CF0A493080EB074554287C53D8ABF596445CA90DFD633F4`
- **补丁 SHA-256**：`D9E62588F13CEC7E953CE046221F5149EABAE9EF4E8A73537B63C47D68499EB6`

#### 结构体偏移（x64）
| 字段 | 偏移 | 说明 |
| --- | --- | --- |
| `this->elem` | `+0xD0` | `edit_ctl` 指向关联 DOM 元素 |
| `elem->layout` | `+0xE8` | 布局对象指针 |
| `elem->behaviors` | `+0x120` | behavior 链表头 |
| `bhv->next` | `+0x28` | 下一个 behavior |
| `bhv->vt[+0x40]` | `+0x40` | `ctl_type()` |
| `layout->width` | `+0x10` | 宽度（`int32`） |
| `layout->inner_border.left / right` | `+0x5C / +0x60` | 内边框（`int16`） |
| `layout->inner_padding.left / right` | `+0x74 / +0x7C` | 内边距（`int32`） |

#### 洞穴与 Hook 布局（`.text` 尾部连续零填充，严格满足 Win64 16 字节栈对齐与 32 字节 Shadow Space）
| 区域 | RVA | File Offset | 占用 / 容量 | 用途 |
| --- | --- | --- | --- | --- |
| `CAVE_TEXT_TAIL` | `0x00617E80` | `0x00617280` | `301 / 384 B` | 连续存放 `get_edit_insets`（`0x617E80`）、`H1_TRAMP`（`0x617EE0`）、`H2_TRAMP`（`0x617F10`）、`H3_TRAMP`（`0x617F60`） |
| **Hook 1** (`sub_18016FAA8`) | `0x0016FB0B` | `0x0016EF0B` | `8 / 8 B` | 跳转至 `H1_TRAMP`，内缩裁剪区左右边界后回跳 `0x16FB4F` |
| **Hook 2** (`sub_1801BDA78`) | `0x001BDB1D` | `0x001BCF1D` | `42 / 42 B` | 跳转至 `H2_TRAMP`，按 `[visL, visR]` 修正 `scroll_x` 并完整保留 4 个活跃寄存器后回跳 `0x1BDB47` |
| **Hook 3** (`sub_1801BDC88`) | `0x001BDCB1` | `0x001BD0B1` | `13 / 13 B` | 跳转至 `H3_TRAMP`，仅在 `sil == 0` 时对 `pt.x` 做左侧 `insetL` 夹紧后回跳 `0x1BDCBE` |

---

## 四、验证清单

1. **反汇编校验（x86 / x64 CDB）**：全部 Hook 入口、洞穴代码、相对跳转位移与寄存器生命周期校验无误。
2. **实机交互测试（32 位 & 64 位 `SciterUI.exe`）**：
   - 长文本向右拖选超出右边缘：左右 `padding` 始终完整，蓝色选中高亮齐平裁剪在 `padding` 边界内；
   - 向左拖选回退至最左端 / 按 `Home`：首字符完整恢复左侧 `padding`（`scroll_x == 0`）；
   - 按 `End` 滚到最右端：末字符保留右侧 `padding`，光标完整可见；
   - 滚到最右端后点击最右侧 `padding` 间隙：光标精准落在最后一个字符之后；
   - 滚到右侧后点击最左侧 `padding` 间隙：光标精准落在最前可见字符处，不误跳到左侧被裁掉的不可见字符；
   - `<textarea>` 多行编辑框无任何副作用。
