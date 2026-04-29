/* ============================================================
   Simplified C Compiler  –  Frontend Script
   ============================================================ */

'use strict';

/* ---- Config ---- */
const API_URL = 'http://localhost:5000/compile';

/* ---- Demo source code ---- */
const DEMO_SOURCE = `// Simplified C Compiler Demo
// Covers: arithmetic, assignment, if-else, for, switch

int x = 10;
int y = 3 + 2;          // constant fold: 3+2 -> 5
int z = x + y;

if (x > y) {
    int result = x - y;
} else {
    int result = y - x;
}

int sum = 0;
for (int i = 0; i < 5; i++) {
    sum = sum + i;
}

int grade = 2;
switch (grade) {
    case 1:
        int g = 10;
        break;
    case 2:
        int g = 20;
        break;
    default:
        int g = 0;
        break;
}
`;

/* ---- DOM references ---- */
const editor        = document.getElementById('source-editor');
const lineNumbers   = document.getElementById('line-numbers');
const runBtn        = document.getElementById('run-btn');
const loadDemoBtn   = document.getElementById('load-demo-btn');
const clearBtn      = document.getElementById('clear-btn');
const loadingOverlay = document.getElementById('loading-overlay');
const errorBanner   = document.getElementById('error-banner');
const editorStatus  = document.getElementById('editor-status');
const outputTitle   = document.getElementById('output-title');
const outputMeta    = document.getElementById('output-meta');
const compileTimeEl = document.getElementById('compile-time-display');

const TAB_IDS = ['tokens', 'ast', 'semantic', 'tac', 'optimizer', 'assembly'];

/* ---- State ---- */
let currentTab    = 'tokens';
let compilerData  = null;

/* ============================================================
   Editor helpers
   ============================================================ */

function updateLineNumbers() {
    const lines = editor.value.split('\n').length;
    lineNumbers.textContent = Array.from({ length: lines }, (_, i) => i + 1).join('\n');
}

function syncScroll() {
    lineNumbers.scrollTop = editor.scrollTop;
}

editor.addEventListener('input',  updateLineNumbers);
editor.addEventListener('scroll', syncScroll);

editor.addEventListener('keydown', e => {
    /* Tab key → insert 4 spaces */
    if (e.key === 'Tab') {
        e.preventDefault();
        const s = editor.selectionStart, end = editor.selectionEnd;
        editor.value = editor.value.substring(0, s) + '    ' + editor.value.substring(end);
        editor.selectionStart = editor.selectionEnd = s + 4;
        updateLineNumbers();
    }
    /* Ctrl+Enter → compile */
    if ((e.ctrlKey || e.metaKey) && e.key === 'Enter') {
        e.preventDefault();
        compileSource();
    }
});

/* Update status bar with cursor position */
editor.addEventListener('keyup',   updateStatus);
editor.addEventListener('click',   updateStatus);
editor.addEventListener('selectionchange', updateStatus);

function updateStatus() {
    const text = editor.value.substring(0, editor.selectionStart);
    const lineNum  = text.split('\n').length;
    const charPos  = text.split('\n').pop().length + 1;
    const lines    = editor.value.split('\n').length;
    const chars    = editor.value.length;
    editorStatus.textContent = `Ln ${lineNum}, Col ${charPos}  |  ${lines} lines  |  ${chars} chars  |  Ctrl+Enter to compile`;
}

/* ============================================================
   Tab Management
   ============================================================ */

const TAB_LABELS = {
    tokens:    'Lexical Tokens',
    ast:       'Abstract Syntax Tree',
    semantic:  'Semantic Analysis',
    tac:       'Three-Address Code',
    optimizer: 'Optimization',
    assembly:  'Pseudo Assembly'
};

document.getElementById('phase-tabs').addEventListener('click', e => {
    const btn = e.target.closest('.tab-btn');
    if (!btn) return;
    switchTab(btn.dataset.tab);
});

function switchTab(id) {
    currentTab = id;
    document.querySelectorAll('.tab-btn').forEach(b => b.classList.toggle('active', b.dataset.tab === id));
    document.querySelectorAll('.tab-content').forEach(tc => tc.classList.toggle('active', tc.id === `tab-content-${id}`));
    outputTitle.textContent = TAB_LABELS[id] || id;
    if (compilerData) updateOutputMeta(id);
}

