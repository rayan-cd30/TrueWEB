const tbody       = document.getElementById('tbody');
const searchInput = document.getElementById('search');
const status      = document.getElementById('status');
const pagination  = document.getElementById('pagination');

const ROW_HEIGHT = 22;
const PAGE_SIZE  = 100;

let queryStr    = '';
let loading     = false;
let currentPage = 0;
let controller  = null;

// Cache des pages : { pageNum: { rows, hasNext } }
let pageCache   = {};
let prefetching = new Set();

/* ─── Fetch une page depuis le serveur ───────────────────────────────────── */
async function fetchPage(page, signal) {
    const rows  = [];
    const start = page * PAGE_SIZE;

    const body = new FormData();
    body.append('query', queryStr);
    body.append('start', start);
    body.append('limit', PAGE_SIZE);

    const res = await fetch('api/search.php', { method: 'POST', body, signal });

    const reader  = res.body.getReader();
    const decoder = new TextDecoder();
    let buffer    = '';

    while (true) {
        const { done, value } = await reader.read();
        if (done) break;

        buffer += decoder.decode(value, { stream: true });
        const lines = buffer.split('\n');
        buffer = lines.pop();

        for (const line of lines) {
            if (!line.trim()) continue;
            let msg;
            try { msg = JSON.parse(line); } catch { continue; }
            if (msg.type === 'row') rows.push(msg.data);
        }
    }

    return { rows, hasNext: rows.length >= PAGE_SIZE };
}

/* ─── Prefetch silencieux de la page suivante ────────────────────────────── */
async function prefetchPage(page) {
    if (pageCache[page] !== undefined) return;
    if (prefetching.has(page)) return;
    prefetching.add(page);
    try {
        const result = await fetchPage(page, null);
        pageCache[page] = result;
    } catch (e) {
        // silencieux
    } finally {
        prefetching.delete(page);
    }
}

/* ─── Afficher une page depuis le cache ──────────────────────────────────── */
function renderPage(page) {
    const cached = pageCache[page];
    if (!cached) return;

    const { rows, hasNext } = cached;
    const pageOffset = page * PAGE_SIZE;

    tbody.innerHTML = '';
    document.querySelector('.table-wrapper').scrollTop = 0;

    const frag = document.createDocumentFragment();
    rows.forEach((entry, i) => {
        const tr = document.createElement('tr');
        tr.style.height = `${ROW_HEIGHT}px`;
        tr.innerHTML = `
            <td>${pageOffset + i + 1}</td>
            <td>${entry.date    || ''}</td>
            <td>${entry.time    || ''}</td>
            <td>${entry.srcip   || ''}</td>
            <td>${entry.srcname || ''}</td>
            <td>${entry.dstip   || ''}</td>
            <td>${entry.service || ''}</td>
            <td>${entry.action  || ''}</td>
        `;
        tr.addEventListener('click', () => openDetail(entry));
        frag.appendChild(tr);
    });
    tbody.appendChild(frag);

    status.textContent = `${rows.length} ligne(s) — page ${page + 1}`;
    renderPagination(page, hasNext);

    // Prefetch la page suivante en arrière-plan
    if (hasNext) prefetchPage(page + 1);
}

/* ─── Aller à une page (cache ou fetch) ──────────────────────────────────── */
async function goToPage(page) {
    if (loading) return;
    currentPage = page;

    // Déjà en cache → instantané
    if (pageCache[page] !== undefined) {
        renderPage(page);
        return;
    }

    if (controller) controller.abort();
    controller = new AbortController();
    loading    = true;
    status.textContent = 'Chargement...';
    tbody.innerHTML    = '';

    try {
        const result = await fetchPage(page, controller.signal);
        pageCache[page] = result;
        renderPage(page);
    } catch (e) {
        if (e.name !== 'AbortError') status.textContent = 'Erreur réseau';
    } finally {
        loading = false;
    }
}

/* ─── Pagination ─────────────────────────────────────────────────────────── */
function renderPagination(page, hasNext) {
    pagination.innerHTML = '';

    if (page > 0) {
        const prev = document.createElement('button');
        prev.textContent = '← Précédent';
        prev.onclick = () => goToPage(page - 1);
        pagination.appendChild(prev);
    }

    const info = document.createElement('span');
    info.textContent = `Page ${page + 1}`;
    pagination.appendChild(info);

    if (hasNext) {
        const next = document.createElement('button');
        next.textContent = 'Suivant →';
        next.onclick = () => goToPage(page + 1);
        pagination.appendChild(next);
    }
}

