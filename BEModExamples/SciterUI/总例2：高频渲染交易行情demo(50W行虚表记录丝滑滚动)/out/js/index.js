(function () {
    "use strict";
    try {

    var hasWinTicks = typeof Window !== "undefined" && typeof Window.ticks === "function";
    function nowMs() {
        return hasWinTicks ? Window.ticks() : Date.now();
    }

    function fmtInt(n) {
        return String(Math.round(n)).replace(/\B(?=(\d{3})+(?!\d))/g, ",");
    }

    function isPrimaryBtn(e) {
        // Sciter 5 uses MAIN_MOUSE_BUTTON === 1; standard browsers use 0
        return e.button === 1 || e.button === 0;
    }

    /* ======================================================================
       1. SVG Icon Library & Navigation Data (from NSH Gallery)
       ====================================================================== */
    var ICONS = {
        stocks: '<svg viewBox="0 0 16 16"><polyline points="2 11 6 7 9 9.5 14 4"/><polyline points="11 4 14 4 14 7"/></svg>',
        chat: '<svg viewBox="0 0 16 16"><path d="M2.5 3.5H13.5V11H6.5L3.2 13.5V11H2.5Z"/></svg>',
        photos: '<svg viewBox="0 0 16 16"><rect x="2" y="3" width="12" height="10" rx="1.5"/><circle cx="5.5" cy="6.5" r="1.2"/><path d="M2.5 11.5L6.5 8L9.5 10.5L11.5 8.8L13.8 11.5"/></svg>',
        text: '<svg viewBox="0 0 16 16"><path d="M3 4H13M8 4V13M5.5 13H10.5"/></svg>',
        image: '<svg viewBox="0 0 16 16"><rect x="2.2" y="2.8" width="11.6" height="10.4" rx="1.5"/><circle cx="5.6" cy="6.2" r="1.1"/><path d="M2.5 11.5L6.2 8.2L9.2 10.6L11.2 9L13.5 11.5"/></svg>',
        scroll: '<svg viewBox="0 0 16 16"><rect x="3" y="2.5" width="10" height="11" rx="1.5"/><line x1="10.5" y1="5" x2="10.5" y2="9"/></svg>',
        lists: '<svg viewBox="0 0 16 16"><line x1="5.5" y1="4.5" x2="13" y2="4.5"/><line x1="5.5" y1="8" x2="13" y2="8"/><line x1="5.5" y1="11.5" x2="13" y2="11.5"/><circle cx="3" cy="4.5" r="0.8"/><circle cx="3" cy="8" r="0.8"/><circle cx="3" cy="11.5" r="0.8"/></svg>',
        canvas: '<svg viewBox="0 0 16 16"><rect x="2.5" y="2.5" width="11" height="11" rx="1.5"/><circle cx="6.2" cy="6.5" r="1.8"/><path d="M8.5 11.5L11.2 7.5L13.5 11.5"/></svg>',
        spark: '<svg viewBox="0 0 16 16"><path d="M8 2L9.5 6.5L14 8L9.5 9.5L8 14L6.5 9.5L2 8L6.5 6.5Z"/></svg>',
        media: '<svg viewBox="0 0 16 16"><rect x="2" y="3" width="12" height="10" rx="1.5"/><polygon points="6.5 5.5 11 8 6.5 10.5"/></svg>',
        button: '<svg viewBox="0 0 16 16"><rect x="2" y="5" width="12" height="6" rx="2"/></svg>',
        link: '<svg viewBox="0 0 16 16"><path d="M6.5 9.5L9.5 6.5M5.5 11.5L4 10A2.5 2.5 0 0 1 7.5 6.5L8.2 7.2M10.5 4.5L12 6A2.5 2.5 0 0 1 8.5 9.5L7.8 8.8"/></svg>',
        controls: '<svg viewBox="0 0 16 16"><rect x="2" y="5" width="12" height="6" rx="1.5"/><line x1="8" y1="5" x2="8" y2="11"/></svg>',
        sliders: '<svg viewBox="0 0 16 16"><line x1="2.5" y1="5" x2="13.5" y2="5"/><line x1="2.5" y1="11" x2="13.5" y2="11"/><circle cx="6" cy="5" r="1.6"/><circle cx="10.5" cy="11" r="1.6"/></svg>',
        search: '<svg viewBox="0 0 16 16"><circle cx="7" cy="7" r="4.2"/><line x1="10.2" y1="10.2" x2="13.5" y2="13.5"/></svg>',
        form: '<svg viewBox="0 0 16 16"><rect x="2" y="4.5" width="12" height="7" rx="1.5"/><line x1="4.8" y1="6.8" x2="4.8" y2="9.2"/></svg>',
        stepper: '<svg viewBox="0 0 16 16"><rect x="2" y="4" width="12" height="8" rx="1.5"/><line x1="10" y1="4" x2="10" y2="12"/><path d="M11.6 6.8L12.5 5.8L13.4 6.8M11.6 9.2L12.5 10.2L13.4 9.2"/></svg>',
        otp: '<svg viewBox="0 0 16 16"><rect x="2" y="5" width="3.2" height="6" rx="0.8"/><rect x="6.4" y="5" width="3.2" height="6" rx="0.8"/><rect x="10.8" y="5" width="3.2" height="6" rx="0.8"/></svg>',
        checkbox: '<svg viewBox="0 0 16 16"><rect x="2.5" y="2.5" width="11" height="11" rx="2"/><polyline points="5 8.2 7.2 10.4 11.2 5.8"/></svg>',
        radio: '<svg viewBox="0 0 16 16"><circle cx="8" cy="8" r="5.5"/><circle cx="8" cy="8" r="2.2"/></svg>',
        switchIcon: '<svg viewBox="0 0 16 16"><rect x="2" y="5" width="12" height="6" rx="3"/><circle cx="10.8" cy="8" r="1.8"/></svg>',
        select: '<svg viewBox="0 0 16 16"><rect x="2" y="4" width="12" height="8" rx="1.5"/><polyline points="10.5 7.2 12 8.8 13.5 7.2"/></svg>',
        styles: '<svg viewBox="0 0 16 16"><circle cx="8" cy="8" r="5.5"/><circle cx="6.2" cy="6.5" r="0.9"/><circle cx="9.8" cy="6.5" r="0.9"/><circle cx="6.5" cy="9.8" r="0.9"/></svg>',
        nav: '<svg viewBox="0 0 16 16"><rect x="2.5" y="2.5" width="11" height="11" rx="1.5"/><line x1="2.5" y1="6" x2="13.5" y2="6"/></svg>',
        tabs: '<svg viewBox="0 0 16 16"><rect x="2" y="3.5" width="12" height="9" rx="1.5"/><line x1="2" y1="6.5" x2="14" y2="6.5"/><line x1="7" y1="3.5" x2="7" y2="6.5"/></svg>',
        collapsible: '<svg viewBox="0 0 16 16"><rect x="2.5" y="3" width="11" height="10" rx="1.5"/><polyline points="5.5 7 8 9.5 10.5 7"/></svg>',
        carousel: '<svg viewBox="0 0 16 16"><rect x="4" y="3.5" width="8" height="9" rx="1.2"/><line x1="1.8" y1="5" x2="1.8" y2="11"/><line x1="14.2" y1="5" x2="14.2" y2="11"/></svg>',
        tree: '<svg viewBox="0 0 16 16"><path d="M4 3V12M4 6H9M4 10H11"/><rect x="9" y="4.5" width="4" height="3" rx="0.6"/><rect x="11" y="8.5" width="3" height="3" rx="0.6"/></svg>',
        popover: '<svg viewBox="0 0 16 16"><rect x="3" y="2.5" width="10" height="7" rx="1.5"/><line x1="5" y1="12.5" x2="11" y2="12.5"/></svg>',
        menu: '<svg viewBox="0 0 16 16"><line x1="3" y1="4.5" x2="13" y2="4.5"/><line x1="3" y1="8" x2="13" y2="8"/><line x1="3" y1="11.5" x2="13" y2="11.5"/></svg>',
        tooltip: '<svg viewBox="0 0 16 16"><rect x="2.5" y="3" width="11" height="6.5" rx="1.5"/><path d="M6.5 9.5L8 11.8L9.5 9.5"/></svg>',
        sheet: '<svg viewBox="0 0 16 16"><rect x="2.5" y="2.5" width="11" height="11" rx="1.5"/><line x1="2.5" y1="9" x2="13.5" y2="9"/></svg>',
        bell: '<svg viewBox="0 0 16 16"><path d="M4.2 10.5V7A3.8 3.8 0 0 1 11.8 7V10.5L13 12H3Z"/><line x1="6.8" y1="13.5" x2="9.2" y2="13.5"/></svg>',
        avatar: '<svg viewBox="0 0 16 16"><circle cx="8" cy="5.8" r="2.4"/><path d="M3.5 13C4.2 10.5 6 9.5 8 9.5C10 9.5 11.8 10.5 12.5 13"/></svg>',
        progress: '<svg viewBox="0 0 16 16"><rect x="2" y="6" width="12" height="4" rx="2"/><line x1="4" y1="8" x2="9.5" y2="8"/></svg>',
        table: '<svg viewBox="0 0 16 16"><rect x="2" y="2.5" width="12" height="11" rx="1.5"/><line x1="2" y1="6" x2="14" y2="6"/><line x1="2" y1="9.8" x2="14" y2="9.8"/><line x1="6.5" y1="6" x2="6.5" y2="13.5"/></svg>',
        chart: '<svg viewBox="0 0 16 16"><line x1="3" y1="13" x2="13.5" y2="13"/><line x1="3" y1="3" x2="3" y2="13"/><polyline points="5 10.5 7.5 7.5 10 9 13 4.8"/></svg>',
        diff: '<svg viewBox="0 0 16 16"><rect x="2" y="2.5" width="12" height="11" rx="1.5"/><line x1="8" y1="2.5" x2="8" y2="13.5"/><line x1="4" y1="6.5" x2="6" y2="6.5"/><line x1="10" y1="9.5" x2="12" y2="9.5"/></svg>',
        document: '<svg viewBox="0 0 16 16"><path d="M4 2.5H10L12.5 5V13.5H4Z"/><line x1="6" y1="7.5" x2="10.5" y2="7.5"/><line x1="6" y1="10.2" x2="10.5" y2="10.2"/></svg>',
        code: '<svg viewBox="0 0 16 16"><polyline points="5.5 5 2.5 8 5.5 11"/><polyline points="10.5 5 13.5 8 10.5 11"/><line x1="8.8" y1="4" x2="7.2" y2="12"/></svg>',
        richtext: '<svg viewBox="0 0 16 16"><line x1="3" y1="4" x2="13" y2="4"/><line x1="3" y1="7.2" x2="10.5" y2="7.2"/><line x1="3" y1="10.4" x2="13" y2="10.4"/><line x1="3" y1="13.2" x2="8.5" y2="13.2"/></svg>',
        terminal: '<svg viewBox="0 0 16 16"><rect x="2" y="3" width="12" height="10" rx="1.5"/><polyline points="4.8 6.5 7 8.2 4.8 9.8"/><line x1="8.2" y1="10" x2="11.2" y2="10"/></svg>',
        dock: '<svg viewBox="0 0 16 16"><rect x="2" y="2.5" width="12" height="11" rx="1.5"/><line x1="6" y1="2.5" x2="6" y2="13.5"/><line x1="6" y1="8" x2="14" y2="8"/></svg>',
        sidebar: '<svg viewBox="0 0 16 16"><rect x="2" y="2.5" width="12" height="11" rx="1.5"/><line x1="6.5" y1="2.5" x2="6.5" y2="13.5"/></svg>',
        system: '<svg viewBox="0 0 16 16"><rect x="2.5" y="3" width="11" height="8" rx="1.2"/><line x1="5.5" y1="13" x2="10.5" y2="13"/></svg>'
    };

    var NAV_GROUPS = [
        {
            title: "APPS",
            sections: [
                {
                    sub: null,
                    items: [
                        { name: "Stocks", icon: "stocks", detail: "A live watchlist and a stock: candles, depth, the tape, a tick every 50 ms" },
                        { name: "AI Chat", icon: "chat", detail: "Streaming replies, reasoning, tools, attachments and error recovery" },
                        { name: "Photos", icon: "photos", detail: "A long recycled list: images, pull to refresh, paging" }
                    ]
                }
            ]
        },
        {
            title: "ELEMENTS",
            sections: [
                {
                    sub: "Primitives",
                    items: [
                        { name: "Text", icon: "text", detail: "Fonts, spans, inline views and images, decorations, truncation, languages" },
                        { name: "Image", icon: "image", detail: "Resize modes, tint, GIF / WebP, placeholders, blur, fade" },
                        { name: "Scroll", icon: "scroll", detail: "Paging, snapping, zoom, scroll events, prepending, keyboard taps" },
                        { name: "List", icon: "lists", detail: "Columns, sticky sections, a chat, horizontal lists" },
                        { name: "Canvas", icon: "canvas", detail: "2D context: paths, gradients, text, images, native animation" },
                        { name: "Shader", icon: "spark", detail: "GPU shaders: noise, gradients, animated uniforms" },
                        { name: "WebView", icon: "media", detail: "Inline HTML with messages both ways, navigation" },
                        { name: "Video", icon: "media", detail: "A player: play, seek, volume and status" }
                    ]
                },
                {
                    sub: "Actions",
                    items: [
                        { name: "Button", icon: "button", detail: "Kinds and sizes, icon and split buttons, progress, hold to confirm" },
                        { name: "Link", icon: "link", detail: "Links in a paragraph, app routes, external links, disabled" },
                        { name: "Toggle", icon: "controls", detail: "A text toolbar, a segmented view switcher, favorite star" },
                        { name: "Toolbar", icon: "sliders", detail: "Formatting bar, media transport, vertical tool palette" },
                        { name: "Command", icon: "search", detail: "Ctrl+K palette in a dialog, 5,000 files filtered per keystroke" }
                    ]
                },
                {
                    sub: "Inputs",
                    items: [
                        { name: "Input", icon: "form", detail: "Live validation, passwords, search, input groups" },
                        { name: "NumberInput", icon: "stepper", detail: "Quantities typed or stepped, within a range, in steps" },
                        { name: "OtpInput", icon: "otp", detail: "One-time code typed, pasted or filled" },
                        { name: "Checkbox", icon: "checkbox", detail: "Filter with Select All, checklist, choice cards" },
                        { name: "Radio", icon: "radio", detail: "Plans, delivery options as cards, reading preference" },
                        { name: "Switch", icon: "switchIcon", detail: "Settings that take effect at once" },
                        { name: "Slider", icon: "sliders", detail: "A level and a price range" },
                        { name: "Select", icon: "select", detail: "Sort order, fonts in sections with search" },
                        { name: "Combobox", icon: "select", detail: "Topics picked with search, reviewer picked alone" },
                        { name: "DatePicker", icon: "select", detail: "Due date on weekdays, trip range with presets" },
                        { name: "ColorPicker", icon: "styles", detail: "Area, sliders of RGB, HSL, HSB or OKLCH, swatches" },
                        { name: "EmojiPicker", icon: "chat", detail: "Composer emoji button and reactions with search" }
                    ]
                },
                {
                    sub: "Navigation",
                    items: [
                        { name: "NavStack", icon: "nav", detail: "Header options, modals, back button, safe areas" },
                        { name: "Tabs", icon: "tabs", detail: "Section switcher, disabled tab" },
                        { name: "Pagination", icon: "lists", detail: "Search results with count, compact pager, ten thousand pages" },
                        { name: "Accordion", icon: "collapsible", detail: "FAQ one answer at a time, nested accordions" },
                        { name: "Collapsible", icon: "collapsible", detail: "Storage and advanced settings under summaries" },
                        { name: "Carousel", icon: "carousel", detail: "Onboarding stepped by buttons, product photos, cards" },
                        { name: "Tree", icon: "tree", detail: "Project explorer, settings sidebar, 10,100 fast items" }
                    ]
                },
                {
                    sub: "Overlays",
                    items: [
                        { name: "Popover", icon: "popover", detail: "Panel anchored to its trigger; click outside or Escape closes it" },
                        { name: "HoverCard", icon: "popover", detail: "People behind mentions, link preview, live stock quote" },
                        { name: "Menu", icon: "menu", detail: "Menu bar, submenus, checkable items, context menus" },
                        { name: "Tooltip", icon: "tooltip", detail: "Label while the pointer rests on an element" },
                        { name: "Sheet", icon: "sheet", detail: "Panel at an edge over a backdrop" },
                        { name: "Toast", icon: "bell", detail: "Notifications that close automatically or by action" }
                    ]
                },
                {
                    sub: "Data",
                    items: [
                        { name: "Avatar", icon: "avatar", detail: "Team with presence dots, stacked group, comment thread" },
                        { name: "Progress", icon: "progress", detail: "Determinate and indeterminate transfer progress" },
                        { name: "DataTable", icon: "table", detail: "500,000 stocks of 60 columns, live quotes ticking every 33 ms, fixed columns, sorting, selection" },
                        { name: "Plot", icon: "chart", detail: "Live price, order book depth, candles, bars, donut, treemaps" },
                        { name: "DiffView", icon: "diff", detail: "Two texts side by side or unified, changes navigated" }
                    ]
                },
                {
                    sub: "Documents and workspaces",
                    items: [
                        { name: "TextView", icon: "document", detail: "Markdown and HTML documents, streaming replies" },
                        { name: "Editor", icon: "code", detail: "Code highlighting, folding, find and replace, LSP" },
                        { name: "RichEditor", icon: "richtext", detail: "Document editor with lists, links, tables, Markdown shortcuts" },
                        { name: "Terminal", icon: "terminal", detail: "Shell colors, progress bar redrawn in place" },
                        { name: "Dock", icon: "dock", detail: "Workspace tabs split, closed, zoomed and resized" },
                        { name: "Resizable", icon: "sidebar", detail: "Panels resized by dragging dividers within ranges" }
                    ]
                }
            ]
        },
        {
            title: "STYLING",
            sections: [
                {
                    sub: null,
                    items: [
                        { name: "Styles", icon: "styles", detail: "Corners, borders, shadows, clipping, 3D transforms" },
                        { name: "Tailwind", icon: "spark", detail: "Utility classes resolved natively" },
                        { name: "Patterns", icon: "controls", detail: "Press feedback, sheet, layout patterns" }
                    ]
                }
            ]
        },
        {
            title: "MOTION",
            sections: [
                {
                    sub: null,
                    items: [
                        { name: "Animations", icon: "spark", detail: "Easing, sequence, parallel, stagger, springs" },
                        { name: "Gestures", icon: "controls", detail: "Pinch, rotate, press states, pointer events" },
                        { name: "Physics", icon: "sliders", detail: "Drags and springs on the UI thread" },
                        { name: "Collapsing header", icon: "nav", detail: "Header that shrinks as the page scrolls" }
                    ]
                }
            ]
        },
        {
            title: "PLATFORM",
            sections: [
                {
                    sub: null,
                    items: [
                        { name: "System", icon: "system", detail: "Alerts, environment, timers, fetch" },
                        { name: "Storage", icon: "document", detail: "Key-value persistence" },
                        { name: "Standard APIs", icon: "terminal", detail: "Files, processes, TCP, WebSockets, crypto" }
                    ]
                }
            ]
        }
    ];

    /* ======================================================================
       2. Sidebar Rendering, Filtering & Shell Controls
       ====================================================================== */
    var sidebarEl = document.getElementById("sidebar");
    var sidebarNavEl = document.getElementById("sidebarNav");
    var searchInputEl = document.getElementById("searchInput");
    var searchShellEl = document.getElementById("searchShell");
    var btnSidebarHide = document.getElementById("btnSidebarHide");
    var btnSidebarShow = document.getElementById("btnSidebarShow");
    var bcGroupEl = document.getElementById("bcGroup");
    var bcPageEl = document.getElementById("bcPage");
    var viewDataTableEl = document.getElementById("viewDataTable");
    var viewPlaceholderEl = document.getElementById("viewPlaceholder");
    var phGroupBadgeEl = document.getElementById("phGroupBadge");
    var phTitleEl = document.getElementById("phTitle");
    var phDescEl = document.getElementById("phDesc");

    var currentDemoName = "DataTable";
    var currentGroupName = "Elements";
    var searchQuery = "";
    var activeRowEl = null;

    function selectDemo(groupTitle, item) {
        currentGroupName = groupTitle;
        currentDemoName = item.name;
        bcGroupEl.textContent = groupTitle;
        bcPageEl.textContent = item.name;

        if (item.name === "DataTable") {
            viewPlaceholderEl.classList.add("hidden");
            viewDataTableEl.classList.remove("hidden");
            requestLayoutSync();
        } else {
            viewDataTableEl.classList.add("hidden");
            viewPlaceholderEl.classList.remove("hidden");
            phGroupBadgeEl.textContent = groupTitle;
            phTitleEl.textContent = item.name;
            phDescEl.textContent = item.detail;
        }
        renderSidebar();
    }

    function renderSidebar() {
        var q = searchQuery.trim().toLowerCase();
        sidebarNavEl.innerHTML = "";
        activeRowEl = null;
        var totalMatches = 0;

        for (var g = 0; g < NAV_GROUPS.length; g++) {
            var grp = NAV_GROUPS[g];
            var grpMatch = q && grp.title.toLowerCase().indexOf(q) !== -1;
            var groupFrag = [];

            for (var s = 0; s < grp.sections.length; s++) {
                var sec = grp.sections[s];
                var items = [];
                for (var i = 0; i < sec.items.length; i++) {
                    var it = sec.items[i];
                    if (!q || grpMatch || it.name.toLowerCase().indexOf(q) !== -1 ||
                        (sec.sub && sec.sub.toLowerCase().indexOf(q) !== -1)) {
                        items.push(it);
                    }
                }
                if (items.length > 0) {
                    groupFrag.push({ sub: sec.sub, items: items });
                    totalMatches += items.length;
                }
            }

            if (groupFrag.length === 0) continue;

            var gTitle = document.createElement("div");
            gTitle.className = "nav-group-title";
            gTitle.textContent = grp.title;
            sidebarNavEl.appendChild(gTitle);

            for (var f = 0; f < groupFrag.length; f++) {
                var part = groupFrag[f];
                if (part.sub) {
                    var sTitle = document.createElement("div");
                    sTitle.className = "nav-sub-title";
                    sTitle.textContent = part.sub;
                    sidebarNavEl.appendChild(sTitle);
                }
                for (var k = 0; k < part.items.length; k++) {
                    (function (groupTitle, entry) {
                        var row = document.createElement("div");
                        var isActive = entry.name === currentDemoName;
                        row.className = isActive ? "nav-row active" : "nav-row";
                        row.innerHTML = (ICONS[entry.icon] || ICONS.table) +
                            '<span class="nav-label">' + entry.name + '</span>';
                        row.addEventListener("click", function () {
                            selectDemo(groupTitle, entry);
                        });
                        sidebarNavEl.appendChild(row);
                        if (isActive) activeRowEl = row;
                    })(grp.title, part.items[k]);
                }
            }
        }

        if (totalMatches === 0) {
            var emptyEl = document.createElement("div");
            emptyEl.className = "nav-empty";
            emptyEl.textContent = 'No demo matches "' + searchQuery.trim() + '"';
            sidebarNavEl.appendChild(emptyEl);
        }
    }

    function toggleSidebar() {
        var collapsed = sidebarEl.classList.toggle("collapsed");
        if (collapsed) {
            btnSidebarShow.classList.remove("hidden");
        } else {
            btnSidebarShow.classList.add("hidden");
        }
        requestLayoutSync();
    }

    btnSidebarHide.addEventListener("click", toggleSidebar);
    btnSidebarShow.addEventListener("click", toggleSidebar);

    document.getElementById("btnBackToTable").addEventListener("click", function () {
        for (var i = 0; i < NAV_GROUPS[1].sections.length; i++) {
            var sec = NAV_GROUPS[1].sections[i];
            for (var j = 0; j < sec.items.length; j++) {
                if (sec.items[j].name === "DataTable") {
                    selectDemo("Elements", sec.items[j]);
                    return;
                }
            }
        }
    });

    searchInputEl.addEventListener("focus", function () {
        searchShellEl.setAttribute("input-focused", "");
    });
    searchInputEl.addEventListener("blur", function () {
        searchShellEl.removeAttribute("input-focused");
    });
    searchInputEl.addEventListener("input", function () {
        searchQuery = searchInputEl.value || "";
        renderSidebar();
    });
    searchInputEl.addEventListener("keydown", function (e) {
        if (e.key === "Escape") {
            searchInputEl.value = "";
            searchQuery = "";
            renderSidebar();
            searchInputEl.blur();
        }
    });

    /* Settings Popup */
    var btnSettings = document.getElementById("btnSettings");
    var settingsPopup = document.getElementById("settingsPopup");
    var valTickRateEl = document.getElementById("valTickRate");
    var valThemeEl = document.getElementById("valTheme");
    var tickRates = [33, 16, 100];
    var tickRateIdx = 0;

    btnSettings.addEventListener("click", function () {
        btnSettings.popup(settingsPopup, { anchorAt: 9, popupAt: 3 });
    });

    document.getElementById("optTickRate").addEventListener("click", function () {
        tickRateIdx = (tickRateIdx + 1) % tickRates.length;
        TICK_MS = tickRates[tickRateIdx];
        valTickRateEl.textContent = TICK_MS + " ms";
        restartTickTimer();
    });

    document.getElementById("optTheme").addEventListener("click", function () {
        var isLight = document.body.classList.toggle("theme-light");
        if (isLight) {
            document.body.classList.remove("theme-dark");
            valThemeEl.textContent = "Light";
        } else {
            document.body.classList.add("theme-dark");
            valThemeEl.textContent = "Dark";
        }
        if (typeof scheduleGridPaint === "function") scheduleGridPaint();
    });

    /* ======================================================================
       3. DataTable 500,000 Rows x 60 Columns Financial Dataset
       ====================================================================== */
    var ROWS = 500000;
    var ROW_H = 28;
    var TICK_MS = 33;
    var INDICATORS = 39;

    var COUNTERS = [
        ["AAPL", "Apple", "US"],
        ["MSFT", "Microsoft", "US"],
        ["NVDA", "NVIDIA", "US"],
        ["TSLA", "Tesla", "US"],
        ["AMZN", "Amazon", "US"],
        ["GOOG", "Alphabet", "US"],
        ["META", "Meta", "US"],
        ["0700.HK", "Tencent", "HK"],
        ["9988.HK", "Alibaba", "HK"],
        ["3690.HK", "Meituan", "HK"],
        ["1810.HK", "Xiaomi", "HK"],
        ["600519.SH", "Moutai", "CN"],
        ["300750.SZ", "CATL", "CN"],
        ["D05.SI", "DBS", "SG"]
    ];

    var F = {
        price: 0, change: 1, percent: 2, volume: 3, turnover: 4,
        cap: 5, ttm: 6, bid: 7, bidVolume: 8, ask: 9,
        askVolume: 10, open: 11, prevClose: 12, high: 13, low: 14,
        shares: 15, ratio: 16, ranking: 17
    };
    var FIELDS = 18;

    // Scrollable columns (58 columns after the 2 fixed columns ID + Symbol = 60 total)
    var SCROLL_COLS = [
        { key: "name", title: "Name", width: 140, align: "left", tone: false },
        { key: "market", title: "Market", width: 72, align: "left", tone: false },
        { key: "price", title: "Price", width: 100, align: "right", tone: false },
        { key: "change", title: "Chg", width: 100, align: "right", tone: true },
        { key: "percent", title: "Chg%", width: 100, align: "right", tone: true },
        { key: "volume", title: "Volume", width: 105, align: "right", tone: false },
        { key: "turnover", title: "Turnover", width: 110, align: "right", tone: false },
        { key: "cap", title: "Market Cap", width: 110, align: "right", tone: false },
        { key: "ttm", title: "TTM", width: 110, align: "right", tone: false },
        { key: "bid", title: "Bid", width: 110, align: "right", tone: false },
        { key: "bidVolume", title: "Bid Vol", width: 110, align: "right", tone: false },
        { key: "ask", title: "Ask", width: 110, align: "right", tone: false },
        { key: "askVolume", title: "Ask Vol", width: 110, align: "right", tone: false },
        { key: "open", title: "Open", width: 110, align: "right", tone: false },
        { key: "prevClose", title: "Prev Close", width: 110, align: "right", tone: false },
        { key: "high", title: "High", width: 110, align: "right", tone: false },
        { key: "low", title: "Low", width: 110, align: "right", tone: false },
        { key: "ratio", title: "Bid/Ask", width: 110, align: "right", tone: false },
        { key: "ranking", title: "5m Ranking", width: 110, align: "right", tone: false }
    ];
    for (var ind = 1; ind <= INDICATORS; ind++) {
        SCROLL_COLS.push({
            key: "x" + ind,
            title: "Indicator " + ind,
            width: 110,
            align: "right",
            tone: true,
            indIndex: ind - 1
        });
    }

    // Precompute column X offsets
    var totalScrollWidth = 0;
    for (var ci = 0; ci < SCROLL_COLS.length; ci++) {
        SCROLL_COLS[ci].x = totalScrollWidth;
        totalScrollWidth += SCROLL_COLS[ci].width;
    }

    function compact(v) {
        var a = Math.abs(v);
        if (a >= 1e12) return (v / 1e12).toFixed(2) + "T";
        if (a >= 1e9) return (v / 1e9).toFixed(2) + "B";
        if (a >= 1e6) return (v / 1e6).toFixed(2) + "M";
        if (a >= 1e3) return (v / 1e3).toFixed(2) + "K";
        return v.toFixed(2);
    }

    function signed(v, digits, unit) {
        if (digits === undefined) digits = 2;
        if (unit === undefined) unit = "";
        return (v > 0 ? "+" : "") + v.toFixed(digits) + unit;
    }

    function hash(id, k) {
        var x = (Math.imul(id + 1, 0x9e3779b1) ^ Math.imul(k + 1, 0x85ebca6b)) >>> 0;
        x = Math.imul(x ^ (x >>> 16), 0x45d9f3b) >>> 0;
        x = Math.imul(x ^ (x >>> 16), 0x45d9f3b) >>> 0;
        return ((x ^ (x >>> 16)) >>> 0) / 4294967296;
    }

    function quote(n, r) {
        var percent = (r(0) - 0.5) * 0.2;
        var price = 5 + r(1) * 994;
        n[F.price] = price;
        n[F.percent] = percent;
        n[F.change] = price * percent;
        n[F.prevClose] = price - n[F.change];
        n[F.volume] = 1e4 + r(2) * 5e7;
        n[F.turnover] = n[F.volume] * price;
        n[F.cap] = price * n[F.shares];
        n[F.ttm] = 5 + r(3) * 75;
        n[F.bid] = price * (1 - r(4) * 0.01);
        n[F.bidVolume] = 100 + r(5) * 5e4;
        n[F.ask] = price * (1 + r(6) * 0.01);
        n[F.askVolume] = 100 + r(7) * 5e4;
        n[F.ratio] = n[F.bidVolume] / n[F.askVolume];
        n[F.high] = price * (1 + r(8) * 0.08);
        n[F.low] = price * (1 - r(9) * 0.08);
        n[F.ranking] = 1 + r(10) * 100;
    }

    var scratchQuote = new Float64Array(FIELDS);
    function fillOpening(id, target) {
        target[F.shares] = 1e8 + hash(id, 20) * 1e10;
        target[F.open] = 5 + hash(id, 21) * 994;
        var percent = (hash(id, 0) - 0.5) * 0.2;
        var price = 5 + hash(id, 1) * 994;
        target[F.price] = price;
        target[F.percent] = percent;
        target[F.change] = price * percent;
        target[F.prevClose] = price - target[F.change];
        target[F.volume] = 1e4 + hash(id, 2) * 5e7;
        target[F.turnover] = target[F.volume] * price;
        target[F.cap] = price * target[F.shares];
        target[F.ttm] = 5 + hash(id, 3) * 75;
        target[F.bid] = price * (1 - hash(id, 4) * 0.01);
        target[F.bidVolume] = 100 + hash(id, 5) * 5e4;
        target[F.ask] = price * (1 + hash(id, 6) * 0.01);
        target[F.askVolume] = 100 + hash(id, 7) * 5e4;
        target[F.ratio] = target[F.bidVolume] / target[F.askVolume];
        target[F.high] = price * (1 + hash(id, 8) * 0.08);
        target[F.low] = price * (1 - hash(id, 9) * 0.08);
        target[F.ranking] = 1 + hash(id, 10) * 100;
        return target;
    }

    // Live mutated quotes stored only for visible/recent rows
    var liveQuotes = new Map();

    /* ======================================================================
       4. Direct2D Immediate-Mode Virtualized DataTable Engine
       ====================================================================== */
    var HEADER_H = 32;
    var ID_COL_W = 90;
    var SYM_COL_W = 110;
    var FIXED_W = ID_COL_W + SYM_COL_W; // 200

    var dtBox = document.getElementById("dtBox");
    var dtCanvas = document.getElementById("dtCanvas");
    var dtVScroll = document.getElementById("dtVScroll");
    var dtVThumb = document.getElementById("dtVThumb");
    var dtHScroll = document.getElementById("dtHScroll");
    var dtHThumb = document.getElementById("dtHThumb");

    var selStatusEl = document.getElementById("selStatus");
    var rangeStatusEl = document.getElementById("rangeStatus");
    var metaStatusEl = document.getElementById("metaStatus");
    var pausedStatusEl = document.getElementById("pausedStatus");

    var state = {
        mode: "row",        // "row" | "cell"
        live: true,
        stripes: true,
        sortDir: "none",    // "none" | "asc" | "desc"
        scrollY: 0,         // pixels across [0, ROWS * ROW_H - bodyH]
        scrollX: 0,         // pixels across [0, totalScrollWidth - scrollW]
        canvasW: 1000,
        canvasH: 532,
        bodyH: 500,
        scrollW: 800,
        vTrackH: 532,
        hTrackW: 800,
        ticks: 0,
        selRow: -1,
        selCol: -1,         // -2 = ID, -1 = Symbol, >=0 = index in SCROLL_COLS
        hoverRow: -1
    };

    var ColorRGB = (typeof Graphics !== "undefined" && Graphics.Color && Graphics.Color.RGB)
        ? Graphics.Color.RGB
        : function (r, g, b) { return "rgb(" + r + "," + g + "," + b + ")"; };

    var PAL_DARK = {
        bg: ColorRGB(19, 19, 23),
        stripe: ColorRGB(23, 23, 28),
        hover: ColorRGB(30, 30, 38),
        rowSel: ColorRGB(28, 41, 61),
        cellSel: ColorRGB(34, 52, 77),
        cellSelBorder: ColorRGB(59, 130, 246),
        headerBg: ColorRGB(25, 25, 30),
        headerText: ColorRGB(142, 142, 152),
        headerHover: ColorRGB(34, 34, 42),
        headerBorder: ColorRGB(38, 38, 47),
        thBorder: ColorRGB(32, 32, 39),
        rowBorder: ColorRGB(28, 28, 34),
        cellBorder: ColorRGB(29, 29, 36),
        fixedDivider: ColorRGB(42, 42, 51),
        text: ColorRGB(228, 228, 231),
        muted: ColorRGB(161, 161, 170),
        up: ColorRGB(52, 211, 153),
        down: ColorRGB(248, 113, 113),
        accent: ColorRGB(163, 230, 53)
    };

    var PAL_LIGHT = {
        bg: ColorRGB(255, 255, 255),
        stripe: ColorRGB(250, 250, 250),
        hover: ColorRGB(244, 244, 245),
        rowSel: ColorRGB(219, 234, 254),
        cellSel: ColorRGB(191, 219, 254),
        cellSelBorder: ColorRGB(37, 99, 235),
        headerBg: ColorRGB(244, 244, 245),
        headerText: ColorRGB(82, 82, 91),
        headerHover: ColorRGB(232, 232, 236),
        headerBorder: ColorRGB(228, 228, 231),
        thBorder: ColorRGB(228, 228, 231),
        rowBorder: ColorRGB(240, 240, 242),
        cellBorder: ColorRGB(240, 240, 242),
        fixedDivider: ColorRGB(228, 228, 231),
        text: ColorRGB(24, 24, 27),
        muted: ColorRGB(113, 113, 122),
        up: ColorRGB(5, 150, 105),
        down: ColorRGB(220, 38, 38),
        accent: ColorRGB(101, 163, 13)
    };

    // Pre-built static Graphics.Text objects & per-slot text cache pool (eliminates per-frame DirectWrite re-layout)
    var thIdText = new Graphics.Text("ID", "dt-gtxt-th");
    var thSymText = new Graphics.Text("Symbol", "dt-gtxt-th");
    var sortAscText = new Graphics.Text("↑", "dt-gtxt-th");
    var sortDescText = new Graphics.Text("↓", "dt-gtxt-th");

    for (var hi = 0; hi < SCROLL_COLS.length; hi++) {
        SCROLL_COLS[hi].thText = new Graphics.Text(SCROLL_COLS[hi].title, "dt-gtxt-th");
    }
    var symTextCache = [];
    var mktTextCache = [];
    for (var ci2 = 0; ci2 < COUNTERS.length; ci2++) {
        symTextCache.push(new Graphics.Text(COUNTERS[ci2][0], "dt-gtxt-cell"));
        mktTextCache.push(new Graphics.Text(COUNTERS[ci2][2], "dt-gtxt-cell"));
    }

    var idSlotPool = [];
    var cellSlotPool = [];
    function getCachedIdText(rowSlot, str) {
        var slot = idSlotPool[rowSlot];
        if (!slot) {
            slot = { text: str, gt: new Graphics.Text(str, "dt-gtxt-cell") };
            idSlotPool[rowSlot] = slot;
        } else if (slot.text !== str) {
            slot.text = str;
            slot.gt.chars = str;
            var w = slot.gt.width();
            if (w && w[1] > 0) slot.gt.width(w[1]);
        }
        return slot.gt;
    }
    function getCachedCellText(rowSlot, colSlot, str) {
        var rowArr = cellSlotPool[rowSlot];
        if (!rowArr) {
            rowArr = [];
            cellSlotPool[rowSlot] = rowArr;
        }
        var slot = rowArr[colSlot];
        if (!slot) {
            slot = { text: str, gt: new Graphics.Text(str, "dt-gtxt-cell") };
            rowArr[colSlot] = slot;
        } else if (slot.text !== str) {
            slot.text = str;
            slot.gt.chars = str;
            var w = slot.gt.width();
            if (w && w[1] > 0) slot.gt.width(w[1]);
        }
        return slot.gt;
    }

    function getStockIdAt(rowIdx) {
        return state.sortDir === "desc" ? (ROWS - 1 - rowIdx) : rowIdx;
    }

    function getQuoteForId(id) {
        var q = liveQuotes.get(id);
        if (q) return q;
        return fillOpening(id, scratchQuote);
    }

    function formatScrollCell(colIdx, id, cEntry, q) {
        if (colIdx === 0) return { text: cEntry[1] + " " + (id + 1), tone: 0 };
        if (colIdx === 1) return { text: cEntry[2], tone: 0 };
        if (colIdx === 2) return { text: q[F.price].toFixed(2), tone: 0 };
        if (colIdx === 3) {
            var chg = q[F.change];
            return { text: signed(chg, 2, ""), tone: chg > 0 ? 1 : (chg < 0 ? -1 : 0) };
        }
        if (colIdx === 4) {
            var pct = q[F.percent] * 100;
            return { text: signed(pct, 2, "%"), tone: pct > 0 ? 1 : (pct < 0 ? -1 : 0) };
        }
        if (colIdx === 5) return { text: compact(q[F.volume]), tone: 0 };
        if (colIdx === 6) return { text: compact(q[F.turnover]), tone: 0 };
        if (colIdx === 7) return { text: compact(q[F.cap]), tone: 0 };
        if (colIdx === 8) return { text: q[F.ttm].toFixed(2), tone: 0 };
        if (colIdx === 9) return { text: q[F.bid].toFixed(2), tone: 0 };
        if (colIdx === 10) return { text: compact(q[F.bidVolume]), tone: 0 };
        if (colIdx === 11) return { text: q[F.ask].toFixed(2), tone: 0 };
        if (colIdx === 12) return { text: compact(q[F.askVolume]), tone: 0 };
        if (colIdx === 13) return { text: q[F.open].toFixed(2), tone: 0 };
        if (colIdx === 14) return { text: q[F.prevClose].toFixed(2), tone: 0 };
        if (colIdx === 15) return { text: q[F.high].toFixed(2), tone: 0 };
        if (colIdx === 16) return { text: q[F.low].toFixed(2), tone: 0 };
        if (colIdx === 17) return { text: q[F.ratio].toFixed(2), tone: 0 };
        if (colIdx === 18) return { text: q[F.ranking].toFixed(1), tone: 0 };

        var indIdx = SCROLL_COLS[colIdx].indIndex;
        var iv = q[F.percent] * 100 * (indIdx % 2 ? 1 : -1) * (0.25 + (indIdx % 7) * 0.2);
        return { text: signed(iv, 2, "%"), tone: iv > 0 ? 1 : (iv < 0 ? -1 : 0) };
    }

    function handleCellSelect(rowIdx, colIdx) {
        if (state.mode === "row") {
            state.selRow = rowIdx;
            state.selCol = -100;
        } else {
            state.selRow = rowIdx;
            state.selCol = colIdx;
        }
        updateSelectionText();
        scheduleGridPaint();
    }

    function updateSelectionText() {
        if (state.selRow < 0) {
            selStatusEl.textContent = "Nothing selected";
            selStatusEl.classList.remove("has-sel");
            return;
        }
        selStatusEl.classList.add("has-sel");
        if (state.mode === "row") {
            selStatusEl.textContent = "Row " + fmtInt(state.selRow + 1);
        } else {
            var colName = state.selCol === -2 ? "ID" :
                          state.selCol === -1 ? "Symbol" :
                          SCROLL_COLS[state.selCol].title;
            selStatusEl.textContent = "Cell row " + fmtInt(state.selRow + 1) + ", " + colName;
        }
    }

    function findColAtX(x) {
        var lo = 0, hi = SCROLL_COLS.length - 1;
        while (lo < hi) {
            var mid = (lo + hi) >> 1;
            if (SCROLL_COLS[mid].x + SCROLL_COLS[mid].width <= x) lo = mid + 1;
            else hi = mid;
        }
        return lo;
    }

    function clampScroll() {
        var maxY = Math.max(0, ROWS * ROW_H - state.bodyH);
        if (state.scrollY < 0) state.scrollY = 0;
        if (state.scrollY > maxY) state.scrollY = maxY;

        var maxX = Math.max(0, totalScrollWidth - state.scrollW);
        if (state.scrollX < 0) state.scrollX = 0;
        if (state.scrollX > maxX) state.scrollX = maxX;
    }

    function measureViewport() {
        var cRect = dtCanvas.getBoundingClientRect();
        var cw = Math.max(cRect.width || 0, dtCanvas.offsetWidth || 0);
        var ch = Math.max(cRect.height || 0, dtCanvas.offsetHeight || 0);
        if (cw > 40) {
            state.canvasW = cw;
            state.scrollW = Math.max(20, cw - FIXED_W);
        }
        if (ch > 40) {
            state.canvasH = ch;
            state.bodyH = Math.max(20, ch - HEADER_H);
        }
        var vh = dtVScroll.offsetHeight;
        if (vh > 20) state.vTrackH = vh;
        var hw = dtHScroll.offsetWidth;
        if (hw > 20) state.hTrackW = hw;
        clampScroll();
    }

    var lastVThumbTop = -1, lastVThumbH = -1;
    var lastHThumbLeft = -1, lastHThumbW = -1;

    function updateScrollbars() {
        // Pure arithmetic using cached vTrackH / hTrackW (zero forced layout reflow)
        var vTrackH = state.vTrackH || state.canvasH;
        var totalH = ROWS * ROW_H;
        var thumbH, top;
        if (totalH <= state.bodyH || vTrackH <= 0) {
            thumbH = vTrackH;
            top = 0;
        } else {
            thumbH = Math.max(28, Math.round((state.bodyH / totalH) * vTrackH));
            var maxScrollY = totalH - state.bodyH;
            var maxTop = Math.max(0, vTrackH - thumbH);
            top = maxScrollY > 0 ? Math.round((state.scrollY / maxScrollY) * maxTop) : 0;
        }
        if (thumbH !== lastVThumbH) {
            lastVThumbH = thumbH;
            dtVThumb.style.height = thumbH + "px";
        }
        if (top !== lastVThumbTop) {
            lastVThumbTop = top;
            dtVThumb.style.top = top + "px";
        }

        var hTrackW = state.hTrackW || state.scrollW;
        var hThumbW, left;
        if (totalScrollWidth <= state.scrollW || hTrackW <= 0) {
            hThumbW = hTrackW;
            left = 0;
        } else {
            hThumbW = Math.max(36, Math.round((state.scrollW / totalScrollWidth) * hTrackW));
            var maxScrollX = totalScrollWidth - state.scrollW;
            var maxLeft = Math.max(0, hTrackW - hThumbW);
            left = maxScrollX > 0 ? Math.round((state.scrollX / maxScrollX) * maxLeft) : 0;
        }
        if (hThumbW !== lastHThumbW) {
            lastHThumbW = hThumbW;
            dtHThumb.style.width = hThumbW + "px";
        }
        if (left !== lastHThumbLeft) {
            lastHThumbLeft = left;
            dtHThumb.style.left = left + "px";
        }
    }

    var lastRangeStr = "";
    var lastMetaStr = "";
    function updateStatusBar(firstRow) {
        var endRow = Math.min(ROWS, Math.max(firstRow + 1, Math.floor((state.scrollY + state.bodyH - 1) / ROW_H) + 1));
        var rStr = "rows " + fmtInt(firstRow + 1) + "–" + fmtInt(endRow) + " of " + fmtInt(ROWS);
        if (rStr !== lastRangeStr) {
            lastRangeStr = rStr;
            rangeStatusEl.textContent = rStr;
        }
        var mStr = "60 columns · tick " + state.ticks;
        if (mStr !== lastMetaStr) {
            lastMetaStr = mStr;
            metaStatusEl.textContent = mStr;
        }
    }

    var paintQueued = false;
    function scheduleGridPaint() {
        clampScroll();
        updateScrollbars();
        if (paintQueued) return;
        paintQueued = true;
        requestAnimationFrame(function () {
            paintQueued = false;
            updateStatusBar(Math.floor(state.scrollY / ROW_H));
            dtCanvas.requestPaint();
        });
    }

    // Immediate-mode Direct2D grid painter (Painter's Order: zero pushLayer allocations)
    dtCanvas.paintContent = function (gfx) {
        var dim = this.state.box("dimension", "inner");
        var canvasW = dim[0];
        var canvasH = dim[1];
        if (canvasW <= 0 || canvasH <= 0) return;

        state.canvasW = canvasW;
        state.canvasH = canvasH;
        state.bodyH = Math.max(20, canvasH - HEADER_H);
        state.scrollW = Math.max(20, canvasW - FIXED_W);
        clampScroll();

        var pal = document.body.classList.contains("theme-light") ? PAL_LIGHT : PAL_DARK;

        var firstRow = Math.floor(state.scrollY / ROW_H);
        var fracY = state.scrollY - firstRow * ROW_H;
        var visRowCount = Math.min(ROWS - firstRow, Math.ceil((state.bodyH + fracY) / ROW_H) + 1);
        if (visRowCount < 0) visRowCount = 0;

        var firstCol = findColAtX(state.scrollX);
        var lastCol = firstCol;
        var rightEdge = state.scrollX + state.scrollW;
        while (lastCol + 1 < SCROLL_COLS.length && SCROLL_COLS[lastCol + 1].x < rightEdge) {
            lastCol++;
        }

        // Prune off-screen live quotes
        if (liveQuotes.size > 200) {
            liveQuotes.forEach(function (_, qid) {
                var at = state.sortDir === "desc" ? (ROWS - 1 - qid) : qid;
                if (at < firstRow - 40 || at > firstRow + visRowCount + 40) {
                    liveQuotes.delete(qid);
                }
            });
        }

        var scrollAreaW = Math.max(0, canvasW - FIXED_W);

        // 1. Scrollable Body (drawn first; left overflow is covered by opaque Fixed pane, top overflow by Header)
        if (scrollAreaW > 0 && state.bodyH > 0) {
            for (var r = 0; r < visRowCount; r++) {
                var rowIdx = firstRow + r;
                if (rowIdx >= ROWS) break;
                var rowY = HEADER_H + r * ROW_H - fracY;
                var isRowSel = (state.mode === "row" && state.selRow === rowIdx);
                var isHover = (state.hoverRow === rowIdx);
                var isStripe = (state.stripes && (rowIdx & 1) === 1);

                gfx.fillStyle = isRowSel ? pal.rowSel : (isHover ? pal.hover : (isStripe ? pal.stripe : pal.bg));
                gfx.fillRect(FIXED_W, rowY, scrollAreaW, ROW_H);

                var stockId = getStockIdAt(rowIdx);
                var counterIdx = stockId % COUNTERS.length;
                var cEntry = COUNTERS[counterIdx];
                var q = getQuoteForId(stockId);
                var midY = rowY + ROW_H * 0.5;

                for (var c = firstCol; c <= lastCol; c++) {
                    var col = SCROLL_COLS[c];
                    var cellX = FIXED_W + col.x - state.scrollX;

                    if (state.mode === "cell" && state.selRow === rowIdx && state.selCol === c) {
                        gfx.fillStyle = pal.cellSel;
                        gfx.fillRect(cellX, rowY, col.width, ROW_H - 1);
                        gfx.strokeStyle = pal.cellSelBorder;
                        gfx.lineWidth = 1;
                        gfx.strokeRect(cellX + 0.5, rowY + 0.5, col.width - 1, ROW_H - 2);
                    }

                    if (c === 1) {
                        gfx.draw(mktTextCache[counterIdx], { x: cellX + 10, y: midY, alignment: 4, fill: pal.muted });
                    } else {
                        var formatted = formatScrollCell(c, stockId, cEntry, q);
                        var cellGt = getCachedCellText(r, c - firstCol, formatted.text);
                        var textFill = formatted.tone > 0 ? pal.up : (formatted.tone < 0 ? pal.down : pal.text);
                        if (col.align === "right") {
                            gfx.draw(cellGt, { x: cellX + col.width - 10, y: midY, alignment: 6, fill: textFill });
                        } else {
                            gfx.draw(cellGt, { x: cellX + 10, y: midY, alignment: 4, fill: textFill });
                        }
                    }

                    gfx.fillStyle = pal.cellBorder;
                    gfx.fillRect(cellX + col.width - 1, rowY, 1, ROW_H);
                }

                gfx.fillStyle = pal.rowBorder;
                gfx.fillRect(FIXED_W, rowY + ROW_H - 1, scrollAreaW, 1);
            }
        }

        // 2. Scrollable Header (drawn over scrollable body top edge)
        if (scrollAreaW > 0) {
            gfx.fillStyle = pal.headerBg;
            gfx.fillRect(FIXED_W, 0, scrollAreaW, HEADER_H);

            var thMidY = HEADER_H * 0.5;
            for (var hc = firstCol; hc <= lastCol; hc++) {
                var hCol = SCROLL_COLS[hc];
                var hx = FIXED_W + hCol.x - state.scrollX;
                if (hCol.align === "right") {
                    gfx.draw(hCol.thText, { x: hx + hCol.width - 10, y: thMidY, alignment: 6, fill: pal.headerText });
                } else {
                    gfx.draw(hCol.thText, { x: hx + 10, y: thMidY, alignment: 4, fill: pal.headerText });
                }
                gfx.fillStyle = pal.thBorder;
                gfx.fillRect(hx + hCol.width - 1, 0, 1, HEADER_H);
            }

            gfx.fillStyle = pal.headerBorder;
            gfx.fillRect(FIXED_W, HEADER_H - 1, scrollAreaW, 1);
        }

        // 3. Fixed Left Columns Body (opaque fill covers any left-scrolled partial column from step 1)
        if (state.bodyH > 0) {
            for (var fr = 0; fr < visRowCount; fr++) {
                var fRowIdx = firstRow + fr;
                if (fRowIdx >= ROWS) break;
                var fRowY = HEADER_H + fr * ROW_H - fracY;
                var fRowSel = (state.mode === "row" && state.selRow === fRowIdx);
                var fHover = (state.hoverRow === fRowIdx);
                var fStripe = (state.stripes && (fRowIdx & 1) === 1);

                gfx.fillStyle = fRowSel ? pal.rowSel : (fHover ? pal.hover : (fStripe ? pal.stripe : pal.bg));
                gfx.fillRect(0, fRowY, FIXED_W, ROW_H);

                if (state.mode === "cell" && state.selRow === fRowIdx) {
                    if (state.selCol === -2) {
                        gfx.fillStyle = pal.cellSel;
                        gfx.fillRect(0, fRowY, ID_COL_W, ROW_H - 1);
                        gfx.strokeStyle = pal.cellSelBorder;
                        gfx.lineWidth = 1;
                        gfx.strokeRect(0.5, fRowY + 0.5, ID_COL_W - 1, ROW_H - 2);
                    } else if (state.selCol === -1) {
                        gfx.fillStyle = pal.cellSel;
                        gfx.fillRect(ID_COL_W, fRowY, SYM_COL_W, ROW_H - 1);
                        gfx.strokeStyle = pal.cellSelBorder;
                        gfx.lineWidth = 1;
                        gfx.strokeRect(ID_COL_W + 0.5, fRowY + 0.5, SYM_COL_W - 1, ROW_H - 2);
                    }
                }

                var fStockId = getStockIdAt(fRowIdx);
                var fCounterIdx = fStockId % COUNTERS.length;
                var fMidY = fRowY + ROW_H * 0.5;

                gfx.draw(getCachedIdText(fr, String(fStockId + 1)), { x: ID_COL_W - 10, y: fMidY, alignment: 6, fill: pal.text });
                gfx.draw(symTextCache[fCounterIdx], { x: ID_COL_W + 10, y: fMidY, alignment: 4, fill: pal.text });

                gfx.fillStyle = pal.cellBorder;
                gfx.fillRect(ID_COL_W - 1, fRowY, 1, ROW_H);
                gfx.fillStyle = pal.rowBorder;
                gfx.fillRect(0, fRowY + ROW_H - 1, FIXED_W, 1);
            }
        }

        // 4. Fixed Left Header (ID + Symbol, covers top-left corner cleanly)
        gfx.fillStyle = pal.headerBg;
        gfx.fillRect(0, 0, FIXED_W, HEADER_H);
        var fThMidY = HEADER_H * 0.5;
        if (state.sortDir !== "none") {
            gfx.draw(thIdText, { x: ID_COL_W - 22, y: fThMidY, alignment: 6, fill: pal.headerText });
            gfx.draw(state.sortDir === "desc" ? sortDescText : sortAscText, { x: ID_COL_W - 10, y: fThMidY, alignment: 6, fill: pal.accent });
        } else {
            gfx.draw(thIdText, { x: ID_COL_W - 10, y: fThMidY, alignment: 6, fill: pal.headerText });
        }
        gfx.draw(thSymText, { x: ID_COL_W + 10, y: fThMidY, alignment: 4, fill: pal.headerText });

        gfx.fillStyle = pal.thBorder;
        gfx.fillRect(ID_COL_W - 1, 0, 1, HEADER_H);
        gfx.fillStyle = pal.headerBorder;
        gfx.fillRect(0, HEADER_H - 1, FIXED_W, 1);

        // Fixed pane right divider
        gfx.fillStyle = pal.fixedDivider;
        gfx.fillRect(FIXED_W - 1, 0, 1, canvasH);
    };

    // Canvas Hit-Testing (Click & Hover)
    dtCanvas.addEventListener("mousedown", function (e) {
        if (!isPrimaryBtn(e)) return;
        var x = e.x;
        var y = e.y;
        if (x === undefined || y === undefined) {
            var rect = dtCanvas.getBoundingClientRect();
            x = e.clientX - rect.left;
            y = e.clientY - rect.top;
        }
        if (y < HEADER_H) {
            if (x < ID_COL_W) {
                if (state.sortDir === "none") state.sortDir = "desc";
                else if (state.sortDir === "desc") state.sortDir = "asc";
                else state.sortDir = "none";
                liveQuotes.clear();
                scheduleGridPaint();
            }
            return;
        }
        var rowIdx = Math.floor((state.scrollY + (y - HEADER_H)) / ROW_H);
        if (rowIdx < 0 || rowIdx >= ROWS) return;
        var colIdx = x < ID_COL_W ? -2 : (x < FIXED_W ? -1 : findColAtX(state.scrollX + (x - FIXED_W)));
        handleCellSelect(rowIdx, colIdx);
        dtBox.focus();
    });

    dtCanvas.addEventListener("mousemove", function (e) {
        if (vDrag || hDrag) return;
        var y = e.y;
        if (y === undefined) {
            y = e.clientY - dtCanvas.getBoundingClientRect().top;
        }
        if (y < HEADER_H) {
            if (state.hoverRow !== -1) {
                state.hoverRow = -1;
                scheduleGridPaint();
            }
            return;
        }
        var rowIdx = Math.floor((state.scrollY + (y - HEADER_H)) / ROW_H);
        if (rowIdx < 0 || rowIdx >= ROWS) rowIdx = -1;
        if (state.hoverRow !== rowIdx) {
            state.hoverRow = rowIdx;
            scheduleGridPaint();
        }
    });

    dtCanvas.addEventListener("mouseleave", function () {
        if (state.hoverRow !== -1) {
            state.hoverRow = -1;
            scheduleGridPaint();
        }
    });

    var layoutQueued = false;
    function requestLayoutSync() {
        if (layoutQueued) return;
        layoutQueued = true;
        requestAnimationFrame(function () {
            layoutQueued = false;
            measureViewport();
            scheduleGridPaint();
        });
    }

    /* ======================================================================
       5. Scrolling, Dragging, Jumping & Sorting Interactions
       ====================================================================== */
    function scrollToRow(rowIdx) {
        var maxY = Math.max(0, ROWS * ROW_H - state.bodyH);
        var targetY = rowIdx * ROW_H - Math.floor(state.bodyH * 0.5);
        state.scrollY = Math.max(0, Math.min(maxY, targetY));
        scheduleGridPaint();
    }

    function scrollToColumn(colKey) {
        for (var i = 0; i < SCROLL_COLS.length; i++) {
            if (SCROLL_COLS[i].key === colKey) {
                var col = SCROLL_COLS[i];
                var targetX = col.x - Math.floor((state.scrollW - col.width) * 0.5);
                var maxX = Math.max(0, totalScrollWidth - state.scrollW);
                state.scrollX = Math.max(0, Math.min(maxX, targetX));
                scheduleGridPaint();
                return;
            }
        }
    }

    function onTableWheel(e) {
        var dy = 0;
        var dx = 0;
        if (e.deltaY !== undefined) dy = e.deltaY;
        else if (e.wheelDelta !== undefined) dy = -e.wheelDelta;
        if (e.deltaX !== undefined) dx = e.deltaX;

        if (Math.abs(dy) > 0 && Math.abs(dy) < 10) dy *= 40;
        if (Math.abs(dx) > 0 && Math.abs(dx) < 10) dx *= 40;
        if (e.shiftKey && dx === 0) {
            dx = dy;
            dy = 0;
        }

        if (dy !== 0) state.scrollY += dy * 0.9;
        if (dx !== 0) state.scrollX += dx * 0.9;
        scheduleGridPaint();
        e.preventDefault();
    }

    dtBox.addEventListener("wheel", onTableWheel);
    dtBox.addEventListener("mousewheel", onTableWheel);

    // Custom vertical scrollbar drag & track click (rAF-coalesced, strict capture, no duplicate listener)
    var vDrag = null;
    function endVDrag() {
        if (!vDrag) return;
        vDrag = null;
        dtVThumb.classList.remove("dragging");
        if (dtVScroll.state && typeof dtVScroll.state.capture === "function") dtVScroll.state.capture(false);
    }

    dtVScroll.addEventListener("mousedown", function (e) {
        if (!isPrimaryBtn(e)) return;
        var rect = dtVScroll.getBoundingClientRect();
        var thumbRect = dtVThumb.getBoundingClientRect();
        var vTrackH = rect.height;
        var thumbH = thumbRect.height;
        var maxTop = Math.max(1, vTrackH - thumbH);
        var maxScrollY = Math.max(0, ROWS * ROW_H - state.bodyH);
        state.vTrackH = vTrackH;

        if (e.target === dtVThumb) {
            vDrag = { startY: e.clientY, startTop: thumbRect.top - rect.top, maxTop: maxTop, maxScrollY: maxScrollY };
        } else {
            var clickTop = Math.max(0, Math.min(maxTop, e.clientY - rect.top - thumbH * 0.5));
            state.scrollY = (clickTop / maxTop) * maxScrollY;
            scheduleGridPaint();
            vDrag = { startY: e.clientY, startTop: clickTop, maxTop: maxTop, maxScrollY: maxScrollY };
        }
        dtVThumb.classList.add("dragging");
        if (dtVScroll.state && typeof dtVScroll.state.capture === "function") dtVScroll.state.capture("strict");
        e.preventDefault();
    });

    dtVScroll.addEventListener("mousemove", function (e) {
        if (!vDrag) return;
        var nextTop = Math.max(0, Math.min(vDrag.maxTop, vDrag.startTop + (e.clientY - vDrag.startY)));
        state.scrollY = (nextTop / vDrag.maxTop) * vDrag.maxScrollY;
        scheduleGridPaint();
    });
    dtVScroll.addEventListener("mouseup", endVDrag);

    // Custom horizontal scrollbar drag & track click
    var hDrag = null;
    function endHDrag() {
        if (!hDrag) return;
        hDrag = null;
        dtHThumb.classList.remove("dragging");
        if (dtHScroll.state && typeof dtHScroll.state.capture === "function") dtHScroll.state.capture(false);
    }

    dtHScroll.addEventListener("mousedown", function (e) {
        if (!isPrimaryBtn(e)) return;
        var rect = dtHScroll.getBoundingClientRect();
        var thumbRect = dtHThumb.getBoundingClientRect();
        var hTrackW = rect.width;
        var thumbW = thumbRect.width;
        var maxLeft = Math.max(1, hTrackW - thumbW);
        var maxScrollX = Math.max(0, totalScrollWidth - state.scrollW);
        state.hTrackW = hTrackW;

        if (e.target === dtHThumb) {
            hDrag = { startX: e.clientX, startLeft: thumbRect.left - rect.left, maxLeft: maxLeft, maxScrollX: maxScrollX };
        } else {
            var clickLeft = Math.max(0, Math.min(maxLeft, e.clientX - rect.left - thumbW * 0.5));
            state.scrollX = (clickLeft / maxLeft) * maxScrollX;
            scheduleGridPaint();
            hDrag = { startX: e.clientX, startLeft: clickLeft, maxLeft: maxLeft, maxScrollX: maxScrollX };
        }
        dtHThumb.classList.add("dragging");
        if (dtHScroll.state && typeof dtHScroll.state.capture === "function") dtHScroll.state.capture("strict");
        e.preventDefault();
    });

    dtHScroll.addEventListener("mousemove", function (e) {
        if (!hDrag) return;
        var nextLeft = Math.max(0, Math.min(hDrag.maxLeft, hDrag.startLeft + (e.clientX - hDrag.startX)));
        state.scrollX = (nextLeft / hDrag.maxLeft) * hDrag.maxScrollX;
        scheduleGridPaint();
    });
    dtHScroll.addEventListener("mouseup", endHDrag);

    if (typeof Window !== "undefined" && Window.this && Window.this.on) {
        Window.this.on("activate", function (evt) {
            if (!evt.reason) {
                endVDrag();
                endHDrag();
            }
        });
    }

    // Keyboard navigation on table
    dtBox.addEventListener("keydown", function (e) {
        if (e.key === "ArrowDown") { state.scrollY += ROW_H; scheduleGridPaint(); e.preventDefault(); }
        else if (e.key === "ArrowUp") { state.scrollY -= ROW_H; scheduleGridPaint(); e.preventDefault(); }
        else if (e.key === "PageDown") { state.scrollY += state.bodyH - ROW_H; scheduleGridPaint(); e.preventDefault(); }
        else if (e.key === "PageUp") { state.scrollY -= state.bodyH - ROW_H; scheduleGridPaint(); e.preventDefault(); }
        else if (e.key === "Home") { state.scrollY = 0; scheduleGridPaint(); e.preventDefault(); }
        else if (e.key === "End") { state.scrollY = ROWS * ROW_H; scheduleGridPaint(); e.preventDefault(); }
    });

    // Global shortcuts Ctrl+K / Ctrl+B
    document.body.addEventListener("keydown", function (e) {
        if ((e.ctrlKey || e.metaKey) && (e.key === "k" || e.key === "K")) {
            if (sidebarEl.classList.contains("collapsed")) toggleSidebar();
            searchInputEl.focus();
            e.preventDefault();
        } else if ((e.ctrlKey || e.metaKey) && (e.key === "b" || e.key === "B")) {
            toggleSidebar();
            e.preventDefault();
        }
    });

    /* Toolbar Buttons */
    var segBtns = document.querySelectorAll("#modeSegmented .seg-btn");
    segBtns.forEach(function (btn) {
        btn.addEventListener("click", function () {
            segBtns.forEach(function (b) { b.classList.remove("active"); });
            btn.classList.add("active");
            state.mode = btn.getAttribute("data-mode");
            state.selRow = -1;
            state.selCol = -1;
            updateSelectionText();
            scheduleGridPaint();
        });
    });

    var btnLive = document.getElementById("btnLive");
    btnLive.addEventListener("click", function () {
        state.live = !state.live;
        btnLive.textContent = state.live ? "Live on" : "Live off";
        if (state.live) {
            btnLive.classList.add("active");
            pausedStatusEl.classList.add("hidden");
        } else {
            btnLive.classList.remove("active");
            pausedStatusEl.classList.remove("hidden");
        }
    });

    var btnStripes = document.getElementById("btnStripes");
    btnStripes.addEventListener("click", function () {
        state.stripes = !state.stripes;
        btnStripes.textContent = state.stripes ? "Stripes on" : "Stripes off";
        if (state.stripes) btnStripes.classList.add("active");
        else btnStripes.classList.remove("active");
        scheduleGridPaint();
    });

    document.getElementById("btnRow500k").addEventListener("click", function () {
        scrollToRow(499999);
    });

    document.getElementById("btnInd30").addEventListener("click", function () {
        scrollToColumn("x30");
    });

    /* ======================================================================
       6. Live 33ms Quote Ticks
       ====================================================================== */
    function stepLiveQuotes() {
        if (!state.live || currentDemoName !== "DataTable") return;

        var firstRow = Math.floor(state.scrollY / ROW_H);
        var visCount = Math.min(ROWS - firstRow, Math.ceil(state.bodyH / ROW_H) + 2);
        for (var i = 0; i < visCount; i++) {
            var rowIdx = firstRow + i;
            if ((rowIdx % (3 + Math.floor(Math.random() * 7))) !== 0) continue;
            var id = getStockIdAt(rowIdx);
            var n = liveQuotes.get(id);
            if (!n) {
                n = new Float64Array(FIELDS);
                fillOpening(id, n);
                liveQuotes.set(id, n);
            }
            quote(n, Math.random);
        }
        state.ticks++;
        scheduleGridPaint();
    }

    var tickTimer = null;
    function restartTickTimer() {
        if (tickTimer) clearInterval(tickTimer);
        tickTimer = setInterval(stepLiveQuotes, TICK_MS);
    }

    if (typeof Window !== "undefined" && Window.this && Window.this.on) {
        Window.this.on("size", requestLayoutSync);
    }
    if (dtBox && dtBox.on) {
        dtBox.on("sizechange", requestLayoutSync);
    }

    /* ======================================================================
       7. Initial Boot
       ====================================================================== */
    renderSidebar();
    requestAnimationFrame(function () {
        if (activeRowEl) {
            var navRect = sidebarNavEl.getBoundingClientRect();
            var rowRect = activeRowEl.getBoundingClientRect();
            var targetScroll = (rowRect.top - navRect.top) - navRect.height * 0.56;
            if (targetScroll > 0) sidebarNavEl.scrollTop = targetScroll;
        }
        measureViewport();
        scheduleGridPaint();
        restartTickTimer();
    });
    } catch (bootErr) {
        var el = document.getElementById("selStatus");
        if (el) el.textContent = "BOOT ERR: " + (bootErr && bootErr.message ? bootErr.message : bootErr);
    }
})();