function updateOutputMeta(tab) {
    const d = compilerData;
    if (!d) { outputMeta.textContent = ''; return; }
    switch (tab) {
        case 'tokens':
            outputMeta.textContent = `${(d.tokens || []).length} tokens`;
            break;
        case 'ast':
            outputMeta.textContent = d.parser_errors?.length
                ? `${d.parser_errors.length} parse error(s)`
                : 'No parse errors';
            break;
        case 'semantic':
            const se = d.semantic_errors?.length || 0;
            outputMeta.textContent = se ? `${se} error(s)` : 'Clean ✓';
            break;
        case 'tac':
            outputMeta.textContent = `${(d.tac || []).length} instructions`;
            break;
        case 'optimizer':
            outputMeta.textContent = `${d.opt_log?.folds_applied || 0} optimization(s) applied`;
            break;
        case 'assembly':
            outputMeta.textContent = `${(d.assembly || []).length} lines`;
            break;
    }
}

/* ============================================================
   Compilation
   ============================================================ */

loadDemoBtn.addEventListener('click', () => {
    editor.value = DEMO_SOURCE;
    updateLineNumbers();
    updateStatus();
});

clearBtn.addEventListener('click', () => {
    editor.value = '';
    updateLineNumbers();
    updateStatus();
    clearOutputs();
});

runBtn.addEventListener('click', compileSource);

async function compileSource() {
    const source = editor.value.trim();
    if (!source) {
        showErrorBanner('Please enter some source code first.');
        return;
    }

    showLoading(true);
    hideErrorBanner();
    runBtn.disabled = true;

    const t0 = performance.now();
    let data;
    try {
        const response = await fetch(API_URL, {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ source })
        });
        data = await response.json();
    } catch (err) {
        showLoading(false);
        runBtn.disabled = false;
        showErrorBanner(`Connection error: ${err.message}\n\nMake sure server.py is running (python server.py).`);
        return;
    }

    const elapsed = (performance.now() - t0).toFixed(1);
    compileTimeEl.textContent = `Compiled in ${elapsed} ms`;

    showLoading(false);
    runBtn.disabled = false;

    if (data.error) {
        showErrorBanner(data.error);
        return;
    }

    compilerData = data;
    renderAll(data);
    updateTabDots(data);
    updateOutputMeta(currentTab);
}

/* ============================================================
   Rendering helpers
   ============================================================ */

function clearOutputs() {
    TAB_IDS.forEach(id => {
        document.getElementById(`tab-content-${id}`).innerHTML = emptyState('Hit ▶ Compile to see results');
    });
    outputMeta.textContent = '';
    compileTimeEl.textContent = '';
    compilerData = null;
    /* remove tab dots */
    document.querySelectorAll('.tab-dot').forEach(d => d.remove());
}

function emptyState(msg = 'No data') {
    return `<div class="empty-state"><div class="empty-icon">📭</div><p>${escHtml(msg)}</p></div>`;
}

function renderAll(d) {
    renderTokens(d);
    renderAST(d);
    renderSemantic(d);
    renderTAC(d.tac, 'tab-content-tac', 'Three-Address Code');
    renderOptimizer(d);
    renderAssembly(d);
}

/* ---- Tokens ---- */
function renderTokens(d) {
    const container = document.getElementById('tab-content-tokens');
    const tokens = d.tokens || [];
    if (!tokens.length) { container.innerHTML = emptyState('No tokens'); return; }

    const rows = tokens.map((t, i) => `
        <tr>
          <td style="color:var(--text-muted);font-size:.7rem">${i + 1}</td>
          <td><span class="tok-badge ${tokClass(t.type)}">${escHtml(t.type)}</span></td>
          <td style="color:var(--text-primary)">${escHtml(t.value)}</td>
          <td style="color:var(--text-muted)">${t.line}</td>
        </tr>`).join('');

    container.innerHTML = `
      <div class="token-table-wrap">
        <table class="token-table">
          <thead><tr>
            <th>#</th><th>Type</th><th>Value</th><th>Line</th>
          </tr></thead>
          <tbody>${rows}</tbody>
        </table>
      </div>
      ${errorList(d.lexer_errors, 'Lexer Errors')}`;
}