/* ─── Recherche ──────────────────────────────────────────────────────────── */
let debounceTimer = null;
searchInput.addEventListener('input', () => {
    clearTimeout(debounceTimer);
    debounceTimer = setTimeout(() => {
        queryStr    = searchInput.value.trim();
        pageCache   = {};
        prefetching = new Set();
        currentPage = 0;
        goToPage(0);
    }, 300);
});

/* ─── Detail panel ───────────────────────────────────────────────────────── */
const detailPanel   = document.getElementById('detail-panel');
const detailOverlay = document.getElementById('detail-overlay');
const detailBody    = document.getElementById('detail-body');

const FIELD_GROUPS = [
    { label: 'Horodatage',     keys: ['syslog_time','date','time','tz','eventtime','timestamp'] },
    { label: 'Identification', keys: ['logid','type','subtype','level','devname','devid','vd'] },
    { label: 'Source',         keys: ['srcip','srcname','srcport','srcintf','srcmac','srccountry','srchwvendor','devtype','osname','srcswversion'] },
    { label: 'Destination',    keys: ['dstip','dstport','dstintf','dstcountry','dstinetsvc','dstregion','dstcity','dstreputation'] },
    { label: 'Politique',      keys: ['action','service','policyid','policyname','policytype','poluuid','proto','sessionid','trandisp'] },
    { label: 'Utilisateur',    keys: ['user','authserver'] },
    { label: 'Application',    keys: ['app','appid','appcat','apprisk','applist','hostname','msg'] },
    { label: 'Trafic',         keys: ['duration','sentbyte','rcvdbyte','sentpkt','rcvdpkt','sentdelta','rcvddelta'] },
];

function formatValue(key, val) {
    if (val === undefined || val === null || val === '' || val === 0 || val === '0') return null;
    if (key === 'timestamp' && !isNaN(Number(val))) {
        try { return new Date(Number(val) * 1000).toLocaleString(); } catch { return String(val); }
    }
    if (['sentbyte','rcvdbyte','sentdelta','rcvddelta'].includes(key)) {
        const n = parseInt(val);
        if (isNaN(n)) return val;
        if (n >= 1048576) return (n / 1048576).toFixed(2) + ' MB';
        if (n >= 1024)    return (n / 1024).toFixed(1) + ' KB';
        return n + ' B';
    }
    if (key === 'duration') return String(val) + ' s';
    if (key === 'proto') {
        const protos = { 6: 'TCP', 17: 'UDP', 1: 'ICMP', 47: 'GRE', 50: 'ESP' };
        return protos[val] ? `${val} (${protos[val]})` : val;
    }
    if (key === 'eventtime') return String(val).substring(0, 16) + '…';
    return val;
}

function openDetail(entry) {
    detailBody.innerHTML = '';
    const frag = document.createDocumentFragment();

    const titleDiv = document.createElement('div');
    titleDiv.className = 'detail-entry-title';
    titleDiv.innerHTML = `
        <span class="det-host">${entry.srcname || entry.srcip || '—'}</span>
        <span class="det-arrow">→</span>
        <span class="det-host">${entry.dstinetsvc || entry.hostname || entry.dstip || '—'}</span>
        <span class="det-action">${entry.action || ''}</span>
    `;
    frag.appendChild(titleDiv);

    for (const group of FIELD_GROUPS) {
        const rows = [];
        for (const key of group.keys) {
            const formatted = formatValue(key, entry[key]);
            if (formatted === null) continue;
            rows.push({ key, val: formatted });
        }
        if (rows.length === 0) continue;

        const section = document.createElement('div');
        section.className = 'detail-section';

        const title = document.createElement('div');
        title.className = 'detail-section-title';
        title.textContent = group.label;
        section.appendChild(title);

        const grid = document.createElement('div');
        grid.className = 'detail-grid';

        rows.forEach((r, idx) => {
            const isLast = idx === rows.length - 1;
            const isOdd  = rows.length % 2 !== 0;
            const row    = document.createElement('div');
            row.className = 'detail-row' + (isLast && isOdd ? ' full-width' : '');
            row.innerHTML = `
                <span class="detail-key">${r.key}</span>
                <span class="detail-val">${r.val}</span>
            `;
            grid.appendChild(row);
        });

        section.appendChild(grid);
        frag.appendChild(section);
    }

    detailBody.appendChild(frag);
    detailPanel.classList.add('open');
    detailOverlay.classList.add('open');
}

function closeDetail() {
    detailPanel.classList.remove('open');
    detailOverlay.classList.remove('open');
}

document.getElementById('detail-close').addEventListener('click', closeDetail);
detailOverlay.addEventListener('click', closeDetail);
document.addEventListener('keydown', e => {
    if (e.key === 'Escape') closeDetail();
});

/* ─── Init ───────────────────────────────────────────────────────────────── */
goToPage(0);