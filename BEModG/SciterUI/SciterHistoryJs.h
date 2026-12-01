// SciterUI 注入脚本：文本编辑历史（BETextHistory）与右键菜单/失焦选区管理
// 本文件仅包含压缩后的宽字符相邻字面量，供 SciterUI.cpp 在函数内通过 #include 直接拼接，注释 0 字节进入二进制。

// 1. 状态与编辑器辅助：WeakMap 存储各输入框的 undo/redo 历史栈
L"(function(g){if(g.BETextHistory)return;"
L"var M=new WeakMap(),E=false,O=null,N=null,P=null,B=[],RS=null;"
L"function D(t){return t&&(t.edit||t.password||t.textarea||t.plaintext||t.htmlarea)}"
L"function T(t){while(t){if(D(t))return t;t=t.parentElement}return null}"
L"function I(t){return!!D(t)}"
L"function Q(t){var e=D(t);return{v:t.value||'',s:e?e.selectionStart:0,e:e?e.selectionEnd:0}}"
L"function S(t){var s=M.get(t);if(!s){s={u:[],r:[],c:Q(t),a:false,i:null,l:0};M.set(t,s)}return s}"
L"function SY(t){var s=S(t);if(s.a)return;var n=Q(t);if(n.v===s.c.v)s.c=n}"

// 2. 历史记录入栈（800ms 内连续输入合并为一步，最多保留 100 步）与状态恢复
L"function R(t){var s=S(t);if(s.a)return;var n=Q(t);"
L"if(s.i!==null){if(n.v===s.i){s.c=n;s.i=null;return}s.i=null}"
L"var w=Date.now();if(n.v===s.c.v){s.c=n;return}"
L"if(!s.l||w-s.l>800){s.u.push(s.c);if(s.u.length>100)s.u.shift()}"
L"s.c=n;s.r.length=0;s.l=w}"
L"function K(t){S(t).l=0}"
L"function F(t,v){var s=S(t);s.a=true;s.i=v.v;t.value=v.v;t.focus();"
L"var e=D(t),l=v.v.length,a=Math.max(0,Math.min(v.s||0,l)),b=Math.max(0,Math.min(v.e||0,l));"
L"if(e&&typeof e.selectRange==='function')e.selectRange(a,b);"
L"if(a===b)t.removeAttribute('sciter-selection-caret-hidden');else t.setAttribute('sciter-selection-caret-hidden','');"
L"s.c={v:v.v,s:a,e:b};s.a=false}"
L"function V(t,r){if(!I(t))return false;var s=S(t),a=r?s.r:s.u,b=r?s.u:s.r;"
L"if(!a.length)return false;b.push(Q(t));F(t,a.pop());s.l=0;return true}"

// 3. 快捷键（Ctrl+Z / Ctrl+Shift+Z / Ctrl+Y）、光标同步与分组打断事件
L"function KD(e){var t=e.currentTarget||e.target;if(!I(t))return;S(t);"
L"var c=e.keyCode||0,k=e.ctrlKey||e.metaKey;"
L"if(k&&!e.altKey&&c===90){e.preventDefault();e.stopPropagation();t.execCommand(e.shiftKey?'edit:redo':'edit:undo');return}"
L"if(k&&!e.altKey&&c===89){e.preventDefault();e.stopPropagation();t.execCommand('edit:redo');return}"
L"SY(t);"
L"if(k||c===8||c===13||c===46||(c>=33&&c<=40)||c===257||c===259||c===261||(c>=262&&c<=269))K(t)}"
L"function KP(e){var t=e.currentTarget||e.target;if(I(t))SY(t)}"
L"function KI(e){var t=e.currentTarget||e.target;if(I(t))R(t)}"
L"function KF(e){var t=e.currentTarget||e.target;if(I(t))SY(t)}"
L"function KU(e){var t=e.currentTarget||e.target;if(I(t)){SY(t);if(e.button!==2)K(t)}}"
L"function A(t){if(!I(t)||B.indexOf(t)>=0)return;S(t);"
L"t.addEventListener('keydown',KD,true);t.addEventListener('keyup',KP,false);t.addEventListener('input',KI,true);"
L"t.addEventListener('focus',KF,false);t.addEventListener('mouseup',KU,false);B.push(t)}"
L"function AA(){document.querySelectorAll('input[type=\"text\"],input[type=\"password\"],textarea,plaintext,htmlarea').forEach(A)}"