function tokClass(type) {
    if (/^KW_/.test(type))       return 'tok-kw';
    if (type === 'IDENTIFIER')   return 'tok-ident';
    if (/LITERAL/.test(type))    return 'tok-lit';
    if (type === 'EOF')          return 'tok-eof';
    if (type === 'UNKNOWN')      return 'tok-unknown';
    /* operators */
    const ops = ['PLUS','MINUS','STAR','SLASH','PERCENT','ASSIGN','EQ','NEQ','LT','LE','GT','GE',
                 'AND','OR','NOT','INC','DEC','PLUS_ASSIGN','MINUS_ASSIGN'];
    if (ops.includes(type))      return 'tok-op';
    return 'tok-punct';
}

/* ================================================================
   AST GRAPH VISUALIZER
   ================================================================ */

/* ---- Node category classifier ---- */
const AST_NODE_CLASS = {
    Program:       'ast-nb-program',
    VarDecl:       'ast-nb-decl',
    Assign:        'ast-nb-assign',
    If:            'ast-nb-control',
    For:           'ast-nb-control',
    Switch:        'ast-nb-control',
    Case:          'ast-nb-control',
    Default:       'ast-nb-control',
    Break:         'ast-nb-stmt',
    Return:        'ast-nb-stmt',
    Block:         'ast-nb-block',
    BinaryOp:      'ast-nb-expr',
    UnaryOp:       'ast-nb-expr',
    ExprStmt:      'ast-nb-stmt',
    Identifier:    'ast-nb-ident',
    IntLiteral:    'ast-nb-literal',
    FloatLiteral:  'ast-nb-literal',
    StringLiteral: 'ast-nb-literal',
};
const AST_NODE_COLOR = {
    'ast-nb-program': '#7c6df5',
    'ast-nb-control': '#fbbf24',
    'ast-nb-decl':    '#4ade80',
    'ast-nb-assign':  '#38bdf8',
    'ast-nb-expr':    '#f97316',
    'ast-nb-literal': '#f78c6c',
    'ast-nb-ident':   '#82aaff',
    'ast-nb-stmt':    '#a78bfa',
    'ast-nb-block':   '#14b8a6',
};

const AST_LEGEND_ITEMS = [
    ['Program',   '#7c6df5'],
    ['Control',   '#fbbf24'],
    ['Decl',      '#4ade80'],
    ['Assign',    '#38bdf8'],
    ['Expr/Op',   '#f97316'],
    ['Literal',   '#f78c6c'],
    ['Identifier','#82aaff'],
    ['Statement', '#a78bfa'],
    ['Block',     '#14b8a6'],
];

/* ---- Layout constants ---- */
const NODE_W  = 112;   // box width
const NODE_H  = 58;    // box height
const GAP_X   = 28;    // horizontal gap between siblings
const GAP_Y   = 72;    // vertical gap between levels

/* ---- Tooltip singleton ---- */
let _astTooltip = null;
function getTooltip() {
    if (!_astTooltip) {
        _astTooltip = document.createElement('div');
        _astTooltip.className = 'ast-tooltip';
        document.body.appendChild(_astTooltip);
    }
    return _astTooltip;
}
function showTooltip(node, x, y) {
    const tt = getTooltip();
    let html = `<div class="ast-tooltip-row"><span class="ast-tooltip-key">Type</span><span class="ast-tooltip-val">${escHtml(node.type)}</span></div>`;
    if (node.value)    html += `<div class="ast-tooltip-row"><span class="ast-tooltip-key">Value</span><span class="ast-tooltip-val">${escHtml(node.value)}</span></div>`;
    if (node.dataType) html += `<div class="ast-tooltip-row"><span class="ast-tooltip-key">DataType</span><span class="ast-tooltip-val">${escHtml(node.dataType)}</span></div>`;
    html += `<div class="ast-tooltip-row"><span class="ast-tooltip-key">Line</span><span class="ast-tooltip-val">${node.line}</span></div>`;
    if (node.children) html += `<div class="ast-tooltip-row"><span class="ast-tooltip-key">Children</span><span class="ast-tooltip-val">${node.children.length}</span></div>`;
    tt.innerHTML = html;
    tt.style.left = (x + 14) + 'px';
    tt.style.top  = (y - 10) + 'px';
    tt.classList.add('visible');
}
function hideTooltip() {
    const tt = getTooltip();
    tt.classList.remove('visible');
}

