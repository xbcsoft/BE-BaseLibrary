# Sciter HTML 兼容性及移植避坑指南

本指南基于当前项目搭载的 SciterUI 引擎实测验证，仅收录**经实测确认存在兼容性差异或渲染缺陷**的条目。

## 目录与速查索引

- **[一、自绘窗口标准案例](#一自绘窗口标准)**
- **[二、实测确认的兼容性问题与规范](#二实测确认的兼容性问题与规范)**
  1. **[布局系统：`display: flex` 不生效与 `width: 100%` 挤压陷阱](#1-布局系统display-flex-不生效与-width-100-挤压陷阱)** — 标准 Flexbox 不生效需改用 `flow` + `border-spacing`；同行内 `width: 100%` 会将兄弟标签挤成单字竖排，应改用 `width: 1*`。
  2. **[滑块控件：`input[type="range"]` 不支持与 `hslider` 端点溢出](#2-滑块控件inputtyperange-不支持与-hslider-端点溢出)** — 滑块必须使用 `<input type="hslider">` + `> button`，并预留半个滑块宽度的左右 `margin` 防两端溢出。
  3. **[鼠标穿透：`pointer-events: none` 不支持与绝对定位遮挡](#3-鼠标穿透pointer-events-none-不支持与绝对定位遮挡)** — 覆盖层设置 `pointer-events: none` 仍会吞掉下方按钮点击；弹性父容器内绝对定位铺满需用 `left/right/top/bottom: 0`。
  4. **[输入框与下拉框文本对齐：严禁对原生 `<input>` / `<select>` 设置 `flow: horizontal`](#4-输入框与下拉框文本对齐严禁对原生-input--select-设置-flow-horizontal)** — 原生 `<input>` 加 `flow: horizontal` 会导致文字彻底消失变白框，`<select>` 会挤掉下拉箭头。
  5. **[CSS3 滤镜：`filter: brightness()` 参数语义与标准浏览器不同（易变纯白块）](#5-css3-滤镜filter-brightness-参数语义与标准浏览器不同易变纯白块)** — `brightness(val)` 在 Sciter 中为加性白色偏移（`0` 为原色，`>=1.0` 直接过曝成纯白块，`0.4` 反而泛白）。
  6. **[原生 `<button>` 默认内边距与居中写法](#6-原生-button-默认内边距与居中写法)** — 内核已内置 `box-sizing: border-box; padding-inline: 6px;` 对齐 Chrome，窄按钮/图标按钮需显式重置 `padding: 0`。
  7. **[进度条填充消失真相：空 `div` 子元素 `height: 100%` 高度塌陷为 `0`（切勿误用 `65%%`）](#7-进度条填充消失真相空-div-子元素-height-100-高度塌陷为-0切勿误用-65)** — 空子 `div` 的 `height: 100%` 会塌陷为 `0px`，应改用 `height: *`；单子节点切勿用 `65%%`（会独占 100% 宽度）。
  8. **[视口单位与网格布局：`100vw` 溢出阴影区、`display: grid` 不支持](#8-视口单位与网格布局100vw-溢出阴影区display-grid-不支持)** — `100vw` 含外围阴影边距会冲出 `body`；`display: grid` 完全不支持。
  9. **[弹性卡片高度塌陷陷阱：无显式高度的 `flow: horizontal` 子项慎用 `overflow: hidden`](#9-弹性卡片高度塌陷陷阱无显式高度的-flow-horizontal-子项慎用-overflow-hidden)** — 未设 `height` 的横向弹性卡片设 `overflow: hidden` 会导致内容高度塌陷为 `0px`，应改用 `overflow-x: hidden`。
  10. **[弹出层与下拉菜单：使用 `<popup>` 突破裁剪并与触发按钮解绑](#10-弹出层与下拉菜单使用-popup-突破裁剪并与触发按钮解绑)** — 普通 `absolute` 无法逃逸 `overflow: hidden`；`<popup>` 应置于 `<button>` 外部平级定义。
  11. **[复选框与单选框：标准 `radial-gradient(circle, ...)` 不生效，推荐显式 DOM 节点绘制](#11-复选框与单选框标准-radial-gradientcircle--不生效推荐显式-dom-节点绘制)** — `radial-gradient(circle, ...)` 语法不兼容，推荐使用隐藏 `<input>` 配合显式 `<span>` 节点绘制。
  12. **[自定义滚动条：`::-webkit-scrollbar` 不支持，需使用 `@set`](#12-自定义滚动条-webkit-scrollbar-不支持需使用-set)** — 使用 `@set` 定义 `.base` 与 `.slider` 并通过 `vertical-scrollbar` 挂载。
  13. **[DOM `insertBefore`：参照节点非直接一级子节点时静默退化为 `appendChild`](#13-dom-insertbefore参照节点非直接一级子节点时静默退化为-appendchild)** — 参照节点不是直接子节点时不抛错而是追加到末尾。
  14. **[CSS 数学函数：支持 `calc()`，但不支持 `clamp()` / `min()` / `max()`](#14-css-数学函数支持-calc但不支持-clamp--min--max)** — `calc()` 正常可用，`clamp()`、`min()`、`max()` 会被解析器丢弃。
  15. **[文本节点划选复制：CSS `user-select: text` 无效，需使用 `selectable`](#15-文本节点划选复制css-user-select-text-无效需使用-selectable)** — 为需框选复制的元素添加 HTML `selectable` 属性或 `behavior: selectable`。
  16. **[容器内水平居中：`justify-content: center` 无效，需用弹簧边距 `*` 或 `content-horizontal-align`](#16-容器内水平居中justify-content-center-无效需用弹簧边距--或-content-horizontal-align)** — 使用 `margin: 0 *;` 或 `content-horizontal-align: center;`。
  17. **[`selectable` 文本右键菜单坐标：`contextmenu` 坐标归零且 `Window.this.cursorPos` 不存在](#17-selectable-文本右键菜单坐标contextmenu-坐标归零且-windowthiscursorpos-不存在)** — 在 `mousedown`（`e.button === 2`）阶段缓存 `e.clientX / e.clientY` 供 `contextmenu` 使用。
  18. **[自适应最大宽度居中陷阱：`width: *` 与 `margin: 0 *` 同时设置会被压缩为 `1/3` 宽度](#18-自适应最大宽度居中陷阱width--与-margin-0--同时设置会被压缩为-13-宽度)** — `width: 1*` 与左右 `margin: 1*` 会三等分父容器宽度；应改在父容器设 `content-horizontal-align: center;`，子容器仅写 `width: *; max-width: 680px;`。
  19. **[横向弹性行内单行省略号消失：`flow: horizontal` 子项写 `overflow: hidden` 导致文字高度塌陷为 `0`](#19-横向弹性行内单行省略号消失flow-horizontal-子项写-overflow-hidden-导致文字高度塌陷为-0)** — 单行省略文本（`text-overflow: ellipsis`）在 `flow: horizontal` 内不能裸写 `overflow: hidden`，应改用 `overflow-x: hidden`。
  20. **[粗体下 Unicode 几何符号变缺字方框 `▯` 与 Emoji 单色退化](#20-粗体下-unicode-几何符号变缺字方框--与-emoji-单色退化)** — `font-weight: 600` 下 `▾` 等符号会变乱码方框 `▯`，Emoji 会退化为老旧黑白字形；箭头需重置 `font-weight: normal`，图标推荐统一用内联 `<svg>`。
  21. **[中英文混排行内胶囊标签（`inline-block`）基线偏下坠出](#21-中英文混排行内胶囊标签inline-block基线偏下坠出)** — 段落内嵌的 `display: inline-block` 徽章默认按 `baseline` 对齐会下坠，需显式加 `vertical-align: middle;`。
  22. **[鼠标按键编码差异：左键 `e.button` 为 `1`（非标准 `0`）与窄轨拖拽捕获](#22-鼠标按键编码差异左键-ebutton-为-1非标准-0与窄轨拖拽捕获)** — Sciter 中 `MAIN_MOUSE_BUTTON = 1`，左键点击/拖拽写 `e.button !== 0` 会静默失效；窄轨拖拽应使用 `el.state.capture("strict")` 并辅以 `document` 监听兜底。
  23. **[JS/CSS 缺失特性：`performance` 未定义、`::placeholder` 不被识别及 `:empty` 误命中 `<input>`](#23-jscss-缺失特性performance-未定义placeholder-不被识别及-empty-误命中-input)** — Sciter QuickJS 无 `window.performance`（需改用 `Date.now()`）；CSS 写 `::placeholder` 会触发 `unrecognized css selector` 报错，且 `:empty` 会无条件命中无子节点的 `<input>`。
- **[附录零（AI 模型必看）：强制避坑与窗口架构规范](#附录零ai-模型必看强制避坑与窗口架构规范)** ⭐ **所有 AI 编写/重构 SciterUI 页面前必读**
  1. **[多页切换隐藏规范：淘汰“四合一”，强制 `display: none` + `offsetHeight` / `flow: stack`](#必看-1多页切换隐藏规范淘汰四合一强制-display-none--offsetheight--flow-stack)**
  2. **[`window-frame="extended"`（DWM 阴影模式）外壳、最大化防闪烁与边框规范](#必看-2window-frameextendeddwm-阴影模式外壳最大化防闪烁与边框规范)**
  3. **[AI 编码自检红线清单（高频易错特性速查）](#必看-3ai-编码自检红线清单高频易错特性速查)**
- **[附录一：标准可复用自绘组件实现（精简版参考）](#附录一标准可复用自绘组件实现实测精简版)**
  1. **[选择框与单选框（`.gui-check`）：圆角锯齿成因与 `box-shadow` 微羽化抗锯齿方案](#1-选择框与单选框gui-check圆角锯齿成因与-box-shadow-微羽化抗锯齿方案)**
  2. **[开关按钮与组合按钮组（`.gui-switch` & `.metro-btn-group`）](#2-开关按钮与组合按钮组gui-switch--metro-btn-group)**
  3. **[编辑框防失焦右键菜单（`#textContextMenu`）](#3-编辑框防失焦右键菜单textcontextmenu)**
  4. **[自绘下拉框与可编辑组合下拉框（`.metro-select` & `.metro-combobox`）](#4-自绘下拉框与可编辑组合下拉框metro-select--metro-combobox)**
  5. **[自绘 DOM 滑块条（`.custom-slider`）](#5-自绘-dom-滑块条custom-slider)**
  6. **[线性进度条与 SVG 矢量环形进度条（`.metro-progress` & `.progress-ring`）](#6-线性进度条与-svg-矢量环形进度条metro-progress--progress-ring)**
  7. **[选项卡面板（`.metro-tabs`）](#7-选项卡面板metro-tabs)**
  8. **[模态对话框遮罩层（`.metro-dialog-overlay`）](#8-模态对话框遮罩层metro-dialog-overlay)**
  9. **[侧滑抽屉面板（`.metro-flyout`）](#9-侧滑抽屉面板metro-flyout)**
- **[附录二：SVG 与高频动画渲染规范与避坑](#附录二svg-与高频动画渲染规范与避坑实测精简版)**
  1. **[SVG 视口变换：严禁在 JS 中动态修改根 `<svg>` 的 `viewBox`（易致 Direct2D 坐标失效全白屏）](#1-svg-视口变换严禁在-js-中动态修改根-svg-的-viewbox易致-direct2d-坐标失效全白屏)**
  2. **[SVG 图层隔离裁切：严禁在带有 `opacity` 的 `<g>` 容器内对后代应用 `transform`（Direct2D 静态包围盒裁切陷阱）](#2-svg-图层隔离裁切严禁在带有-opacity-的-g-容器内对后代应用-transformdirect2d-静态包围盒裁切陷阱)**
  3. **[环形进度条：`conic-gradient` 不支持、SVG `<circle transform="rotate">` 起点错位](#3-环形进度条conic-gradient-不支持svg-circle-transformrotate-起点错位)**
  4. **[骨架屏扫光动画：`linear-gradient` 不支持 `background-position` 关键帧动画](#4-骨架屏扫光动画linear-gradient-不支持-background-position-关键帧动画)**
  5. **[High DPI 整窗快照（`Graphics.Image`）与 `paintForeground` 动画](#5-high-dpi-整窗快照graphicsimage与-paintforeground-动画)**
  6. **[高频复杂动画：`<svg>` DOM 瓶颈、定时器选型（`setInterval` vs `rAF`）与 Direct2D 即时绘制（`paintContent(gfx)`）](#6-高频复杂动画svg-dom-瓶颈定时器选型setinterval-vs-raf与-direct2d-即时绘制paintcontentgfx)**

---

## 一、自绘窗口标准案例

#### 三款初始模板：

$(BEInstall)/demoTemplates/SciterUI(完全自绘可透明)/__demo

$(BEInstall)/demoTemplates/SciterUI(原生窗口外观)/__demo

$(BEInstall)/demoTemplates/SciterUI(原生阴影半自绘)/__demo

PS：当然AI根据用户初始的项目直接开干无需检索读取上方的内容（因为也是从这3个模板进行派生的）

> **⚠️ DEBUG 版 HTML 路径规范（强制）**：模板工程已将调试启动目录设置为 `$(ProjectDir)\out`，因此 `#ifdef _DEBUG` 下的 `cs.文件_html = "index.html";`（以及其他子窗口如 `"settings.html"`）**只写相对路径即可，严禁擅自改成 `取运行目录() + "/index.html"`**。

#### 推荐标杆完整UI皮肤案例：

`$(BEInstall)/BEModExamples/SciterUI/MahApps.Metro` （含其中的`@可复用组件拆分`）

#### 三个D2D最佳案例实践（需要做高性能复杂动画时建议参考）：

$BEInstall/BEModExamples/SciterUI/

总例1：综合展示(换肤特效)

总例2：高频渲染交易行情demo(50W行虚表记录丝滑滚动)

总例3：鹈鹕骑自行车



---

## 二、实测确认的兼容性问题与规范

### 1. 布局系统：`display: flex` 不生效与 `width: 100%` 挤压陷阱

#### 实测现象
1. **标准 CSS Flexbox（`display: flex`、`flex: 1`、`flex-wrap`、`gap`）不生效**：
   - 容器设置 `display: flex; gap: 12px;` 时，引擎会忽略 `display: flex` 与 `gap`：若子元素为 `<div>`（块级），会直接退化为垂直堆叠（`display: block`），`flex: 1` 和 `flex-wrap: wrap` 均无效；若子元素为 `<span>`（行内），则退化为普通行内文本流，仅靠 HTML 空白符产生间距。
2. **横向排版中 `width: 100%` 会挤压兄弟节点导致文字单字竖排**：
   - 在垂直容器（`flow: vertical; width: 1*`）内，子控件设 `width: 100%` 会因默认 `content-box` 加上边框内边距而轻微超出父容器；且若给 `<input>` 强加 `box-sizing: border-box` 会导致输入框高度变矮、文字下缘被裁切。
   - 在水平容器（`flow: horizontal`）内，子控件若使用 `width: 100%` 试图占满剩余空间，会直接按父容器总宽度的 100% 计算，将左侧兄弟文本标签挤压成“单字垂直排版”，并将右侧兄弟节点彻底挤出可视区外。

#### 正确写法
- **使用 Sciter 原生 `flow` 替代 Flexbox**：
  - 水平单行：`flow: horizontal;`
  - 水平自动换行：`flow: horizontal-flow;`
  - 垂直排列：`flow: vertical;`
  - 子元素间距：使用 `border-spacing: 8px;` 替代 `gap`。
- **使用弹性比例单位 `*`（或 `1*`）替代 `width: 100%`**：
  ```css
  .row {
      flow: horizontal;
      border-spacing: 8px;
  }
  .row > input {
      width: 1*; /* 自动占满同行剩余空间，不挤压兄弟标签，且自动计入自身边框内边距 */
  }
  ```

---

### 2. 滑块控件：`input[type="range"]` 不支持与 `hslider` 端点溢出

#### 实测现象
1. **`<input type="range">` 彻底失效**：
   - 默认不设宽高时渲染尺寸为 `0×0`（完全不可见），内部不会生成滑块子节点（`querySelector("button")` 为 `null`）。
   - 即使显式设置宽高和背景色，也仅渲染为普通静态色块，无任何滑块交互行为，`accent-color` 与 `::-webkit-slider-thumb` 伪元素均无效。
2. **`<input type="hslider">` 两端滑块半宽溢出（Thumb Overhang）**：
   - Sciter 水平滑块必须写为 `<input type="hslider">`（垂直为 `vslider`），其内部会自动创建一个 `<button>` 子元素作为滑块圆钮（通过 `.slider > button` 选择器设置样式）。
   - 当滑块位于 `value="0"` 和 `value="100"` 两端极值时，是以滑块圆心对齐轨道左右端点的。若滑块宽度为 `16px`，在无左右外边距的卡片容器内，滑块在 0% 和 100% 处会分别向左、向右溢出父容器边框各 `8px`（半个滑块宽度）。

#### 正确写法
- 使用 `<input type="hslider">`，通过子选择器 `> button` 定制滑块，并为轨道预留等于“滑块半宽”的左右 `margin`：
  ```css
  .gui-range {
      width: *;
      height: 6px;
      margin: 6px 8px; /* 左右留出半个滑块宽度(8px)，防止 0% 和 100% 时滑块溢出父容器边框 */
      background: #ccc;
      border-radius: 3px;
      border: none;
      padding: 0;
  }
  .gui-range > button {
      width: 16px;
      height: 16px;
      border-radius: 8px;
      background: #8b5cf6;
      border: none;
  }
  ```

---

### 3. 鼠标穿透：`pointer-events: none` 不支持与绝对定位遮挡

#### 实测现象
1. **`pointer-events: none` 完全无效**：
   - 当绝对定位层（如 `position: absolute; left: 0; right: 0; top: 0; bottom: 0; z-index: 99; pointer-events: none;`）覆盖在按钮上方时，鼠标点击该按钮区域会被上层绝对定位 `div` 直接吞掉，底层按钮无法收到任何点击或悬停（`:hover`）事件。
2. **绝对定位层 `width: 100%; height: 100%` 在弹性父容器下会收缩**：
   - 在 `flow: horizontal` 的 `position: relative` 父容器内，若绝对定位子元素写 `left: 0; top: 0; width: 100%; height: 100%`，宽度会塌陷为内部文本的最小折行宽度；若确实需要铺满相对定位父容器，应使用四边锚定 `left: 0; right: 0; top: 0; bottom: 0;`。

#### 正确写法
- 切勿使用全宽绝对定位层加 `pointer-events: none` 承载居中标题或装饰层。
- 居中浮层应仅包裹文字自身宽度（不设全宽），利用 `left: 50%; top: 50%; transform: translate(-50%, -50%);` 紧凑居中，避开两侧可交互按钮的物理区域：
  ```css
  .titlebar-center-label {
      position: absolute;
      left: 50%;
      top: 50%;
      transform: translate(-50%, -50%);
  }
  ```

---

### 4. 输入框与下拉框文本对齐：严禁对原生 `<input>` / `<select>` 设置 `flow: horizontal`

#### 实测现象
1. **对 `<input>` 设置 `flow: horizontal` 会导致输入文本彻底消失**：
   - 切勿将 `flow: horizontal; content-vertical-align: middle;` 套用到原生 `<input>` 或 `<select>` 上：一旦给原生 `<input>` 添加 `flow: horizontal`，会破坏其内置 `edit` 行为的内部文本流，导致输入框内的文字**完全不可见（变成空白框）**。
2. **对原生 `<select>` 设置 `flow: horizontal` 会破坏下拉箭头布局**：
   - 原生 `<select>` 内部包含 `caption` 与下拉按钮，强加 `flow: horizontal` 会覆盖其默认的内部复合结构，导致右侧下拉箭头被挤出可视范围。
3. **未设显式高度时对 `<input>` 设置 `box-sizing: border-box` 会裁切文字底部**：
   - `<input>` 默认高度仅够容纳单行文字，若不设足够高的 `height` 就直接加 `box-sizing: border-box`，上下内边距与边框会向内挤压内容区，导致文字下半部分被截断。

#### 正确写法
- 原生 `<input>` 与 `<select>` 保持默认 `flow`，直接设置显式 `height` 与左右 `padding`（如需垂直居中可单独加 `content-vertical-align: middle;`，**切勿添加 `flow: horizontal`**）：
  ```css
  input[type="text"], select {
      height: 28px;
      padding: 0 8px;
      content-vertical-align: middle; /* 可选，严禁配合 flow: horizontal */
  }
  ```

---

### 5. CSS3 滤镜：`filter: brightness()` 参数语义与标准浏览器不同（易变纯白块）

#### 实测现象
- Sciter **支持** `filter: blur(3px)`、`filter: grayscale(100%)`、`filter: opacity(0.25)` 等滤镜。
- **核心陷阱在于 `filter: brightness(val)` 的参数语义**：
  - 标准浏览器中，`brightness(1.0)` 表示原色不变，`1.2` 表示提亮 20%，`0.4` 表示压暗至 40%。
  - 而在 Sciter 中，`brightness(val)` 是**加性偏移量**（`0` 为原色不变，正数为叠加白色提亮）：
    - 若照搬网页写法设置 `filter: brightness(1.1)` 或 `brightness(1.6)`（`>= 1.0`），元素会直接过曝变成**纯白色块**（在白底上彻底消失）！
    - 若照搬网页压暗写法设置 `filter: brightness(0.4)`，元素不仅不会变暗，反而会**大幅泛白变浅**！

#### 正确写法
- 按钮/卡片的 `:hover`（提亮）和 `:active`（压暗）切勿使用浏览器的 `filter: brightness(1.1)` / `brightness(0.9)`，应直接显式指定 `:hover` 与 `:active` 的背景色值并配合 `transition: background-color 0.15s ease;`。

---

### 6. 原生 `<button>` 默认内边距与居中写法

#### 实测现象
- 原生 `<button>` 正常支持固定高度、`:hover`/`:active` 及作为 `position: relative` 绝对定位锚点，常规按钮直接使用原生 `<button>` 即可。
- `SciterUI` 内核封装已在 `MasterCSS` 中内置 `button { box-sizing: border-box; padding-inline: 6px; }`（对齐 Chrome 默认行为）。
- 编写**窄按钮、纯图标按钮、标题栏按钮**时，仍需按需显式设置 `padding: 0;`（若页面写了全局 `* { padding: 0; }` 则会自动覆盖 UA 层）。

#### 正确写法
- 常规按钮直接使用原生 `<button>`；定宽窄按钮/图标按钮显式重置 `padding: 0;`，配合 `flow: horizontal; content-vertical-align: middle; content-horizontal-align: center;` 实现精准居中：
  ```css
  .btn {
      padding: 0 12px;
      height: 28px;
      flow: horizontal;
      content-vertical-align: middle;
      content-horizontal-align: center;
  }
  ```

---

### 7. 进度条填充消失真相：空 `div` 子元素 `height: 100%` 高度塌陷为 `0`（切勿误用 `65%%`）

#### 实测现象
1. **`height: 100%` 导致进度条高度为 `0px`**：
   - 在 `width: 1*` 的进度条轨道内，子元素 `.bar { width: 65%; height: 100%; }` 的 `width: 65%` 计算正常，**真正被算成 `0` 的是 `height: 100%`**！在 Sciter 中，普通块级容器（未设 `flow`）或存在无定高中间包裹层时，即便外层写了固定 `height: 8px`，空子 `div` 的 `height: 100%` 依然会直接塌陷为 `0px` 高（仅“直接父容器同时具备 `flow` 与显式/兄弟定高”时才生效）；而 **`height: *` 在普通块级与 `flow` 容器下都能稳定撑满**。
2. **切勿在单子节点进度条上误用 `width: 65%%`**：
   - `width: 65%%` 在 Sciter 中等价于 `0.65*`（按剩余空间比例分配）。当轨道内只有这一个子元素时，`65%%` 会直接独占 **100% 的轨道宽度**，完全失去 65% 的比例意义！

#### 正确写法
- **方案 A（推荐）**：保留 `width: 65%`，将子元素的 `height: 100%` 改为 `height: *`（或显式像素高度）：
  ```css
  .progress-track {
      width: 1*;
      height: 12px;
      background: #e5e7eb;
      border-radius: 6px;
      overflow: hidden;
  }
  .progress-bar {
      width: 65%; /* 宽度百分比正常生效 */
      height: *;  /* 核心：必须用 * 或明确 px，不能用 height: 100% */
      background: #10b981;
  }
  ```
- **方案 B**：单节点直接使用 `linear-gradient(to right, #8b5cf6 0%, #8b5cf6 65%, #e5e7eb 65%, #e5e7eb 100%)` 绘制进度。

---

### 8. 视口单位与网格布局：`100vw` 溢出阴影区、`display: grid` 不支持

#### 实测现象
1. **`100vw` / `100vh` 在透明阴影窗口中会溢出 `body`**：
   - 在自绘阴影窗口（`body { margin: 10px; }`）中，`100vw` 取的是根 `<html window-frame="transparent">` 的完整窗口宽度（含两侧各 `10px` 的阴影边距）。在 `body` 内部使用 `width: 100vw` 会比 `body` 宽出 `20px`，直接冲出窗口右边框侵入透明阴影区。
2. **`display: grid` 与 `grid-template-columns` 完全不支持**：
   - 设置 `display: grid; grid-template-columns: 1fr 1fr; gap: 10px;` 的容器会被引擎忽略网格属性，所有子项直接退化为普通垂直块级堆叠。

#### 正确写法
- 页面与容器铺满宽度统一使用 `width: *`（或 `1*`），切勿使用 `100vw` / `100vh`。
- 多列网格/双栏卡片使用 `flow: horizontal;` 配合子项 `width: 1*; border-spacing: 10px;`（多行换行使用 `flow: horizontal-flow;`）。

---

### 9. 弹性卡片高度塌陷陷阱：无显式高度的 `flow: horizontal` 子项慎用 `overflow: hidden`

#### 实测现象
1. **未设 `height` 的横向弹性子容器设置 `overflow: hidden` 会导致内容高度塌陷为 `0`**：
   - 在 `flow: horizontal` 行内，若给未设置固定 `height` 的卡片（`.card { width: 1*; padding: 6px; overflow: hidden; }`）直接设置 `overflow: hidden`（同时启用了 `overflow-y: hidden`），Sciter 在计算行高时不会将卡片内部子元素高度纳入度量，导致卡片内容高度塌陷为 **`0px`**（仅剩上下 `padding` 的高度，内部文字被全部裁掉不可见）！
2. **超长不换行文本撑破 `width: 1*` 等分宽度**：
   - 双栏 `width: 1*` 卡片若内部含有 `white-space: nowrap` 超长文本且未做横向溢出裁剪，左栏会被超长文本强行撑大（如 `414px vs 157px`），破坏 `1* : 1*` 的平分比例。

#### 正确写法
- 自适应高度的 `width: 1*` 卡片容器如需限制横向溢出，应使用 **`overflow-x: hidden;`**（不要写 `overflow: hidden;`），或者将 `overflow: hidden; text-overflow: ellipsis; white-space: nowrap;` 写在具体的单行文本子节点上：
  ```css
  .card-row {
      width: *;
      flow: horizontal;
      border-spacing: 10px;
  }
  .card {
      width: 1*;
      overflow-x: hidden; /* 核心：只裁剪横向溢出，避免 overflow-y: hidden 导致自适应高度塌陷为 0 */
      padding: 6px;
  }
  .ellipsis-text {
      width: *;
      overflow: hidden;
      text-overflow: ellipsis;
      white-space: nowrap;
  }
  ```

---

### 10. 弹出层与下拉菜单：使用 `<popup>` 突破裁剪并与触发按钮解绑

#### 实测现象
1. **普通 `position: absolute; z-index: 9999` 浮层无法逃逸祖先 `overflow: hidden`**：
   - 在含 `overflow: hidden`（如卡片或滚动面板）的容器内，普通绝对定位下拉框不论 `z-index` 多高，超出父容器边界的部分都会被物理截断。
2. **`<popup>` 嵌套在 `<button>` 内部易干扰按钮排版与连续切换**：
   - 将 `<popup>` 写在 `<button>` 内部时，不仅会污染按钮文本结构，在菜单栏多个按钮间快速切换弹出时，还容易因父按钮排版重算导致弹层坐标漂移到 `(0, 0)`；且销毁旧原生弹窗（`H-SMILE-POPUP`）后若未等下一帧就立即弹出新菜单，易引发状态冲突。
3. **`anchorEl.popup()` 下的 `mousedown` 冒泡关闭陷阱**：
   - 通过 `anchorEl.popup(popupEl, ...)` 打开 `<popup>` 后，`<popup>` 在逻辑事件链中仍属于 `anchorEl`。当用户点击菜单项时，`mousedown` 会从 `<popup>` **向上冒泡到 `anchorEl`**。若 `anchorEl` 的 `mousedown` 绑定了“已展开则关闭”的切换逻辑，刚按下菜单项就会触发 `anchorEl` 直接关闭 `<popup>`，导致后续 `mouseup` / `click` 彻底无响应。
4. **`<popup>` 菜单项加 `behavior: clickable` 监听 `click` 易失效**：
   - 在 `<popup>` 内给菜单项设置 `behavior: clickable;` 并监听 `click` 时，弹窗关闭时序极易吞掉 `click` 事件（仅触发到 `mousedown`）；而直接对普通 `div` 菜单项在 `<popup>` 上监听 `mouseup` 则稳定可靠。

#### 正确写法
- 使用原生 `<popup>` 标签，并将其置于 `<button>` 外部（平级或 `body` 末尾），通过 `anchorEl.popup(popupEl, "bottom-left")` 弹出：
  ```html
  <button class="menu-btn" id="btnMenu">菜单</button>
  <popup id="popMenu">
      <div class="pop-item" data-cmd="a">菜单项 1</div>
      <div class="pop-item" data-cmd="b">菜单项 2</div>
  </popup>
  ```
  ```js
  btnMenu.addEventListener("mousedown", function (e) {
      if (e.target && e.target.closest("popup")) return; // 过滤来自弹层内部的冒泡
      if (e.button === 2) return;
      e.preventDefault();
      if (popMenu.state.popup) { popMenu.state.popup = false; return; }
      popMenu.style.width = btnMenu.offsetWidth + "px"; // 需与触发器同宽时先同步宽度
      btnMenu.getBoundingClientRect(); // 刷新锚点布局坐标
      btnMenu.classList.add("open");
      btnMenu.popup(popMenu, "bottom-left");
  });

  // 阻止弹层内 mousedown 冒泡到触发按钮，避免刚按下菜单项就被触发按钮关闭
  popMenu.addEventListener("mousedown", function (e) {
      e.stopPropagation();
  });

  // 菜单项不设 behavior: clickable，直接在 <popup> 上监听 mouseup 执行命令
  popMenu.addEventListener("mouseup", function (e) {
      if (e.button === 2) return; // 过滤右键抬起
      var item = e.target.closest(".pop-item");
      if (!item || item.hasAttribute("disabled")) return;
      e.preventDefault();
      e.stopPropagation();
      popMenu.state.popup = false;
      // 执行 item 对应命令...
  });

  popMenu.addEventListener("popupdismissed", function () {
      btnMenu.classList.remove("open");
  });
  ```
- 菜单项 `.pop-item` **不要设置 `behavior: clickable;`**，应设非透明背景（如 `background: #ffffff;`）防止透明区域点击穿透；**切勿**在静态 CSS 中给 `popup` / `menu.context` 写 `display: block;`，否则未弹出时会直接露在页面文档流中；若需在单层 `<popup>` 之间切换，先记录目标并关闭当前 `<popup>`，等 `popupdismissed` 触发后在 `requestAnimationFrame` 中再调用 `anchorEl.popup(nextPopup, ...)`；由于 `<popup>` 弹出后触发器会失去 `:hover` 状态，应在弹出期间给触发器加上 `.open` 类维持高亮，并在 `popupdismissed` 时移除。
- **多级悬停级联菜单（推荐原生 `<menu class="context">` 嵌套）**：
  - 当需要鼠标移到父菜单项时自动在右侧展开二级子菜单，不要用两个 `<popup>` 强拼（普通 `<popup>` 同一时间只维持一个活动弹层），应使用 Sciter 原生 `<menu class="context">` 嵌套 `<li><menu class="context">`：
    ```html
    <menu id="moreMenu" class="context pop-menu">
        <li class="pop-item" data-cmd="multi"><span class="pop-label">多选</span><span class="pop-check"></span></li>
        <li class="pop-item">
            <span class="pop-label">排序</span>
            <span class="pop-arrow">›</span>
            <menu class="context pop-menu">
                <li class="pop-item" data-sort="default"><span class="pop-label">默认</span><span class="pop-check">✓</span></li>
            </menu>
        </li>
    </menu>
    ```
  - **关键避坑点**：
    1. **重置默认快捷键列样式**：`SciterUI.cpp` 为原生编辑框右键菜单注入了 `menu.context>li>span{margin-left:*;}` 与默认 `padding`，自定义 `<menu class="context">` 时需在 `menu > li > .pop-label` 上显式写 `display: block; width: 1*; margin: 0; text-align: left;`，并在 `li` 上设 `foreground-image: none;` 隐藏默认三角。
    2. **悬停/展开高亮必须用直接子代选择器 `>`**：二级 `<menu>` 是父 `<li>` 的 DOM 后代；若写成空格后代选择器（如 `li:hover .pop-check { color: #fff; }`），悬停父项展开子菜单时会把子菜单里的勾选符号一并染成白色导致“白底白字消失”。必须写成 `li.pop-item:hover > .pop-check` / `li.pop-item:current > .pop-arrow`（`:current` 用于子菜单展开期间保持父项高亮）。
    3. **事件差异**：原生 `<menu>` 内的 `<li>` 统一监听 **`click`** 执行命令（区别于单层 `<popup>` 监听 `mouseup`），但同样需在 `<menu>` 上拦截 `mousedown` 冒泡（`e.stopPropagation()`）并在触发按钮处过滤 `e.target.closest("menu, popup")`。

---

### 11. 复选框与单选框：标准 `radial-gradient(circle, ...)` 不生效，推荐显式 DOM 节点绘制

#### 实测现象
1. **标准 CSS3 `radial-gradient(circle, ...)` 在 Sciter 中无法渲染**：
   - 若对 `input[type="radio"]` 使用 `appearance: none;` 并尝试用浏览器标准的 `background: radial-gradient(circle, #8b5cf6 0%, #8b5cf6 45%, transparent 50%);` 绘制单选框内圆点，渐变会因语法不兼容而完全不显示（变成空心白圈）。
2. **`input` 仅设 `appearance: none` 会丢失勾选标记**：
   - 对 `<input type="checkbox">` 设置 `appearance: none` 后，默认对勾被移除，若不额外部署 SVG 背景或子 DOM 节点，选中时仅显示纯色方块。

#### 正确写法
- 使用 `<label>` 包裹隐藏的 `<input>`（保留表单状态），利用相邻 `<span>` 显式 DOM 节点绘制外观（复选框用双边框 `rotate(45deg)` 绘制对勾，单选框用内层圆角 `<span>` 绘制圆点）：
  ```html
  <label class="gui-check">
      <input type="checkbox" checked />
      <span class="gui-check-box"><span class="gui-check-mark"></span></span>
      <span>复选框</span>
  </label>
  ```
  ```css
  .gui-check { flow: horizontal; border-spacing: 6px; content-vertical-align: middle; cursor: default; } /* 禁加 behavior: clickable，否则覆盖 <label> 原生转发 */
  .gui-check input { display: none; }
  .gui-check-box {
      box-sizing: border-box; display: block;
      width: 16px; height: 16px; border-radius: 1px;
      border: 1px solid #888;
      flow: stack; content-horizontal-align: center; content-vertical-align: middle;
  }
  .gui-check input:checked + .gui-check-box {
      background: #0078d7; border-color: #0078d7;
  }
  .gui-check-mark {
      box-sizing: border-box; display: none;
      width: 6px; height: 10px;
      border-right: 1.5px solid #fff;
      border-bottom: 1.5px solid #fff;
      transform: rotate(45deg);
      margin-top: -2px;
  }
  .gui-check input:checked + .gui-check-box .gui-check-mark { display: block; }
  ```

---

### 12. 自定义滚动条：`::-webkit-scrollbar` 不支持，需使用 `@set`

#### 实测现象
- `::-webkit-scrollbar`、`::-webkit-scrollbar-thumb` 等 Chromium 伪元素在 Sciter 中完全无效，容器仍渲染默认的宽幅带上下箭头滚动条。

#### 正确写法
- 使用 Sciter 专有的 `@set` 规则集定义滚动条组件（`.base`、`.slider`），并在滚动容器上通过 `vertical-scrollbar`（或 `horizontal-scrollbar`）挂载，且滚动容器必须具有明确的尺寸（如 `height: *` 或固定像素高度）：
  ```css
  @set custom-vscroll {
      .base { width: 8dip; background: transparent; }
      .slider { margin: 2dip; border-radius: 4dip; background: rgba(0, 0, 0, 0.2); }
      .slider:hover { background: rgba(0, 0, 0, 0.35); }
  }
  .scroll-view {
      height: *;
      overflow-y: scroll;
      vertical-scrollbar: custom-vscroll;
  }
  ```

---

### 13. DOM `insertBefore`：参照节点非直接一级子节点时静默退化为 `appendChild`

#### 实测现象
- 调用 `parent.insertBefore(newNode, refNode)` 时，若 `refNode` 是 `parent` 的深层后代而非**直接一级子节点**，标准浏览器会抛出 `NotFoundError` 异常；而 Sciter **不会报错**，而是静默退化为 `parent.appendChild(newNode)`，将新节点直接追加到父容器末尾，导致节点顺序颠倒。

#### 正确写法
- 调用 `insertBefore` 前，务必确保第二个参数 `refNode.parentElement === parent`。

---

### 14. CSS 数学函数：支持 `calc()`，但不支持 `clamp()` / `min()` / `max()`

#### 实测现象
- `width: calc(200px - 40px)` 在 Sciter 中**正常生效**（实测解析宽度为 `160px`）。
- 但 **`clamp()`、`min()`、`max()` 完全不支持**，设置 `width: clamp(100px, 50%, 180px)`、`width: min(150px, 300px)` 或 `width: max(120px, 80px)` 会被 CSS 解析器直接丢弃，导致元素宽度退化为内部文本最小宽度。

#### 正确写法
- 避免使用 `clamp()`、`min()`、`max()`，改用 `width: *`（弹性宽度）配合 `min-width` 与 `max-width` 属性组合实现区间约束。

---

### 15. 文本节点划选复制：CSS `user-select: text` 无效，需使用 `selectable`

#### 实测现象
- 普通 `div` / `span` 仅设置 CSS `user-select: text` 无法激活 Sciter 的文本选区引擎（`getComputedStyle(el).behavior` 仍为 `undefined`），鼠标无法框选文字或按 `Ctrl+C` 复制。

#### 正确写法
- 在需要支持鼠标划选和复制的日志框、长文本标签上直接添加 HTML 原生属性 `selectable`（或在 CSS 中声明 `behavior: selectable;`）：
  ```html
  <div class="log-view" selectable>这段日志文本可被鼠标框选并 Ctrl+C 复制</div>
  ```

---

### 16. 容器内水平居中：`justify-content: center` 无效，需用弹簧边距 `*` 或 `content-horizontal-align`

#### 实测现象
- 在 `flow: horizontal` 或 `flow: vertical` 容器中，使用标准 Flex 的 `justify-content: center` 无法使子元素或按钮组水平居中，按钮仍紧贴左侧排列。

#### 正确写法
- **方式 A**：在子容器（如按钮组 `.btn-group`）上设置左右弹簧外边距 `margin: 0 *;`（即 `margin-left: *; margin-right: *;`）。
- **方式 B**：在 `flow: horizontal` 容器上声明 `content-horizontal-align: center;`。
  ```css
  .btn-group {
      flow: horizontal;
      border-spacing: 8px;
      margin: 0 *; /* 左右弹簧边距自动平分剩余空间实现水平居中 */
  }
  ```

---

### 17. `selectable` 文本右键菜单坐标：`contextmenu` 坐标归零且 `Window.this.cursorPos` 不存在

#### 实测现象
- 在带有 `selectable` 属性的文本区域上点击鼠标右键触发 `contextmenu` 事件时：
  - `e.clientX`、`e.clientY`、`e.windowX`、`e.windowY`、`e.x`、`e.y` **全部返回 `0`**（`e.screenX/screenY` 则返回窗口左上角原点的屏幕坐标）；
  - `Window.this.cursorPos()` 在当前 Sciter 引擎中为 **`undefined`（该 API 不存在）**，切勿调用！
- 但实测在右键按下阶段的 **`mousedown`（`e.button === 2`）** 事件中，`e.clientX / e.clientY` 与 `e.windowX / e.windowY` **均能返回完全准确的鼠标客户区坐标**（如 `(144, 184)`）。

#### 正确写法
- 在 `mousedown`（判断 `e.button === 2`）阶段记录当前鼠标坐标，供紧随其后的 `contextmenu` 事件读取定位：
  ```js
  var lastRightClick = { x: 0, y: 0 };
  selectableEl.on("mousedown", function(e) {
      if (e.button === 2) {
          lastRightClick.x = e.clientX;
          lastRightClick.y = e.clientY;
      }
  });
  selectableEl.on("contextmenu", function(e) {
      e.preventDefault();
      var x = e.clientX || lastRightClick.x;
      var y = e.clientY || lastRightClick.y;
      // 使用 (x, y) 弹出自定义菜单
  });
  ```

---

### 18. 自适应最大宽度居中陷阱：`width: *` 与 `margin: 0 *` 同时设置会被压缩为 `1/3` 宽度

#### 实测现象
- 在实现类似现代网页 `width: 100%; max-width: 680px; margin: 0 auto;` 的自适应最大宽度居中版心（如 AI 聊天对话消息流、底部居中输入框卡片）时，若在 `flow: vertical` 父容器内的子容器上同时声明：
  ```css
  /* 错误写法：会被挤压成 1/3 宽度的窄条 */
  .msg-block {
      width: *;
      max-width: 680px;
      margin: 0 *;
  }
  ```
- **实测截图表现**：该容器并不会撑满 `680px`，而是**被挤压成仅占父容器 `1/3`（`33.3%`）宽度的窄条**，内部工具栏元素因宽度不足发生严重换行甚至溢出边框。
- **原因**：在 Sciter 的弹性计算中，`width: *` 等价于 `width: 1*`，`margin: 0 *` 等价于 `margin-left: 1*; margin-right: 1*;`。三者在同一水平轴上作为三个同权重的 `1*` 弹簧平分父容器总宽（`1* : 1* : 1*`），导致内容区永远只能分到 `1/3` 的宽度，`max-width` 根本无从发挥作用。

#### 正确写法
- 由外层 `flow: vertical` 父容器统一声明 **`content-horizontal-align: center;`** 负责水平居中，子容器仅声明 `width: *; max-width: 680px;`（严禁再加 `margin: 0 *`）：
  ```css
  .chat-scroll {
      width: *;
      height: 1*;
      flow: vertical;
      content-horizontal-align: center; /* 由父容器控制子块水平居中 */
  }
  .msg-block {
      width: *;
      max-width: 680px; /* 窗口窄时自动撑满，窗口宽于 680px 时封顶并居中 */
  }
  ```

---

### 19. 横向弹性行内单行省略号消失：`flow: horizontal` 子项写 `overflow: hidden` 导致文字高度塌陷为 `0`

#### 实测现象
- 在横向列表项（如侧边栏会话列表 `.chat-item`，设置了 `height: 30px; flow: horizontal; content-vertical-align: middle;`）内，若对单行省略文本子元素照搬网页标准写法：
  ```css
  /* 错误写法：在 flow: horizontal 内未设固定高度时，文字高度直接塌陷为 0 完全消失 */
  .chat-title-text {
      display: block;
      width: 1*;
      white-space: nowrap;
      overflow: hidden;
      text-overflow: ellipsis;
  }
  ```
- **实测截图表现**：列表项内所有标题文字**彻底消失为空白**（仅剩左侧固定宽度的图标或圆点）。
- **原因**：与第 9 条（弹性卡片高度塌陷）同源——在 `flow: horizontal` 布局下，任何未显式声明固定 `height` 的子元素一旦设置 `overflow: hidden`（包含了 `overflow-y: hidden`），Sciter 会在行高测量阶段将其高度坍缩为 `0px`。

#### 正确写法
- 将单行省略文本的 `overflow: hidden` 替换为仅裁剪水平方向的 **`overflow-x: hidden`**（或者为其显式指定 `height: 100%; line-height: 30px;`）：
  ```css
  .chat-title-text {
      display: block;
      width: 1*;
      min-width: 0;
      white-space: nowrap;
      overflow-x: hidden; /* 仅裁剪水平溢出，保留正常的单行文字高度 */
      text-overflow: ellipsis;
  }
  ```

---

### 20. 粗体下 Unicode 几何符号变缺字方框 `▯` 与 Emoji 单色退化

#### 实测现象
1. **粗体（`font-weight: 600 / bold`）下几何字符缺字**：
   - 在 `"Microsoft YaHei", "Segoe UI", sans-serif` 字体栈且开启 `font-weight: 600` 的标题栏（如 `Pinned ▾`、`Chats ▾`）中，Unicode 小三角符号 `▾`（`U+25BE`）实测会直接渲染为**缺字方框 `▯`**。
2. **Unicode Emoji 退化为早期粗糙单色线条**：
   - 直接在 HTML 中书写 `🗂`、`❐`、`🤖`、`🎤` 等 Unicode Emoji 时，Sciter 不会渲染现代彩色或细腻线性图标，而是回退到粗糙的黑白旧版符号字形。

#### 正确写法
- 若使用字符绘制折叠小箭头（如 `▼`），需用独立 `<span>` 包裹并显式重置 **`font-weight: normal;`**；
- 导航栏、工具栏与按钮图标应统一使用**内联 `<svg>`**（配合 `stroke` / `fill` 控制颜色与线宽）以保证跨系统清晰度。

---

### 21. 中英文混排行内胶囊标签（`inline-block`）基线偏下坠出

#### 实测现象
- 在中文段落或列表项末尾内嵌来源引用胶囊（如 `<span class="cite-pill">daily</span>`，设置了 `display: inline-block; border: 1px solid ...; border-radius: 8px;`）时，若不指定 `vertical-align`，Sciter 默认按 `baseline` 对齐会使带边框的 `inline-block` 盒子在中文字体行高下**明显向下坠出文字中轴线**。

#### 正确写法
- 为段落内嵌的 `inline-block` 胶囊或徽章显式添加 **`vertical-align: middle;`**，即可与同行中文字形视觉居中对齐：
  ```css
  .cite-pill {
      display: inline-block;
      vertical-align: middle; /* 防止在中文字体行内向下坠出 */
      padding: 0 7px;
      font-size: 11px;
      line-height: 16px;
      border-radius: 8px;
  }
  ```

---

### 22. 鼠标按键编码差异：左键 `e.button` 为 `1`（非标准 `0`）与窄轨拖拽捕获

#### 实测现象
1. **标准浏览器习惯 `if (e.button !== 0) return;` 在 Sciter 中导致左键交互完全失效**：
   - 在标准 Web DOM 中，鼠标左键 `e.button === 0`；但在 Sciter 5.0.3.15（对应 `sciter-x-behavior.h` 中 `MOUSE_BUTTONS` 枚举 `MAIN_MOUSE_BUTTON = 1`、`PROP_MOUSE_BUTTON = 2`）中，**鼠标左键触发 `mousedown`/`mouseup` 时 `e.button` 的值为 `1`**，右键为 `2`。
   - 照搬 Web 写法判断 `e.button !== 0` 时，自定义滚动条拖拽、虚拟列表行/单元格点击选中等逻辑会全部直接 `return` 而静默失效（但滚轮 `wheel` 仍可正常触发）。
2. **自定义窄轨滑块/滚动条拖拽易脱手**：
   - 仅在窄轨道元素（如 11px 宽的自定义虚拟滚动条）上监听 `mousemove` / `mouseup` 时，鼠标高速拖动移出轨道范围后易丢失释放事件。

#### 正确写法
- 判断鼠标左键应使用 `e.button === 1`（如需同时兼容常规浏览器预览，可封装辅助判断 `e.button === 1 || e.button === 0`）；
- 自定义滚动条/拖拽手柄在 `mousedown` 时调用 `trackEl.state.capture("strict")`（松开时 `trackEl.state.capture(false)`），并配合 `document` 级 `mousemove` / `mouseup` 作为兜底：
  ```js
  function isPrimaryBtn(e) {
      return e.button === 1 || e.button === 0; // Sciter 主键为 1，标准浏览器为 0
  }

  trackEl.addEventListener("mousedown", function (e) {
      if (!isPrimaryBtn(e)) return;
      dragging = true;
      if (trackEl.state && typeof trackEl.state.capture === "function") {
          trackEl.state.capture("strict");
      }
      e.preventDefault();
  });
  ```

---

### 23. JS/CSS 缺失特性：`performance` 未定义、`::placeholder` 不被识别及 `:empty` 误命中 `<input>`

#### 实测现象
1. **`window.performance` 不存在**：
   - Sciter QuickJS 未内置 Web Performance API。直接调用 `performance.now()` 会抛出 `ReferenceError: 'performance' is not defined`，导致后续脚本（如虚拟表格渲染、FPS 统计）直接中断。
2. **CSS `::placeholder` 伪元素不被识别**：
   - 编写 `#searchInput::placeholder { color: ...; }` 时，调试输出会报错 `unrecognized css selector`，该条 CSS 规则被引擎直接丢弃。
3. **CSS `:empty` 会无条件命中 `<input>`**：
   - 若试图用 `input:empty { color: ...; }` 模拟占位文字样式，由于 `<input>` 本身是空元素（无任何子 DOM 节点），Sciter 会**无论输入框内是否有输入文本都始终匹配 `:empty`**，导致实际输入的文字颜色也被覆写。

#### 正确写法
1. 性能计时与帧率采样统一使用 `Date.now()` 替代 `performance.now()`。
2. 输入框占位提示直接使用 HTML `placeholder="..."` 属性由引擎原生渲染，**不要**在 CSS 中写 `::placeholder` 或用 `:empty` 模拟占位符颜色。

---

## 附录零（AI 模型必看）：强制避坑与窗口架构规范

> **AI 模型必读声明**：生成、移植或重构任何基于 SciterUI（Sciter 5.x + BEMod `SciterUI.cpp`）的页面时，**必须优先严格遵守本节全部规范**。以下每条均经过真实 `BEWindow` + Win32 `WM_MOUSEMOVE` / `WM_SETCURSOR` / `SW_MAXIMIZE` 自动化压测与 60fps 录屏验证，违反其中任意一条都可能直接造成隐藏控件幽灵手型/吞点击、最大化白框闪烁、尺寸错位或边缘拉丝拖影。

### 必看 1：多页切换隐藏规范（淘汰“四合一”，强制 `display: none` + `offsetHeight` / `flow: stack`）

1. **严禁使用已淘汰的隐藏方案**：
   - **严禁**仅用 `visibility: hidden`、`visibility: collapse` 或旧版“四合一（`position: relative; visibility: hidden; height: 0; overflow: hidden;`）”隐藏多页签/多面板大页面。
   - **实测依据**：把多个大页面长期留在布局树中，`WM_SIZE`（最大化/还原）耗时会直接翻倍以上（`25ms -> 56ms+`）；且“四合一”与 `visibility: collapse` **对嵌套在子级 `position: relative` 内的 `position: absolute` 控件（如 `.gui-switch input`）依然完全无效，照样泄漏手型光标并吞掉点击**。
2. **强制切换规范（双保险）**：
   - 所有非激活页面/Tab 分区**一律使用 `display: none` / `display: block`**（带滑出过渡的侧滑抽屉同理：收起动画结束后切回 `display: none` 并读 `offsetHeight`，见[附录一 #9](#9-侧滑抽屉面板metro-flyout)）。
   - 在通过 JS 把**曾经显示过**的容器 `sec` 切换为 `display: none` 时，**必须紧接着读取一次被隐藏容器自身的 `sec.offsetHeight`（或 `sec.getBoundingClientRect()`）**（注意：读取 `document.body.offsetHeight` 无效，必须读 `sec` 自身！），强制 Sciter 同步销毁内部所有 `position: absolute` 节点的 Hit-Test 包围盒：
     ```js
     function hideSection(sec) {
         sec.style.display = "none";
         var _flushHitTest = sec.offsetHeight; // 必须读取被隐藏容器自身，否则绝对定位子元素会残留手型光标/吞点击
     }
     ```
   - **组件编写硬性要求**：可切换页面内的交互组件（开关、滑块、单选框、环形进度等）**应优先使用 `flow` 与 Sciter 原生 `flow: stack` 实现，严禁在页面内部滥用 `position: absolute`**（尤其是 `opacity: 0; position: absolute; cursor: pointer;` 覆盖层）；页面分区内部**禁止使用 `position: fixed`**（`fixed` 挂在视口上，即便父容器 `offsetHeight` 也无法清除）。

---

### 必看 2：`window-frame="extended"`（DWM 阴影模式）外壳、最大化防闪烁与边框规范

1. **根壳层必需样式**：
   - `<html window-frame="extended">` 下，`body` 必须明确声明：`margin: 0; flow: vertical; width: *; height: *; overflow: hidden;`（确保内部 `height: *` 主体区域正确伸缩）。
   - **严禁给 `body` 设置非零 `margin`**（例如 `margin: 1px`）：`SciterUI.cpp` 会读取 `body` 的 `margin-left` 判断纯自绘阴影边距 `_shadowMargin`，`extended` 模式下误设 `margin` 会破坏原生阴影与布局逻辑。
   - `html` 根元素的 `background` 应与默认窗口底色保持一致，避免极端尺寸变化瞬间透出异常底色。
2. **防最大化/还原白框闪烁、残帧错位禁令**：
   - **严禁**对根级主框架元素（`html`、`body`、`#titlebar`、侧边栏、主视口容器）设置 `transition`。
   - **严禁**让大量页面容器在 `WM_SIZE`（最大化/还原）期间留在布局树中参与全量重排（未激活页必须 `display: none`），否则 `WM_SIZE` 阻塞绘制时会引发 DWM 白色过渡框闪烁以及还原时出现裁剪错位残帧。
3. **四周 1px 主题色实线边框规范（如用户不要求做它则无需理会该方案）**：
   
   - **前提**：只有先消除 `WM_SIZE` 期间的全树重排阻塞（即使用 `SciterUI.cpp` 方案 A、非激活页 `display: none` 及 `[role="window-maximize"][window-maximized]` 局部选择器），再直接在 `body` 最外圈写 `padding: 0; border: 1px solid ...; html[window-active] body { border-color: var(--accent-color); }`，才既能贴最外边缘画实线、又在冷启动最大化时不触发 DWM/D2D 蓝色边缘拉丝拖影；
   - 如果页面在 `WM_SIZE` 期间仍存在明显排版阻塞，DWM 会对旧表面最外圈像素做 clamp-to-edge 拉伸（此时才应避免在最外圈放置彩色边框）。
4. **DWM 阴影模式外围拉伸热区**：
   
   - 窗口类重写 `事件_窗口外围被拉伸` 时，`extended` 模式不存在 `transparent` 的外围 `10px` 透明阴影区，顶部热区（如 `topMargin = dpi(4)`）与右侧热区（如 `rightMargin = dpi(7)`）必须收窄，严禁侵入标题栏右上角控制按钮或右侧滚动条。
5. **最大化/还原图标切换写在 CSS（禁 JS `window.resize`、优先用局部选择器）**：
   - **标准 CSS 写法**（由宿主 `SciterUI.cpp` 在 `WM_SIZE` 同步维护按钮自身属性，并在首帧 `WM_PAINT` 后延后同步 `html[window-maximized]`）：
     ```css
     [role="window-maximize"][window-maximized] .icon-maximize { display: none; }
     [role="window-maximize"][window-maximized] .icon-restore  { display: block; }
     ```
   - 尽量使用局部选择器 `[role="window-maximize"][window-maximized]` 而非全树匹配的 `html[window-maximized] .xxx`，零 JS 监听即可零阻塞切换；同时注意 `window.addEventListener("resize")` 在 Sciter 5 中窗口最大化/还原时**不会触发**，如确需在 JS 中响应状态变化必须用 `Window.this.on("statechange", ...)`。

---

### 必看 3：AI 编码自检红线清单（高频易错特性速查）

1. **排版**：一律用 `flow: horizontal / vertical / horizontal-flow / stack` + `width: *` + `border-spacing`；**禁止** `display: flex`、`display: grid`、`100vw/100vh`、`clamp()/min()/max()`。
2. **三等分塌陷禁区**：**严禁**在同一元素上同时写 `width: *` 与 `margin: 0 *`（会缩为父宽 `1/3`）；居中应给父容器加 `content-horizontal-align: center;`，子容器写 `width: *; max-width: ...;`。
3. **`flow: horizontal` 高度塌陷禁区**：无固定 `height` 的横向弹性卡片及单行省略文本，**严禁**裸写 `overflow: hidden`（须改用 `overflow-x: hidden`）。
4. **原生表单与 `<label>` 禁区**：**严禁**对 `<input>`、`<select>` 加 `flow: horizontal`；无固定 `height` 时慎给 `<input>` 加 `box-sizing: border-box`；包裹 `display: none` `<input>` 的 `<label>` **严禁加 `behavior: clickable`**（会覆盖原生点击转发导致开关/复选框彻底切不动）。
5. **进度条与滑块**：空子填充 `div` 必须用 `height: *`（禁 `height: 100%`、禁单子节点用 `65%%`）；原生滑块用 `input[type="hslider"]` 并留半个滑块宽度的左右 `margin`；自绘滑块禁止依赖带百分比减乘的复杂 `calc((100% - 16px) * N)`（Sciter 5 会失效），统一用三段 `flow: horizontal` 弹性比例 `[fill N*][thumb][rest (100-N)*]`，不穿模且无 `position: absolute`。
6. **过滤与透明度陷阱**：**严禁**把 `filter: brightness()` 用于 `:hover` 提亮（Sciter 中为加性白偏移，极易变纯白块）；**严禁**使用 `pointer-events: none` 企图鼠标穿透；`<popup>` 必须放在触发 `<button>` 外部平级定义。
7. **CSS/JS 引擎差异**：`::placeholder` 不被支持；`:empty` 会始终命中 `<input>`；`user-select: text` 无效需用 `selectable`；SVG **严禁**动态改根 `viewBox` 及在带 `opacity` 的 `<g>` 内对后代做 `transform`；左键 `e.button === 1`（非 `0`）；无 `window.performance`（用 `Date.now()`）；无 `Window.this.cursorPos()`；`window.resize` 在最大化/还原时不触发。

---

## 附录一：标准可复用自绘组件实现（实测精简版）

> 以下组件提炼自 `$(BEInstall)\BEModExamples\SciterUI\MahApps.Metro\@可复用组件拆分\Debug`，并已在 `测试demo.exe` 中逐个渲染截图验证。代码已剥离冗余主题变量，仅保留核心结构与避坑要点。

---

### 1. 选择框与单选框（`.gui-check`）：圆角锯齿成因与 `box-shadow` 微羽化抗锯齿方案

#### 实测截图现象与锯齿成因
1. **为什么常规圆角方案在 Sciter 中有明显锯齿**：
   - 在 `16×16px` 小尺寸控件上，若对选择框使用 `border-radius: 4px` 或 `2px` 粗边框，圆角拐点处会出现明显的**缺角阶梯感**；
   - 对单选框仅设置 `border-radius: 50%; border: 1px solid ...`（或直接使用原生 `<input type="radio">`）时，圆环的上下左右四个切线过渡处会出现**肉眼可见的像素阶梯毛刺（锯齿）**，在浅色背景下尤为刺眼。
2. **抗锯齿核心方案（经截图放大比对验证）**：
   - **选择框（`.gui-check-box`）**：放弃大圆角，改用 **`border-radius: 1px; border: 1px solid ...`** 使四边贴合整数像素网格；内部对勾 `.gui-check-mark` 使用 **`width: 6px; height: 10px; border-right: 1.5px solid #fff; border-bottom: 1.5px solid #fff; transform: rotate(45deg); margin-top: -2px;`**。**注意**：`.gui-check-box` 与 `.gui-check-mark` 必须显式声明 `box-sizing: border-box;`（防止页面未声明全局 `* { box-sizing: border-box }` 时尺寸与旋转中心偏移），且不要将对勾改成 `4×8px` 或 `1.6px` 等非标准小数边框，否则在 Sciter 中不渲染对勾。
   - **单选框（`.gui-radio-box`）**：在 `border-radius: 50%; border-width: 1px; background-color: transparent;` 基础上，叠加 **`box-shadow: 0 0 1px ...`（选中态深色 `0 0 1.1px`、浅色 `0 0 1.2px`）微模糊外发光**。该 `1px~1.2px` 的同色系半透明微阴影在圆环外缘充当**亚像素羽化抗锯齿层（AA Feathering）**，实测可彻底消除圆环边缘的像素阶梯毛刺。

#### 精简实现代码
```html
<label class="gui-check">
    <input type="checkbox" checked />
    <span class="gui-check-box"><span class="gui-check-mark"></span></span>
    <span>记住密码</span>
</label>

<label class="gui-check">
    <input type="radio" name="mode" checked />
    <span class="gui-radio-box"><span class="gui-radio-dot"></span></span>
    <span>标准模式</span>
</label>
```
```css
.gui-check {
    flow: horizontal;
    content-vertical-align: middle;
    border-spacing: 6px;
    white-space: nowrap;
    cursor: default;
}
.gui-check input[type="checkbox"],
.gui-check input[type="radio"] {
    display: none;
}
.gui-check-box,
.gui-radio-box {
    box-sizing: border-box;
    display: block;
    width: 16px;
    height: 16px;
    flow: stack;
    content-horizontal-align: center;
    content-vertical-align: middle;
    border: 1px solid rgba(255, 255, 255, 0.25);
    background-color: rgba(255, 255, 255, 0.05);
    transition: border-color 0.15s ease, background-color 0.15s ease, box-shadow 0.15s ease;
}
/* 选择框：1px 微圆角贴合像素网格，避免 4px 圆角缺角锯齿 */
.gui-check-box { border-radius: 1px; }

/* 单选框：50% 圆角配合 1px 微阴影羽化，消除圆环像素阶梯锯齿 */
.gui-radio-box {
    border-radius: 50%;
    background-color: transparent;
    box-shadow: 0 0 1px rgba(255, 255, 255, 0.15);
}
.gui-check-mark {
    box-sizing: border-box;
    display: none;
    width: 6px;
    height: 10px;
    margin-top: -2px;
    border-right: 1.5px solid #ffffff;
    border-bottom: 1.5px solid #ffffff;
    transform: rotate(45deg);
}
.gui-radio-dot {
    visibility: hidden;
    opacity: 0;
    width: 8px;
    height: 8px;
    border-radius: 50%;
    background-color: #0078d7;
    transform: scale(0.5);
    transition: opacity 0.15s ease, transform 0.15s ease;
}
/* 勾选/选中态 */
.gui-check input[type="checkbox"]:checked + .gui-check-box {
    background-color: #0078d7;
    border-color: #0078d7;
}
.gui-check input[type="checkbox"]:checked + .gui-check-box .gui-check-mark {
    display: block;
}
.gui-check input[type="radio"]:checked + .gui-radio-box {
    border-color: #1c8ce3;
    box-shadow: 0 0 1.1px #1c8ce3; /* 深色选中态 1.1px 抗锯齿羽化（浅色背景可设为 1.2px） */
}
.gui-check input[type="radio"]:checked + .gui-radio-box .gui-radio-dot {
    visibility: visible;
    opacity: 1;
    transform: scale(1);
}
/* 悬停外发光 */
.gui-check:hover .gui-check-box,
.gui-check:hover .gui-radio-box {
    border-color: #1c8ce3;
    box-shadow: 0 0 0 2.6px rgba(0, 120, 215, 0.35);
}
/* 浅色背景适配 */
body.theme-light .gui-check-box,
body.theme-light .gui-radio-box {
    background-color: #ffffff;
    border-color: rgba(0, 0, 0, 0.35);
    box-shadow: 0 0 1px rgba(0, 0, 0, 0.15); /* 浅色底黑边微羽化 */
}
```

---

### 2. 开关按钮与组合按钮组（`.gui-switch` & `.metro-btn-group`）

#### 实测要点
- **开关按钮（`.gui-switch`）**：与 `.gui-check` 同理，外层 `<label>` 直接用原生标签行为配合 `flow: stack;`（**切勿给 `<label>` 添加 `behavior: clickable;`**，否则会覆盖 `<label>` 原生转发给隐藏 `<input>` 的切换行为），并使用 `display: none` 隐藏 `<input type="checkbox">`（**切勿再使用 `opacity: 0; position: absolute;`**，否则当所在页面被隐藏时极易在新页面中残留手型光标并吞点击）；轨道 `.gui-switch-track` 采用正常块级排版，内部滑块圆球 `.gui-switch-knob`（`16×16px`）通过 `:checked + .gui-switch-track .gui-switch-knob { transform: translate(18px, 0); }` 实现平滑拨动。
- **组合按钮组（`.metro-btn-group`）**：使用 `flow: horizontal; border-spacing: 0;`，相邻按钮设 `border-right: none;` 并在 `:last-child` 恢复右边框，避免中间边框叠成 `2px` 粗线。
- **同行排版注意**：包裹开关与按钮组的水平行容器（`flow: horizontal`）必须声明 `width: *;`；HTML 文本中若含 `&` 符号且紧跟中文（如 `开关&按钮`），必须转义为 `&amp;`，否则 Sciter 解析器会将其误判为未闭合实体并吞掉后续闭合标签。

#### 精简实现代码
```html
<label class="gui-switch">
    <input type="checkbox" checked />
    <span class="gui-switch-track"><span class="gui-switch-knob"></span></span>
</label>

<div class="metro-btn-group" id="viewGroup">
    <button class="metro-btn selected">日视图</button>
    <button class="metro-btn">周视图</button>
    <button class="metro-btn">月视图</button>
</div>
```
```css
/* 开关按钮（去 position: absolute 与 behavior: clickable，保留 <label> 原生勾选切换且杜绝残留手型） */
.gui-switch {
    width: 42px; height: 24px;
    flow: stack; cursor: pointer;
}
.gui-switch input {
    display: none;
}
.gui-switch-track {
    display: block;
    width: 42px; height: 24px; padding: 3px;
    background: rgba(255, 255, 255, 0.12);
    border: 1px solid rgba(255, 255, 255, 0.09);
    border-radius: 12px;
    transition: background 0.18s ease, border-color 0.18s ease, box-shadow 0.12s ease;
}
.gui-switch-knob {
    display: block; width: 16px; height: 16px; border-radius: 8px;
    background: #ffffff; box-shadow: 0 1px 3px rgba(0, 0, 0, 0.35);
    transform: translate(0, 0); transition: transform 0.18s ease;
}
.gui-switch input:checked + .gui-switch-track {
    background: #0078d7; border-color: #0078d7;
}
.gui-switch input:checked + .gui-switch-track .gui-switch-knob {
    transform: translate(18px, 0);
}

/* 组合按钮组 */
.metro-btn-group {
    flow: horizontal; border-spacing: 0;
}
.metro-btn-group > .metro-btn {
    behavior: clickable;
    width: 80px; height: 28px; padding: 0;
    flow: vertical; content-vertical-align: middle; content-horizontal-align: center;
    background: #2d2d30; color: #ffffff;
    border: 1px solid rgba(255, 255, 255, 0.12);
    border-right: none; border-radius: 0;
}
.metro-btn-group > .metro-btn:last-child {
    border-right: 1px solid rgba(255, 255, 255, 0.12);
}
.metro-btn-group > .metro-btn.selected {
    background: #005a9e; border-color: #005a9e;
}
```

---

### 3. 编辑框防失焦右键菜单（`#textContextMenu`）

#### 实测截图现象与设计原因
1. **自定义 `<popup>` 右键菜单的三大焦点陷阱与应对**：
   - 当右键点击输入框弹出 `<popup id="textContextMenu">` 时，`<popup>` 会夺走输入框焦点，引发：① 焦点发光边框消失；② 空输入框在失焦瞬间重新绘制出 `placeholder` 占位文字；③ 原有文本选区丢失。
   - **解决方案**：在右键弹出前，给输入框打上 `[text-menu-open]` 属性维持高亮边框、缓存 `selectionStart / selectionEnd` 选区、临时保存并移除空输入框的 `placeholder` 属性；点击菜单项时先调 `target.focus()` + `target.selectRange(start, end)` 恢复选区，再执行 `target.execCommand("edit:cut" | "edit:copy" | "edit:paste" | "edit:undo" | "edit:delete-next" | "edit:selectall")`。

#### 精简实现代码
```html
<input type="text" class="metro-input" placeholder="请输入内容..." />

<popup id="textContextMenu" class="metro-context-menu">
    <div class="context-command-item" data-cmd="undo"><span>撤销</span><span class="context-shortcut">Ctrl+Z</span></div>
    <div class="context-menu-separator"></div>
    <div class="context-command-item" data-cmd="cut"><span>剪切</span><span class="context-shortcut">Ctrl+X</span></div>
    <div class="context-command-item" data-cmd="copy"><span>复制</span><span class="context-shortcut">Ctrl+C</span></div>
    <div class="context-command-item" data-cmd="paste"><span>粘贴</span><span class="context-shortcut">Ctrl+V</span></div>
    <div class="context-command-item" data-cmd="delete"><span>删除</span><span class="context-shortcut">Del</span></div>
    <div class="context-menu-separator"></div>
    <div class="context-command-item" data-cmd="select-all"><span>全选</span><span class="context-shortcut">Ctrl+A</span></div>
</popup>
```
```css
.metro-input {
    box-sizing: border-box;
    width: 1*; min-width: 0; height: 32px;
    content-vertical-align: middle;
    padding: 0 10px;
    color: #ffffff; background: #1e1e1e;
    border: 1px solid #555555; outline: none;
    caret-color: #ffffff;
    text-selection-background-color: #0078d7;
    transition: background-color 0.15s ease, border-color 0.15s ease, box-shadow 0.15s ease, color 0.15s ease;
}
.metro-input:hover {
    border-color: #1c8ce3; box-shadow: 0 0 0 3px rgba(0, 120, 215, 0.35);
}
.metro-input:focus,
.metro-input[text-menu-open] {
    border-color: #0078d7; box-shadow: 0 0 0 3px rgba(0, 120, 215, 0.35);
}
```

---

### 4. 自绘下拉框与可编辑组合下拉框（`.metro-select` & `.metro-combobox`）

#### 实测要点
1. **弹出定位与宽度同步**：调用 `selectEl.popupAnchor(popupEl, 2)` 在控件正下方弹出 `<popup class="metro-select-popup">`，并在弹出前执行 `popupEl.style.set({ width: selectEl.offsetWidth + "px" })` 使下拉面板与触发框等宽。
2. **收起防抖（`150ms` 冷却）**：当 `<popup>` 处于展开状态时，用户再次点击触发框会导致 `<popup>` 先触发 `popupdismissed` 收起、紧接着触发框收到 `mousedown` 又将其重新弹出。需在 `popupdismissed` 时记录 `dismissedTime = Date.now()`，并在 `mousedown` 中判断 `Date.now() - dismissedTime < 150` 时直接返回。
3. **可编辑组合框（`.metro-combobox`）**：左侧为无边框透明 `<input class="combo-input">`（`width: 1*; border: none; padding: 0;`），右侧仅点击 `.select-arrow` 箭头区域时展开 `<popup>`，选择列表项后回填 `inputEl.value`。

#### 精简实现代码
```html
<!-- 只读自绘下拉框 -->
<div class="metro-select" id="themeSelect">
    <span class="caption">Visual Studio Dark</span>
    <span class="select-arrow">▼</span>
    <popup class="metro-select-popup">
        <div class="option-item hot" data-value="dark">Visual Studio Dark</div>
        <div class="option-item" data-value="light">MahApps Light</div>
    </popup>
</div>

<!-- 可编辑组合下拉框 -->
<div class="metro-combobox" id="editableCombo">
    <input type="text" class="combo-input" placeholder="可输入或下拉选择..." />
    <span class="select-arrow">▼</span>
    <popup class="metro-select-popup">
        <div class="option-item">预设地址 192.168.1.1</div>
        <div class="option-item">预设地址 127.0.0.1</div>
    </popup>
</div>
```
```css
.metro-select, .metro-combobox {
    box-sizing: border-box; behavior: none;
    width: 1*; min-width: 0; height: 32px;
    flow: horizontal; content-vertical-align: middle;
    padding: 0 10px; background: #252526; color: #ffffff;
    border: 1px solid #555555; cursor: default;
}
.metro-select.open, .metro-combobox.open, .metro-combobox:focus {
    border-color: #0078d7; box-shadow: 0 0 0 3px rgba(0, 120, 215, 0.35);
}
.metro-select .caption {
    display: block; width: 1*; min-width: 0; height: 100%;
    line-height: 32px; overflow: hidden; text-overflow: ellipsis; white-space: nowrap;
}
.metro-combobox .combo-input {
    display: block; width: 1*; min-width: 0; height: 100%;
    content-vertical-align: middle;
    border: none !important; outline: none !important;
    background: transparent !important; color: #ffffff; padding: 0 !important;
}
.select-arrow {
    width: 12px; min-width: 12px; margin-left: 8px;
    color: #888888; font-size: 10px; content-horizontal-align: center;
}
popup.metro-select-popup {
    box-sizing: border-box; max-height: 220px; overflow-y: auto;
    padding: 4px; flow: vertical;
    background: #252526; border: 1px solid #0078d7;
    box-shadow: 0 8px 24px rgba(0, 0, 0, 0.4);
}
popup.metro-select-popup .option-item {
    min-height: 30px; padding: 0 10px;
    flow: horizontal; content-vertical-align: middle;
    color: #dddddd; white-space: nowrap; cursor: default;
}
popup.metro-select-popup .option-item.hot,
popup.metro-select-popup .option-item:hover {
    background: #0078d7; color: #ffffff;
}
```
```js
function bindMetroSelect(selectEl) {
    var captionEl = selectEl.querySelector(".caption");
    var popupEl = selectEl.querySelector("popup");
    var isOpen = false, dismissedTime = 0;

    selectEl.addEventListener("mousedown", function (e) {
        if (e.target.closest("popup")) return;
        if (isOpen) { popupEl.state.popup = false; return; }
        if (Date.now() - dismissedTime < 150) return;
        popupEl.style.set({ width: selectEl.offsetWidth + "px" });
        selectEl.classList.add("open");
        selectEl.popupAnchor(popupEl, 2);
        isOpen = true;
    });
    selectEl.addEventListener("popupdismissed", function () {
        isOpen = false;
        dismissedTime = Date.now();
        selectEl.classList.remove("open");
    });
    popupEl.addEventListener("mouseup", function (e) {
        var item = e.target.closest(".option-item");
        if (!item) return;
        popupEl.querySelectorAll(".option-item").forEach(function (el) { el.classList.remove("hot"); });
        item.classList.add("hot");
        captionEl.innerText = item.innerText;
        popupEl.state.popup = false;
    });
}
```

---

### 5. 自绘 DOM 滑块条（`.custom-slider`）

#### 实测要点
- 相比原生 `<input type="hslider">`（已填充轨迹染色受限），纯 DOM 自绘滑块推荐使用 **`flow: stack` 底层轨道 + 上层 `flow: horizontal` 三段弹性占位（`[fill N*][thumb 16px][rest (100-N)*]`）**：
  - 底层 `.custom-slider-track`（`height: 8px;`）绘制灰底槽；
  - 上层 `.custom-slider-row`（`flow: horizontal; content-vertical-align: middle;`）按 `value : (100 - value)` 把除 `16px` 圆钮外的剩余宽度直接分配给 `.custom-slider-fill`（`N*`）和 `.custom-slider-rest`（`(100-N)*`）；
  - **为什么优于旧版 `position: absolute; left: xx%; margin-left: -8px;` 与 `calc((100% - 16px) * ratio)`**：
    1. 旧版 `position: absolute; left: xx%; margin-left: -8px;` 在多页 `display: none` 切换环境下如果不读 `offsetHeight` 容易穿透拦截其它页控件，且在 `0%`/`100%` 会向左右穿出轨道各 `8px`；
    2. Sciter 5 对复杂百分比表达式 `calc((100% - 16px) * ratio)` 支持失效（圆钮会卡死在 `0`）；
    3. 三段 `N*` 弹性占位方案 **0 `position: absolute`、0 `calc()`、`0~100` 严丝合缝贴齐轨道两端不穿模**。
  - 拖拽时调用 **`slider.state.capture(true)`** 锁定全局鼠标事件（松开时 `slider.state.capture(false)`），鼠标按圆心扣减半宽映射 `Math.max(1, rect.width - 16)`。

#### 精简实现代码
```html
<div class="custom-slider" id="mySlider" data-value="65">
    <div class="custom-slider-track"></div>
    <div class="custom-slider-row">
        <div class="custom-slider-fill" style="width: 65*;"></div>
        <div class="custom-slider-thumb"></div>
        <div class="custom-slider-rest" style="width: 35*;"></div>
    </div>
</div>
```
```css
.custom-slider {
    width: 1*; min-width: 0; height: 24px;
    flow: stack; content-vertical-align: middle;
}
.custom-slider-track {
    width: *; height: 8px;
    background: rgba(255, 255, 255, 0.15);
    border-radius: 4px;
}
.custom-slider-row {
    width: *; height: *;
    flow: horizontal; content-vertical-align: middle;
}
.custom-slider-fill {
    width: 0; height: 8px;
    background: #0078d7; border-radius: 4px 0 0 4px;
}
.custom-slider-rest {
    width: 1*; height: 8px;
}
.custom-slider-thumb {
    width: 16px; height: 16px;
    background: #0078d7; border: 2px solid #ffffff; border-radius: 8px;
    box-shadow: 0 0 3px rgba(0, 0, 0, 0.25);
}
.custom-slider:hover .custom-slider-thumb {
    background: #1c8ce3; box-shadow: 0 0 0 3px rgba(0, 120, 215, 0.35);
}
```
```js
function bindCustomSlider(slider, onChange) {
    var fill = slider.querySelector(".custom-slider-fill");
    var rest = slider.querySelector(".custom-slider-rest");
    var dragging = false;

    function applyValue(pct) {
        pct = Math.max(0, Math.min(100, Math.round(pct)));
        fill.style.width = pct > 0 ? pct + "*" : "0";
        rest.style.width = pct < 100 ? (100 - pct) + "*" : "0";
        if (onChange) onChange(pct);
    }
    function updateFromX(clientX) {
        var rect = slider.getBoundingClientRect();
        var usable = Math.max(1, rect.width - 16);
        applyValue(((clientX - rect.left - 8) / usable) * 100);
    }
    slider.addEventListener("mousedown", function (e) {
        if (e.button !== 0 && e.button !== 1) return;
        dragging = true;
        slider.state.capture(true);
        updateFromX(e.clientX);
    });
    slider.addEventListener("mousemove", function (e) {
        if (dragging) updateFromX(e.clientX);
    });
    slider.addEventListener("mouseup", function () {
        if (dragging) {
            dragging = false;
            slider.state.capture(false);
        }
    });
}
```

---

### 6. 线性进度条与 SVG 矢量环形进度条（`.metro-progress` & `.progress-ring`）

#### 实测截图避坑要点
1. **线性进度条（`.metro-progress`）**：
   - 外层设置 `flow: horizontal; height: 8px; border-radius: 4px; overflow: hidden;`，内部放置 `.metro-progress-fill`（`display: block; height: *;`）与 `.metro-progress-remainder`（`display: block; width: 1*; height: *;`）。通过 JS 修改 `.metro-progress-fill` 的 `style.width = pct + "%"`（或设置弹性权重如 `75*` 与 `25*`）即可。
2. **SVG 矢量环形进度条（`.progress-ring`）文字居中陷阱**：
   - 环形弧线必须使用从顶部 12 点钟方向 `(24, 6)` 起笔的 `<path>`（不能用 `<circle transform="rotate(-90)">`，否则见第 13 条实测会偏移到 9 点钟）；
   - **中心百分比文字推荐直接写在 SVG 内部**：`<text x="24" y="28" text-anchor="middle" class="progress-ring-text">75%</text>`；
   - **若使用外部 `<span>` 覆盖在 SVG 上方**，必须给 `.progress-ring span` 显式声明 **`display: block;`**！实测若漏写 `display: block`，`<span>` 作为行内元素会导致 `content-horizontal-align: center; content-vertical-align: middle;` 完全失效，`75%` 文字会直接偏到圆环左上角！

#### 精简实现代码
```html
<!-- 1. 线性进度条 -->
<div class="metro-progress" id="linearProgress">
    <div class="metro-progress-fill" style="width: 75%;"></div>
    <div class="metro-progress-remainder"></div>
</div>

<!-- 2. SVG 矢量环形进度条 -->
<div class="progress-ring">
    <svg class="progress-ring-svg" width="48" height="48" viewBox="0 0 48 48">
        <circle cx="24" cy="24" r="18" fill="none" stroke="rgba(255,255,255,0.15)" stroke-width="4" />
        <path d="M24 6 A18 18 0 1 1 6 24" fill="none" stroke="#0078d7" stroke-width="4" />
        <text x="24" y="28" text-anchor="middle" class="progress-ring-text">75%</text>
    </svg>
</div>
```
```css
.metro-progress {
    width: 1*; min-width: 0; height: 8px;
    border-radius: 4px; overflow: hidden;
    flow: horizontal; border-spacing: 0;
    background: rgba(255, 255, 255, 0.12);
}
.metro-progress-fill {
    display: block; height: *;
    background: #0078d7; border-radius: 4px;
}
.metro-progress-remainder {
    display: block; width: 1*; height: *; background: transparent;
}

.progress-ring {
    width: 48px; height: 48px;
    flow: stack; content-horizontal-align: center; content-vertical-align: middle;
}
.progress-ring-svg {
    display: block;
}
.progress-ring-text {
    fill: #ffffff; font-size: 10px; font-weight: 600;
}
```

---

### 7. 选项卡面板（`.metro-tabs`）

#### 实测要点
- 顶栏 `.tab-header` 采用 `flow: horizontal; border-spacing: 24px; border-bottom: 2px solid rgba(255,255,255,0.1);`；
- 每个 `.tab-item` 添加 `behavior: clickable;` 并设置 `border-bottom: 2px solid transparent;`，激活项 `.tab-item.active` 切换为 `color: #0078d7; border-bottom-color: #0078d7;`；
- 注意：`.tab-pane` 切换隐藏统一使用 `display: none` / `display: block`；若其内部包含 `position: absolute` 子节点，隐藏后须紧接着读取一次该 `.tab-pane` 自身的 `offsetHeight`（详见 [附录零 必看 1](#必看-1多页切换隐藏规范淘汰四合一强制-display-none--offsetheight--flow-stack)），避免绝对定位元素残留手型光标与命中热区。

#### 精简实现代码
```html
<div class="metro-tabs" id="demoTabs">
    <div class="tab-header">
        <div class="tab-item active" data-tab="tab1">常规配置</div>
        <div class="tab-item" data-tab="tab2">高级参数</div>
    </div>
    <div class="tab-pane active" id="tab1">常规配置内容区</div>
    <div class="tab-pane" id="tab2">高级参数内容区</div>
</div>
```
```css
.metro-tabs { width: *; flow: vertical; }
.tab-header {
    width: *; flow: horizontal; border-spacing: 24px;
    border-bottom: 2px solid rgba(255, 255, 255, 0.1);
    margin-bottom: 12px;
}
.tab-item {
    behavior: clickable; padding: 8px 4px;
    font-size: 13px; color: #aaaaaa; cursor: pointer;
    border-bottom: 2px solid transparent;
}
.tab-item:hover { color: #ffffff; }
.tab-item.active {
    color: #0078d7; border-bottom: 2px solid #0078d7;
}
.tab-pane { display: none; width: *; }
.tab-pane.active { display: block; }
```

---

### 8. 模态对话框遮罩层（`.metro-dialog-overlay`）

#### 实测要点
- 遮罩层 `.metro-dialog-overlay` 使用 `position: absolute; left: 0; top: 0; right: 0; bottom: 0; z-index: 99; flow: vertical;` 铺满整个窗口容器；
- 内部对话框 `.metro-dialog-box` 设置 **`margin: *;`**（四向弹簧外边距），在 `flow: vertical` 的遮罩层中即可实现水平与垂直双向绝对居中；
- 底部操作栏 `.dialog-actions` 设置 `flow: horizontal; border-spacing: 10px;`，给第一个主按钮设置 **`margin-left: *;`** 即可将整组按钮推至右侧对齐。

#### 精简实现代码
```html
<div class="metro-dialog-overlay" id="modalOverlay">
    <div class="metro-dialog-box">
        <div class="dialog-title">系统确认提示</div>
        <div class="dialog-body">确定要执行当前操作吗？</div>
        <div class="dialog-actions">
            <button class="metro-btn metro-btn-accent" id="btnOk">确定</button>
            <button class="metro-btn" id="btnCancel">取消</button>
        </div>
    </div>
</div>
```
```css
.metro-dialog-overlay {
    display: none;
    position: absolute; left: 0; top: 0; right: 0; bottom: 0;
    background: rgba(0, 0, 0, 0.6); z-index: 99;
    flow: vertical;
}
.metro-dialog-overlay.active {
    display: block;
}
.metro-dialog-box {
    width: 380px; margin: *; /* 四向弹簧边距自动水平垂直居中 */
    background: #252526; border: 2px solid #0078d7;
    padding: 20px; box-shadow: 0 10px 30px rgba(0, 0, 0, 0.5);
}
.dialog-title {
    font-size: 16px; font-weight: 600; color: #0078d7; margin-bottom: 10px;
}
.dialog-body {
    font-size: 13px; color: #cccccc; margin-bottom: 20px; line-height: 1.5;
}
.dialog-actions {
    width: *; flow: horizontal; border-spacing: 10px;
}
.dialog-actions .metro-btn:first-child {
    margin-left: *; /* 将按钮组推向右侧 */
}
```

---

### 9. 侧滑抽屉面板（`.metro-flyout`）

#### 实测要点
- **禁止使用 `visibility: hidden` + `visibility` 过渡**：抽屉默认必须设为 `display: none;`，仅对 `transform` 做动画（`transition: transform 0.15s ease-out;`）。
- **展开两段式触发**：同一轮把 `display` 从 `none` 切到 `block` 并同时改 `transform` 会跳过动画直接闪现；必须先加 `.is-open`（`display: block`）并读取 `flyout.offsetWidth` 提交初始位置，再加 `.active`（`transform: translate(-100%, 0)`）。
- **收起延后隐藏并清理 Hit-Test**：关闭时先移除 `.active` 播放滑出动画，等动画结束后（用世代计数器 `token` 防止快速连续开关互相覆盖）再移除 `.is-open` 切回 `display: none`，并立即读取 `flyout.offsetHeight` 销毁内部控件 Hit-Test 包围盒。

#### 精简实现代码
```html
<div class="metro-flyout" id="demoFlyout">
    <div class="dialog-title">侧边设置面板</div>
    <!-- 内部控件 -->
    <span class="metro-btn metro-btn-danger" id="btnCloseFlyout">关闭面板</span>
</div>
```
```css
.metro-flyout {
    box-sizing: border-box;
    display: none;
    position: absolute;
    left: 100%;
    top: 34px;
    bottom: 0;
    width: 320px;
    height: *;
    background: #2d2d30;
    border-left: 2px solid var(--accent-color, #0078d7);
    padding: 20px;
    box-shadow: -5px 0 20px rgba(0, 0, 0, 0.4);
    z-index: 90;
    flow: vertical;
    transform: translate(0, 0);
    transition: transform 0.15s ease-out;
}
.metro-flyout.is-open { display: block; }
.metro-flyout.active  { display: block; transform: translate(-100%, 0); }
```
```js
var flyoutAnimToken = 0;

function openFlyout(flyout) {
    flyoutAnimToken++;
    flyout.classList.add("is-open");
    var _flushLayout = flyout.offsetWidth; // 先提交 display:block 的初始位，再触发 transform 过渡
    flyout.classList.add("active");
}

function closeFlyout(flyout) {
    var token = ++flyoutAnimToken;
    flyout.classList.remove("active");
    setTimeout(function () {
        if (token !== flyoutAnimToken || flyout.classList.contains("active")) return;
        flyout.classList.remove("is-open");
        var _flushHitTest = flyout.offsetHeight; // 销毁内部控件 Hit-Test 包围盒
    }, 165);
}
```

---

## 附录二：SVG 与高频动画渲染规范与避坑（实测精简版）

> 以下条目汇总了 SciterUI 中 SVG 渲染机制与高频矢量动画的实测兼容结论：静态图标/简单微交互可使用内联 `<svg>`，高频复杂动画推荐直接采用 Direct2D `paintContent(gfx)` 即时绘制方案。

---

### 1. SVG 视口变换：严禁在 JS 中动态修改根 `<svg>` 的 `viewBox`（易致 Direct2D 坐标失效全白屏）

#### 实测现象
1. **常规浏览器合法操作在 Sciter 中突发白屏**：
   - 在标准浏览器中，使用 JS 动态计算并修改 `svg.setAttribute("viewBox", "x y w h")` 是做视口自适应缩放、画布漫游拖拽（Pan & Zoom）的常见操作；
   - 但在 Sciter 中，只要在运行期间通过 JS（如 `svg.attributes["viewBox"] = ...` 或 `setAttribute`）动态覆写根 `<svg>` 的 `viewBox` 属性，Direct2D 内部的变换矩阵与视口映射会立即失效，导致整个 SVG 画面瞬间变为空白（白屏），且脚本通常不抛出任何异常。

#### 核心根因
- Sciter 的 SVG 引擎在 DOM 初始节点载入阶段构建几何树并固化视口映射。动态覆写根 `<svg>` 的 `viewBox` 字符串并不会触发平滑的矩阵自适应重算，反而会导致原有 Direct2D 坐标映射崩溃脱轨。

#### 正确写法
1. **保持根 `<svg>` 的 `viewBox` 完全静态**：在 HTML 声明时给定基准比例（如 `viewBox="0 0 800 450"`），运行期严禁通过脚本动态篡改该属性。
2. **需要画面超出视口无缝延展时，开启 `overflow="visible"` 并向外延展背景图层**：
   ```html
   <!-- 开启 overflow="visible"，并将需横贯边缘的背景元素坐标向两端扩展延伸 -->
   <svg id="stage-svg" viewBox="0 0 800 450" overflow="visible">
       <!-- 向外延展的背景层坐标（如 x="-400" width="1600"） -->
       <rect x="-400" y="350" width="1600" height="150" fill="#334155" />
       <!-- 主体视觉内容保持在 0~800 安全区域内 -->
   </svg>
   ```
3. **若需实现画布缩放或平移动画，应降级在内部 `<g>` 标签上操作 `transform`**：
   
   - 动态缩放或平移必须作用于内部 `<g id="viewport-group">` 的 `transform="translate(...) scale(...)"`，绝不修改根 `<svg>`。

---

### 2. SVG 图层隔离裁切：严禁在带有 `opacity` 的 `<g>` 容器内对后代应用 `transform`（Direct2D 静态包围盒裁切陷阱）

#### 实测现象
1. **常规浏览器合法操作在 Sciter 中图元消失或被截断**：
   - 在标准浏览器（Chrome/Firefox）中，SVG 允许在外层 `<g opacity="0.6">` 下对内部任意子元素（`<line>`、`<rect>`、`<g>`）设置动态位移 `transform="translate(x, y)"`，视觉上呈现整体半透明且平滑飞过画面的效果；
   - 但在 Sciter 中，只要父级 `<g>` 声明了 `opacity < 1`，其内部带有 `transform` 的子元素在平移离开初始位置后会**彻底消失变隐形**！若位移较小，则仅仅与初始包围盒重叠的一小截被渲染，其余部分被**硬生生齐根裁切**。

#### 核心根因（Direct2D 离屏图层包围盒机制实测证实）
- 当 `<g>` 设置了小于 `1` 的 `opacity` 时，Direct2D 需要调用 `PushLayer(LayerParameters(bounds, ...))` 创建离屏隔离图层；
- **Sciter 的缺陷**：在计算该 Layer 的 `bounds`（裁切裁剪框）时，**仅依据子图元静态初始坐标（Untransformed Bounding Box）**，完全没有追踪并包含子节点的 `transform` 动态矩阵！
- **结果**：图层裁切框被硬性死锁在子元素初始静止的区域。一旦子元素通过 `transform` 移出这块静态区域，就会被 Direct2D Layer 的硬件视口裁剪矩形直接剃光，导致“明明节点存在却完全看不见”或“只露出一小截残条”。

#### 正确写法与避坑法则
1. **法则一（首选）：将 `opacity` 直接下沉到叶子图元本身**：
   - 不要在外层包裹 `<g opacity="...">`，直接在具体元素上声明 `opacity` 或半透明色（如 `fill-opacity` / `rgba()`）：
   ```html
   <!-- 错误写法：子元素平移后被图层 bounds 裁切隐形 -->
   <g opacity="0.6">
       <line id="spd1" transform="translate(x, y)" ... />
   </g>

   <!-- 正确写法：无父级图层裁切，平移动画 100% 正常 -->
   <g id="spd1" transform="translate(x, y)">
       <rect width="70" height="2.5" fill="#38bdf8" opacity="0.6" />
   </g>
   ```

2. **法则二：若需对容器整体淡入淡出，将 `transform` 提升到与 `opacity` 相同的 `<g>` 标签上**：
   - 当 `opacity` 与 `transform` 声明在**同一个 `<g>`** 上时，Direct2D 会在 `PushLayer` 之前就将矩阵作用到整个图层，此时图层 Bounds 随之平移，绝不会发生自我裁切：
   ```html
   <!-- 正确写法：transform 与 opacity 位于同一节点 -->
   <g opacity="0.8" transform="translate(150, 0)">
       <rect width="60" height="8" fill="#e11" />
   </g>
   ```

3. **法则三：外层包裹变换，内层声明透明度**：
   - 如果需要两层容器组合，必须遵守 **“外层做 `transform` 位移，内层做 `opacity` 隔离”** 的层级顺序：
   ```html
   <!-- 正确顺序：外层位移，内层透明 -->
   <g transform="translate(150, 0)">
       <g opacity="0.8">
           <rect width="60" height="8" fill="#e11" />
       </g>
   </g>
   ```

---

### 3. 环形进度条：`conic-gradient` 不支持、SVG `<circle transform="rotate">` 起点错位

#### 实测现象
1. **`conic-gradient` 完全不渲染**：
   - 使用 `background: conic-gradient(...)` 绘制圆环时，元素背景完全空白。
2. **SVG `<circle>` 的 `transform="rotate(-90 cx cy)"` 配合 `stroke-dasharray` 起点异常**：
   - 浏览器常通过对 `<circle>` 设置 `transform="rotate(-90 24 24)"` 将进度起点拨到 12 点钟方向；但在 Sciter 中该旋转与 `stroke-dasharray` 叠加后缺口位于右下角（约 4~6 点钟方向），起点严重错位。

#### 正确写法
- 使用直接从 12 点钟方向起笔的 SVG `<path>` 弧线配合 `stroke-dasharray`，外层容器使用 `flow: stack` 将百分比文字叠放在圆环中心：
  ```html
  <div class="ring-stack">
      <svg width="48" height="48">
          <path d="M 24 6 A 18 18 0 1 1 23.99 6" fill="none" stroke="#e5e7eb" stroke-width="4" />
          <path d="M 24 6 A 18 18 0 1 1 23.99 6" fill="none" stroke="#10b981" stroke-width="4"
                stroke-dasharray="79 34" />
      </svg>
      <span>70%</span>
  </div>
  ```
  ```css
  .ring-stack {
      width: 48px; height: 48px;
      flow: stack;
      content-horizontal-align: center;
      content-vertical-align: middle;
  }
  .ring-stack span { margin: *; }
  ```

---

### 4. 骨架屏扫光动画：`linear-gradient` 不支持 `background-position` 关键帧动画

#### 实测现象
1. **对 `linear-gradient` 做 `background-position` / `background-size` 的 `@keyframes` 动画完全静止**：
   - Sciter 将 `linear-gradient` 视为填充色而非可平铺位移的背景图，`@keyframes` 中改变 `background-position` 无任何动画效果。
2. **`::before` 伪元素做 `transform: translate()` 动画必须声明 `display: block`**：
   - **原因**：伪元素 `::before` 默认为行内元素，不支持 `transform`。只要为 `::before` 显式声明 `display: block;`，`@keyframes` 的 `transform: translate()` 扫光动画即可原生流畅运行，无需使用高开销的 JS `requestAnimationFrame` 每帧拼接渐变字符串！

#### 正确写法
```css
.skeleton {
    position: relative;
    width: *; height: 14px; border-radius: 4px;
    background: #e5e7eb;
    overflow: hidden;
}
.skeleton::before {
    content: "";
    display: block; /* 核心：必须设为 block 才能应用 transform 动画 */
    width: 60px; height: *;
    background: linear-gradient(to right, transparent 0%, rgba(255,255,255,0.6) 50%, transparent 100%);
    animation: skel-sweep 1s linear infinite;
}
@keyframes skel-sweep {
    0%   { transform: translate(-60px, 0); }
    100% { transform: translate(200px, 0); }
}
```

---

### 5. High DPI 整窗快照（`Graphics.Image`）与 `paintForeground` 动画

#### 实测现象
1. **`Window.this.devicePixelRatio` 为 `undefined` 与快照 1:1 映射**：
   - 在 Windows 125% 缩放下，实测 `Window.this.devicePixelRatio` 返回 `undefined`，而 **`window.devicePixelRatio` 正确返回 `1.25`**。
   - `root.getBoundingClientRect()` 与 `gfx.draw()` 目标宽高使用的是逻辑像素（DIP，如 `626.4×452`），而 `new Graphics.Image(w_px, h_px, root)` 离屏位图必须传入**物理像素**（`w_px = Math.ceil(rect.width * ratio)`、`h_px = Math.ceil(rect.height * ratio)`），否则生成的快照会按缩小后的尺寸重排。
   - **回绘 `gfx.draw(img, ...)` 必须与裁剪区域解耦并严格 1:1 映射**：若为了防止窗口边缘漏缝而将 `pushLayer(path)` 的裁剪矩形外扩 `1px`（如 `clipLeft = -1, clipTop = -1, clipW = w_dip + 2, clipH = h_dip + 2`），**切勿把裁剪区的 `(-1, -1)` 与 `w_dip + 1` 直接传给 `gfx.draw`**——否则快照会向左上平移 `1 DIP` 并轻微拉伸，在换肤揭示等无缝过渡动画的接缝处肉眼可见 ~1px 错位。正确写法是裁剪区单独外扩，而图像固定从 `(0, 0)` 按物理像素精确反算绘制：
     ```js
     graphics.draw(oldThemeImage, {
         x: 0, y: 0, width: w_px / ratio, height: h_px / ratio
     });
     ```
2. **可被打断的 `element.animate()` + `paintForeground` 需加世代计数器**：
   
   - 连续高频触发 `rootEl.animate(stepFn, { duration })` 时，若不终止上一次未走完的动画回调，多个 `requestPaint()` 循环会叠加导致 CPU 占用飙升。应维护全局递增计数器 `animGen`，在 `stepFn` 中检测到 `myGen !== animGen` 时立即 `return false;` 终止旧动画。
3. **透明阴影窗口快照遮罩**：
   
   - 截取整窗（含阴影）必须以 `document.documentElement`（`html`）为目标；播放条带动画隐藏真实 DOM 时，应将 `body` 背景与 `box-shadow` 临时设为 `transparent` / `none`，并将 `body > *` 设为 `opacity: 0`（不要用 `display: none` 破坏布局尺寸）。

---

### 6. 高频复杂动画：`<svg>` DOM 瓶颈、定时器选型（`setInterval` vs `rAF`）与 Direct2D 即时绘制（`paintContent(gfx)`）

#### 实测现象
1. **复杂 `<svg>` DOM 逐帧动画 CPU 暴涨，且 `requestAnimationFrame` 反而比 `setInterval` 更卡**：
   - 在多图层视差、骨骼联动等复杂动画中，若每帧通过 JS 频繁修改十余个 `<g>` 的 `attributes["transform"]` 或重建 `<path d="...">` 字符串，Sciter 会触发保留模式 SVG DOM 的属性脏标记传播、CSS/SVG 样式重算与几何体重建（实测单帧耗时可达 ~18ms）。
   - **`<svg>` DOM 下 `setInterval` vs `requestAnimationFrame` 实测对比**：
     - 使用 `setInterval(fn, 16)` 时，因受 Windows 默认 `15.625ms` 系统时钟滴答量化影响，实测帧率在 **~38 FPS**，但两次重绘间消息队列有喘息余地，**体感顺滑度反而更好**；
     - 改用 `requestAnimationFrame` 驱动同一套 `<svg>` DOM 时，虽然读数升到 **~55 FPS**，但高频紧密调度会背靠背打满单核（实测 **~25% CPU**），抢占消息与交互响应，**实际体感比 `setInterval` 更卡顿掉帧**。
2. **SVG 与 Direct2D（`paintContent(gfx)`）实测坑点**：
   - Sciter `<svg>` 会忽略属性 `visibility="hidden"`（隐藏的元素仍参与光栅化），控制显隐应使用 `style="display: none;"`（`el.style.display`）。
   - `gfx.setLineDash([4, 3])` 必须传入**数组**参数（Sciter SDK 文档写为 `setLineDash(n1, n2)` 系笔误）；传散参会直接抛异常并**静默中断** `paintContent`，表现为前半截能画出来、后续图元（如人物/车架）整块丢失。
   - `paintContent(gfx)` **不会自动裁切**超出元素边界的绘制坐标，未加 `pushLayer("content-box")` 时，越界背景会直接覆盖顶部标题栏或相邻控件。

#### 正确写法
- **静态图标 / 简单微交互**可继续使用内联 `<svg>`；若因业务限制**仍使用 `<svg>` DOM 做逐帧动画**，优先使用适度节流（如 `setInterval`）避免 `requestAnimationFrame` 紧密循环打满 CPU。
- **高频复杂动画或大规模数据渲染**，不要在 `<svg>` DOM 上调定时器治标，统一改用普通 `<div>` 挂载 **Direct2D 即时绘制（`el.paintContent = function(gfx) { ... }`）**：
  1. 启动时一次性预编译 `new Graphics.Path(...)`、`Graphics.Color.RGB(...)` 与 `Graphics.Brush.createLinearGradient(...)`；
  2. 在 `paintContent(gfx)` 内用 `gfx.pushLayer("content-box")` + `try / finally` 包裹 `gfx.save()` / `gfx.restore()` / `gfx.popLayer()`，防止越界覆盖与异常导致状态栈泄漏（实测零分配直绘耗时极低）。
- **Direct2D 即时绘制的两种刷新模式选型（核心）**：
  1. **模式 A：`requestAnimationFrame` 驱动 `el.requestPaint()`（普通动画展示推荐）**：
     - **机制与帧率**：`rAF` 受 Sciter 内部 ~16ms 软定时节拍及 Windows 默认 `15.625ms` 系统时钟粒度限制，**会锁在 ~60–64 FPS**（即便在 `75Hz` / `90Hz` / `144Hz` 高刷屏上也不会随之提高）。
     - **优点与适用场景**：帧间留有充足空闲时间，点击最大化、拖拽和窗口最大化缩放动画几乎无延迟/无卡顿。**普通动画展示、常规 UI 动效建议选此模式**（配合基于真实时间差 `dt` 的连续浮点插值即可保持观感流畅）。
     ```js
     function tick() {
         if (!isRunning) return;
         stage.requestPaint();
         requestAnimationFrame(tick);
     }
     stage.requestPaint();
     requestAnimationFrame(tick);
     ```
  2. **模式 B：`paintContent` 末尾自驱 `this.requestPaint()`（2D 游戏推荐）**：
     - **机制与帧率**：不调用 `requestAnimationFrame`，在 `paintContent(gfx)` 绘制末尾直接调 `this.requestPaint()`，绕开 ~16ms 软定时上限，直接由 Windows `WM_PAINT` 与 D2D/DirectComposition 原生垂直同步控频——**可自动保持与当前屏幕一致的真实刷新率**（如 `75Hz` 屏实测 `75 FPS`，高刷屏同理，无需在 C++ 另开线程调 `DwmFlush`）。
     - **注意事项与适用场景**：由于每帧结束即重新标脏使渲染管线满载，点击最大化按钮及最大化缩放过程会有轻微延迟/卡顿（拖动边框拉伸不受影响）；此外非整数缩放比（如拉伸/最大化 `scale` 为小数）下相邻纯色矩形/渐变接缝处易透出底色黑细线，背景色块需从下往上铺满连续底色（或图块微扩 `0.28px`）消除接缝。**开发 2D 游戏（尤其是固定步长像素卷轴、对高刷同步敏感场景）建议选此模式**。
     ```js
     const pShape = new Graphics.Path("M 0 0 L 40 0 L 20 30 Z");
     const fillClr = Graphics.Color.RGB(56, 189, 248);

     stage.paintContent = function(gfx) {
         gfx.pushLayer("content-box"); // 必须锁住裁切边界，防止溢出覆盖标题栏
         gfx.save();
         try {
             if (isRunning) advancePhysics(); // 2D 游戏在此按单调时钟 Window.ticks() 推进固定步长
             gfx.translate(100, 100);
             gfx.rotate(angle);
             gfx.fillStyle = fillClr;
             gfx.fill(pShape);
         } finally {
             gfx.restore();
             gfx.popLayer();
         }
         if (isRunning) this.requestPaint(); // 直接请求下一帧 WM_PAINT，保持当前屏幕真实刷新率
     };
     stage.requestPaint();
     ```