// 4. 代理 Element.prototype.execCommand 接管 edit:undo / edit:redo，并暴露 BETextHistory API
L"function FO(){var o=Element.prototype;while(o&&!Object.prototype.hasOwnProperty.call(o,'execCommand'))o=Object.getPrototypeOf(o);return o}"
L"function EN(){if(E){AA();return true}O=FO();if(!O||typeof O.execCommand!=='function')return false;"
L"N=O.execCommand;P=function(c){if(E&&I(this)){if(c==='edit:undo')return V(this,false)?1:2;if(c==='edit:redo')return V(this,true)?1:2}"
L"return N.apply(this,arguments)};O.execCommand=P;E=O.execCommand===P;if(!E)return false;AA();return true}"
L"function DI(){if(!E)return;B.forEach(function(t){"
L"t.removeEventListener('keydown',KD,true);t.removeEventListener('keyup',KP,false);t.removeEventListener('input',KI,true);"
L"t.removeEventListener('focus',KF,false);t.removeEventListener('mouseup',KU,false)});"
L"B.length=0;if(O&&O.execCommand===P)O.execCommand=N;E=false}"
L"g.BETextHistory={enable:EN,disable:DI,undo:function(t){return V(t,false)},redo:function(t){return V(t,true)},"
L"canUndo:function(t){return I(t)&&S(t).u.length>0},canRedo:function(t){return I(t)&&S(t).r.length>0},"
L"attach:A,isEnabled:function(){return E}};g.BETextHistory.enable();"

// 5. 选区清理、右键选区恢复与菜单打开标记辅助
L"function CS(t){if(!I(t))return;var e=D(t);if(e&&typeof e.selectRange==='function'&&e.selectionStart!==e.selectionEnd){var p=e.selectionEnd;e.selectRange(p,p)}}"
L"function RR(t){if(RS&&RS.t===t){var e=D(t);if(e&&typeof e.selectRange==='function'&&e.selectionStart===e.selectionEnd)e.selectRange(RS.s,RS.e)}}"
L"function CF(){document.querySelectorAll('[sciter-ctx-open]').forEach(function(e){e.removeAttribute('sciter-ctx-open')})}"
L"function MO(e){return!!(e&&e.hasAttribute&&(e.hasAttribute('text-menu-open')||e.hasAttribute('sciter-ctx-open')))}"
L"function CU(){document.querySelectorAll('input,textarea').forEach(function(e){if(I(e)&&!MO(e)&&(!e.state||!e.state.focus))CS(e)})}"

// 6. mousedown 捕获：保护右键 <popup>/<menu> 项不引起失焦闪烁；右键按下仅只读记录选区（不改 DOM 属性，防 textarea 滚动回顶）；点击未聚焦编辑框先清残留选区
L"document.addEventListener('mousedown',function(e){"
L"var p=e.target&&e.target.closest&&e.target.closest('popup,menu'),t=T(e.target);"
L"if(p&&!t){if(e.target!==p&&document.querySelector('[text-menu-open],input:focus,textarea:focus')){"
L"if(!(e.target.scrollHeight>e.target.clientHeight&&e.x>=e.target.clientWidth))e.preventDefault()}return}"
L"CF();RS=null;if(t){if(E)A(t);if(e.button===2){var d=D(t);if(d&&d.selectionStart!==d.selectionEnd)RS={t:t,s:d.selectionStart,e:d.selectionEnd}}"
L"else if((e.button===1||e.button===0)&&!e.shiftKey&&(!t.state||!t.state.focus))CS(t)}"
L"else setTimeout(CU,0)},true);"

// 7. mousedown 冒泡：在 Sciter 原生 behavior:edit 处理右键按下后同帧立即恢复被折叠的选区，避免按住右键时选区消失或闪烁（自绘菜单已 stopPropagation 不会进入此分支）
L"document.addEventListener('mousedown',function(e){"
L"if(e.button!==2)return;var t=T(e.target);if(!t)return;"
L"t.setAttribute('sciter-ctx-open','');RR(t)},false);"

// 8. contextmenu 捕获：原生菜单弹出前再次兜底恢复选区并打标（兼容键盘 Menu 键 / Shift+F10）
L"document.addEventListener('contextmenu',function(e){var t=T(e.target);"
L"if(t){t.setAttribute('sciter-ctx-open','');RR(t)}RS=null},true);"

// 9. blur 捕获：编辑框真正失焦时折叠选区，避免再次点击聚焦时闪现旧选区
L"document.addEventListener('blur',function(e){var t=T(e.target);"
L"if(!t||MO(t))return;if(e.relatedTarget&&e.relatedTarget.closest&&e.relatedTarget.closest('menu,popup'))return;CS(t)},true);"

// 10. popupdismissed 捕获：右键菜单关闭后清标记并补清失焦编辑框选区（Sciter 不冒泡，需捕获阶段 true）
L"document.addEventListener('popupdismissed',function(){CF();RS=null;setTimeout(CU,0)},true);"
L"})(globalThis);"