/* ---- Tree layout: compute subtree widths then assign x/y coords ---- */
function layoutTree(node, depth, x) {
    node._depth = depth;
    const children = (node.children || []).filter(Boolean);
    if (!children.length) {
        node._w = NODE_W + GAP_X;
        node._x = x + (NODE_W + GAP_X) / 2;
        node._y = depth * (NODE_H + GAP_Y);
        return node._w;
    }
    let totalW = 0;
    for (const c of children) {
        totalW += layoutTree(c, depth + 1, x + totalW);
    }
    node._w = totalW;
    node._x = x + totalW / 2;
    node._y = depth * (NODE_H + GAP_Y);
    return totalW;
}

function collectNodes(node, nodes, edges) {
    if (!node) return;
    nodes.push(node);
    for (const c of (node.children || []).filter(Boolean)) {
        edges.push({ from: node, to: c });
        collectNodes(c, nodes, edges);
    }
}

/* ---- Build the SVG + foreignObject graph ---- */
function renderAST(d) {
    const container = document.getElementById('tab-content-ast');
    if (!d.ast) { container.innerHTML = emptyState('No AST produced'); return; }

    /* ---- count total nodes ---- */
    let nodeTotal = 0;
    (function cnt(n){ if (!n) return; nodeTotal++; (n.children||[]).filter(Boolean).forEach(cnt); })(d.ast);

    /* ---- build HTML skeleton ---- */
    container.innerHTML = `
      <div class="ast-viz-wrap" id="ast-viz-wrap">
        <div class="ast-toolbar">
          <div class="ast-toolbar-group">
            <button class="ast-tb-btn" id="ast-zoom-in"  title="Zoom In">＋</button>
            <span   class="ast-zoom-label" id="ast-zoom-lbl">100%</span>
            <button class="ast-tb-btn" id="ast-zoom-out" title="Zoom Out">－</button>
          </div>
          <div class="ast-toolbar-sep"></div>
          <div class="ast-toolbar-group">
            <button class="ast-tb-btn" id="ast-fit"    title="Fit to screen">⊡ Fit</button>
            <button class="ast-tb-btn" id="ast-center" title="Reset view">⟲ Reset</button>
          </div>
          <div class="ast-toolbar-sep"></div>
          <div class="ast-toolbar-group">
            <span style="font-size:.72rem;color:var(--text-muted)">Nodes: <strong style="color:var(--accent)">${nodeTotal}</strong></span>
          </div>
          <div class="ast-toolbar-right" style="font-size:.68rem;color:var(--text-muted)">Scroll/drag to pan · Scroll+Ctrl to zoom</div>
        </div>
        <div class="ast-canvas-wrap" id="ast-canvas-wrap">
          <svg class="ast-svg" id="ast-svg" xmlns="http://www.w3.org/2000/svg">
            <defs>
              <marker id="arrowhead" markerWidth="6" markerHeight="6" refX="3" refY="3" orient="auto">
                <path d="M0,0 L6,3 L0,6 Z" fill="rgba(124,109,245,.5)"/>
              </marker>
            </defs>
            <g id="ast-svg-root"></g>
          </svg>
        </div>
        <div class="ast-legend" id="ast-legend">${
          AST_LEGEND_ITEMS.map(([label, color]) =>
            `<div class="ast-legend-item">
               <div class="ast-legend-dot" style="background:${color};border:1px solid ${color}"></div>
               <span>${label}</span>
             </div>`
          ).join('')
        }</div>
        ${errorList(d.parser_errors, 'Parser Errors')}
      </div>`;

    /* ---- layout ---- */
    layoutTree(d.ast, 0, 0);
    const nodes = [], edges = [];
    collectNodes(d.ast, nodes, edges);

    /* bounding box */
    const allX = nodes.map(n => n._x);
    const allY = nodes.map(n => n._y);
    const minX = Math.min(...allX) - NODE_W / 2 - 20;
    const minY = Math.min(...allY) - 20;
    const maxX = Math.max(...allX) + NODE_W / 2 + 20;
    const maxY = Math.max(...allY) + NODE_H + 20;
    const graphW = maxX - minX;
    const graphH = maxY - minY;

    const svgRoot = document.getElementById('ast-svg-root');

    /* ---- draw edges first (behind nodes) ---- */
    for (const { from, to } of edges) {
        const x1 = from._x - minX;
        const y1 = from._y - minY + NODE_H;
        const x2 = to._x   - minX;
        const y2 = to._y   - minY;
        const mx = (x1 + x2) / 2;
        const path = document.createElementNS('http://www.w3.org/2000/svg', 'path');
        path.setAttribute('class', 'ast-edge');
        path.setAttribute('d', `M${x1},${y1} C${x1},${mx} ${x2},${mx} ${x2},${y2}`);
        svgRoot.appendChild(path);
    }

    /* ---- draw nodes as foreignObject ---- */
    for (const node of nodes) {
        const nx = node._x - minX - NODE_W / 2;
        const ny = node._y - minY;
        const fo = document.createElementNS('http://www.w3.org/2000/svg', 'foreignObject');
        fo.setAttribute('x', nx);
        fo.setAttribute('y', ny);
        fo.setAttribute('width', NODE_W);
        fo.setAttribute('height', NODE_H);

        const cls = AST_NODE_CLASS[node.type] || 'ast-nb-stmt';
        const box = document.createElement('div');
        box.className = `ast-node-box ${cls}`;
        box.style.width  = NODE_W + 'px';
        box.style.height = NODE_H + 'px';
        box.style.boxSizing = 'border-box';
        box.style.justifyContent = 'center';

        const typeLabel = document.createElement('div');
        typeLabel.className = 'ast-nb-type-label';
        typeLabel.textContent = node.type;
        box.appendChild(typeLabel);

        if (node.value) {
            const vl = document.createElement('div');
            vl.className = 'ast-nb-value-label';
            vl.textContent = `"${node.value}"`;
            box.appendChild(vl);
        }
        if (node.dataType) {
            const dl = document.createElement('div');
            dl.className = 'ast-nb-dtype-label';
            dl.textContent = `[${node.dataType}]`;
            box.appendChild(dl);
        }
        const ll = document.createElement('div');
        ll.className = 'ast-nb-line-label';
        ll.textContent = `line ${node.line}`;
        box.appendChild(ll);

        /* Tooltip */
        box.addEventListener('mouseenter', e => {
            box.classList.add('hovered');
            showTooltip(node, e.clientX, e.clientY);
        });
        box.addEventListener('mousemove', e => showTooltip(node, e.clientX, e.clientY));
        box.addEventListener('mouseleave', () => {
            box.classList.remove('hovered');
            hideTooltip();
        });

        fo.appendChild(box);
        svgRoot.appendChild(fo);
    }

    /* ---- pan / zoom state ---- */
    const wrap = document.getElementById('ast-canvas-wrap');
    const svg  = document.getElementById('ast-svg');
    let scale = 1, tx = 0, ty = 0;
    let isPanning = false, startX = 0, startY = 0;

    function applyTransform() {
        svgRoot.setAttribute('transform', `translate(${tx},${ty}) scale(${scale})`);
        document.getElementById('ast-zoom-lbl').textContent = Math.round(scale * 100) + '%';
    }

    function fitGraph() {
        const rect = wrap.getBoundingClientRect();
        const scaleX = rect.width  / graphW;
        const scaleY = rect.height / graphH;
        scale = Math.min(scaleX, scaleY, 1) * 0.9;
        tx = (rect.width  - graphW * scale) / 2;
        ty = (rect.height - graphH * scale) / 2;
        applyTransform();
    }

    /* initial fit */
    requestAnimationFrame(fitGraph);

    /* toolbar buttons */
    document.getElementById('ast-zoom-in').addEventListener('click',  () => { scale = Math.min(scale * 1.2, 4); applyTransform(); });
    document.getElementById('ast-zoom-out').addEventListener('click', () => { scale = Math.max(scale / 1.2, .1); applyTransform(); });
    document.getElementById('ast-fit').addEventListener('click',    fitGraph);
    document.getElementById('ast-center').addEventListener('click', () => { scale = 1; tx = 0; ty = 0; applyTransform(); });

    /* mouse pan */
    wrap.addEventListener('mousedown', e => {
        if (e.button !== 0) return;
        isPanning = true;
        startX = e.clientX - tx;
        startY = e.clientY - ty;
        e.preventDefault();
    });
    window.addEventListener('mousemove', e => {
        if (!isPanning) return;
        tx = e.clientX - startX;
        ty = e.clientY - startY;
        applyTransform();
    });
    window.addEventListener('mouseup', () => { isPanning = false; });

    /* wheel zoom */
    wrap.addEventListener('wheel', e => {
        e.preventDefault();
        const rect = wrap.getBoundingClientRect();
        const mx = e.clientX - rect.left;
        const my = e.clientY - rect.top;
        const delta = e.deltaY > 0 ? 0.85 : 1.18;
        const newScale = Math.min(Math.max(scale * delta, .1), 4);
        tx = mx - (mx - tx) * (newScale / scale);
        ty = my - (my - ty) * (newScale / scale);
        scale = newScale;
        applyTransform();
    }, { passive: false });
}

/* ---- Semantic ---- */
function renderSemantic(d) {
    const container = document.getElementById('tab-content-semantic');
    const symbols = d.symbol_table || [];
    const errors  = d.semantic_errors || [];

    const symRows = symbols.map(s => `
        <tr>
          <td>${escHtml(s.name)}</td>
          <td><span class="sym-type-tag">${escHtml(s.type)}</span></td>
          <td style="color:var(--text-muted)">${s.scope}</td>
          <td style="color:var(--text-muted)">${s.line}</td>
        </tr>`).join('');

    const errHTML = errors.length
        ? errors.map(e => `<div class="err-item">⛔ ${escHtml(e)}</div>`).join('')
        : `<div class="success-badge">✅ No semantic errors detected</div>`;

    container.innerHTML = `
      <div class="sem-grid">
        <div class="sem-card sem-full">
          <div class="sem-card-header">🗂 Symbol Table <span style="color:var(--text-muted);font-weight:400">(${symbols.length} symbols)</span></div>
          <div class="sem-card-body">
            ${symbols.length ? `
              <table class="sym-table">
                <thead><tr><th>Name</th><th>Type</th><th>Scope</th><th>Line</th></tr></thead>
                <tbody>${symRows}</tbody>
              </table>` : '<p style="color:var(--text-muted);font-size:.82rem">No symbols declared</p>'}
          </div>
        </div>
        <div class="sem-card sem-full">
          <div class="sem-card-header">🔍 Semantic Errors</div>
          <div class="sem-card-body">
            <div class="err-list">${errHTML}</div>
          </div>
        </div>
      </div>`;
}

/* ---- TAC shared renderer ---- */
function renderTAC(entries, containerId, title) {
    const container = document.getElementById(containerId);
    if (!entries || !entries.length) { container.innerHTML = emptyState(`No ${title} generated`); return; }

    const rows = entries.map((e, i) => {
        const isLabel = e.op === 'LABEL';
        const isJmp   = e.op.startsWith('JMP');
        const isAssign= e.op === '=' || e.op === 'RETURN';
        let opClass = '';
        if (isLabel)  opClass = 'tac-label';
        else if (isJmp) opClass = 'tac-jmp';
        else if (isAssign) opClass = 'tac-assign';
        else opClass = 'tac-op';

        return `<tr>
          <td style="color:var(--text-muted);font-size:.7rem">${i + 1}</td>
          <td class="${opClass}">${escHtml(e.op)}</td>
          <td class="tac-arg">${escHtml(e.arg1)}</td>
          <td class="tac-arg">${escHtml(e.arg2)}</td>
          <td class="tac-result">${escHtml(e.result)}</td>
        </tr>`;
    }).join('');

    container.innerHTML = `
      <div class="tac-table-wrap">
        <table class="tac-table">
          <thead><tr><th>#</th><th>Op</th><th>Arg1</th><th>Arg2</th><th>Result</th></tr></thead>
          <tbody>${rows}</tbody>
        </table>
      </div>`;
}

/* ---- Optimizer ---- */
function renderOptimizer(d) {
    const container = document.getElementById('tab-content-optimizer');
    const log = d.opt_log || {};
    const logItems = log.log || [];
    const folds = log.folds_applied || 0;
    const origLen = (d.tac || []).length;
    const optLen  = (d.optimized_tac || []).length;
    const removed = origLen - optLen;

    const logHTML = logItems.length
        ? logItems.map(l => `<div class="opt-log-item"><span class="opt-log-icon">⚡</span><span>${escHtml(l)}</span></div>`).join('')
        : `<div class="success-badge" style="color:var(--text-secondary)">No optimizations applied — code was already optimal</div>`;

    container.innerHTML = `
      <div class="opt-stats">
        <div class="opt-stat-card">
          <span class="opt-stat-label">Folds Applied</span>
          <span class="opt-stat-value" style="color:var(--success)">${folds}</span>
        </div>
        <div class="opt-stat-card">
          <span class="opt-stat-label">TAC Before</span>
          <span class="opt-stat-value" style="color:var(--text-secondary)">${origLen}</span>
        </div>
        <div class="opt-stat-card">
          <span class="opt-stat-label">TAC After</span>
          <span class="opt-stat-value" style="color:var(--accent)">${optLen}</span>
        </div>
        <div class="opt-stat-card">
          <span class="opt-stat-label">Removed</span>
          <span class="opt-stat-value" style="color:${removed>0?'var(--success)':'var(--text-muted)'}">${removed}</span>
        </div>
      </div>
      <div class="sem-card" style="margin-top:.3rem">
        <div class="sem-card-header">⚡ Optimization Log</div>
        <div class="sem-card-body"><div class="opt-log-list">${logHTML}</div></div>
      </div>
      <div class="sem-card" style="margin-top:.3rem">
        <div class="sem-card-header">📋 Optimized TAC (${optLen} entries)</div>
        <div class="sem-card-body" style="padding:0">
          ${buildOptimizedTACTable(d.optimized_tac || [])}
        </div>
      </div>`;
}

function buildOptimizedTACTable(entries) {
    if (!entries.length) return '<p style="padding:.75rem .9rem;color:var(--text-muted)">Empty</p>';
    const rows = entries.map((e, i) => {
        const isLabel = e.op === 'LABEL';
        const isJmp   = e.op.startsWith('JMP');
        const opClass = isLabel ? 'tac-label' : isJmp ? 'tac-jmp' : e.op === '=' ? 'tac-assign' : 'tac-op';
        return `<tr><td style="color:var(--text-muted);font-size:.7rem;padding:.32rem .9rem">${i+1}</td>
          <td class="${opClass}" style="padding:.32rem .9rem">${escHtml(e.op)}</td>
          <td class="tac-arg" style="padding:.32rem .9rem">${escHtml(e.arg1)}</td>
          <td class="tac-arg" style="padding:.32rem .9rem">${escHtml(e.arg2)}</td>
          <td class="tac-result" style="padding:.32rem .9rem">${escHtml(e.result)}</td></tr>`;
    }).join('');
    return `<table class="tac-table" style="border:none"><thead><tr>
      <th>#</th><th>Op</th><th>Arg1</th><th>Arg2</th><th>Result</th>
    </tr></thead><tbody>${rows}</tbody></table>`;
}

/* ---- Assembly ---- */
function renderAssembly(d) {
    const container = document.getElementById('tab-content-assembly');
    const lines = d.assembly || [];
    if (!lines.length) { container.innerHTML = emptyState('No assembly generated'); return; }

    const linesHTML = lines.map((line, i) => {
        const trimmed = line.trim();
        const isLabel = trimmed.endsWith(':') && !trimmed.includes(' ');
        const isComment = trimmed.startsWith(';');

        let contentHTML;
        if (isLabel) {
            contentHTML = `<span class="asm-lbl">${escHtml(line)}</span>`;
        } else if (isComment) {
            contentHTML = `<span class="asm-cmt">${escHtml(line)}</span>`;
        } else {
            /* colorize mnemonic, registers, immediates */
            contentHTML = colorizeAsm(line);
        }
        return `<div class="asm-line">
            <span class="asm-lineno">${i + 1}</span>
            <span class="asm-text">${contentHTML}</span>
        </div>`;
    }).join('');

    container.innerHTML = `
      <div class="asm-wrap">
        <div class="asm-code">${linesHTML}</div>
      </div>`;
}

function colorizeAsm(line) {
    /* Split into: leading spaces, mnemonic, rest */
    const match = line.match(/^(\s*)(\S+)(.*)/);
    if (!match) return escHtml(line);
    const [, indent, mnem, rest] = match;

    const coloredRest = escHtml(rest)
        .replace(/\b(R\w+)\b/g, '<span class="asm-reg">$1</span>')
        .replace(/\b(-?\d+(?:\.\d+)?)\b/g, '<span class="asm-imm">$1</span>');

    return `${escHtml(indent)}<span class="asm-mnem">${escHtml(mnem)}</span>${coloredRest}`;
}

/* ---- Error list helper ---- */
function errorList(errors, title) {
    if (!errors || !errors.length) return '';
    const items = errors.map(e => `<div class="err-item">⛔ ${escHtml(e)}</div>`).join('');
    return `<div class="sem-card" style="margin-top:.5rem">
        <div class="sem-card-header">⚠ ${escHtml(title)} (${errors.length})</div>
        <div class="sem-card-body"><div class="err-list">${items}</div></div>
    </div>`;
}

/* ---- Tab status dots ---- */
function updateTabDots(d) {
    const tabStatus = {
        tokens:    (d.lexer_errors  || []).length ? 'err' : 'ok',
        ast:       (d.parser_errors || []).length ? 'err' : 'ok',
        semantic:  (d.semantic_errors || []).length ? 'err' : 'ok',
        tac:       (d.tac || []).length ? 'ok' : 'warn',
        optimizer: 'ok',
        assembly:  (d.assembly || []).length ? 'ok' : 'warn',
    };

    document.querySelectorAll('.tab-btn').forEach(btn => {
        const id = btn.dataset.tab;
        /* remove old dot */
        const old = btn.querySelector('.tab-dot');
        if (old) old.remove();

        const status = tabStatus[id] || 'ok';
        const dot = document.createElement('span');
        dot.className = `tab-dot dot-${status}`;
        btn.appendChild(dot);
        btn.classList.toggle('has-error', status === 'err');
    });
}

/* ============================================================
   UI Helpers
   ============================================================ */

function showLoading(on) {
    loadingOverlay.classList.toggle('hidden', !on);
}

function showErrorBanner(msg) {
    errorBanner.textContent = msg;
    errorBanner.classList.remove('hidden');
}

function hideErrorBanner() {
    errorBanner.classList.add('hidden');
}

function escHtml(str) {
    if (!str) return '';
    return String(str)
        .replace(/&/g, '&amp;')
        .replace(/</g, '&lt;')
        .replace(/>/g, '&gt;')
        .replace(/"/g, '&quot;');
}

/* ============================================================
   Initialization
   ============================================================ */

(function init() {
    /* Load demo by default */
    editor.value = DEMO_SOURCE;
    updateLineNumbers();
    updateStatus();

    /* Pre-fill all tab contents with empty states */
    clearOutputs();

    /* Restore from localStorage */
    const saved = localStorage.getItem('simplified_c_source');
    if (saved && saved.trim()) {
        editor.value = saved;
        updateLineNumbers();
        updateStatus();
    }

    /* auto-save */
    editor.addEventListener('input', () => {
        localStorage.setItem('simplified_c_source', editor.value);
    });
})();
