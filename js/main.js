const tbody = document.getElementById('tbody');
const searchInput = document.getElementById('search');
const status = document.getElementById('status');
const pagination = document.getElementById('pagination');

const ROW_HEIGHT = 22;
const PAGE_SIZE = 100;

let rowsCache = [];
let totalLoaded = 0;
let queryStr = '';
let loading = false;
let controller = null;
let currentPage = 0; // page de pagination (chaque page = PAGE_SIZE résultats)
let lastStartIndex = -1; // éviter les re-renders inutiles

// Render léger pendant le stream — juste append sans reconstruire tout le DOM
function appendStreamRows(from) {
    const pageOffset = currentPage * PAGE_SIZE;
    const frag = document.createDocumentFragment();

    for (let i = from; i < rowsCache.length; i++) {
        const entry = rowsCache[i];
        const tr = document.createElement('tr');
        tr.style.height = `${ROW_HEIGHT}px`;
        tr.dataset.idx = i;
        tr.innerHTML = `
            <td>${pageOffset + i + 1}</td>
            <td>${entry.date || ''}</td>
            <td>${entry.time || ''}</td>
            <td>${entry.srcip || ''}</td>
            <td>${entry.srcname || ''}</td>
            <td>${entry.dstip || ''}</td>
            <td>${entry.service || ''}</td>
            <td>${entry.action || ''}</td>
        `;
        tr.addEventListener('click', () => openDetail(rowsCache[i]));
        frag.appendChild(tr);
    }

    // Retirer l'ancien spacer bas s'il existe
    const lastRow = tbody.lastElementChild;
    if (lastRow && lastRow.dataset.spacer === 'bottom') tbody.removeChild(lastRow);

    tbody.appendChild(frag);

    // Remettre un spacer bas vide pour stabiliser la scrollbar
    const spacer = document.createElement('tr');
    spacer.dataset.spacer = 'bottom';
    spacer.style.height = '0px';
    spacer.innerHTML = '<td colspan="8"></td>';
    tbody.appendChild(spacer);
}

async function loadRows(start = 0) {
    if (loading) return;
    if (controller) controller.abort();
    controller = new AbortController();
    loading = true;
    lastStartIndex = -1;

    if (start === 0) {
        rowsCache = [];
        totalLoaded = 0;
        tbody.innerHTML = '';
        document.querySelector('.table-wrapper').scrollTop = 0;
    }

    status.textContent = 'Chargement...';

    const body = new FormData();
    body.append('query', queryStr);
    body.append('start', start);
    body.append('limit', PAGE_SIZE);

    try {
        const res = await fetch('api/search.php', {
            method: 'POST',
            body,
            signal: controller.signal
        });

        const reader = res.body.getReader();
        const decoder = new TextDecoder();
        let buffer = '';
        let lastAppend = 0; // index à partir duquel append les nouvelles lignes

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

                if (msg.type === 'row') {
                    rowsCache.push(msg.data);
                    totalLoaded++;

                    // Append toutes les 20 lignes sans toucher au scroll
                    if (totalLoaded % 20 === 0) {
                        appendStreamRows(lastAppend);
                        lastAppend = totalLoaded;
                        status.textContent = `Chargement... ${totalLoaded} ligne(s)`;
                    }

                } else if (msg.type === 'done') {
                    // Append le reste
                    appendStreamRows(lastAppend);
                    // Maintenant on bascule sur le virtual scroll propre
                    lastStartIndex = -1;
                    renderVirtual();
                    renderPagination(msg.start, msg.sent);
                    status.textContent = `${totalLoaded} ligne(s) — page ${currentPage + 1}`;
                }
            }
        }

    } catch (e) {
        if (e.name !== 'AbortError') status.textContent = 'Erreur réseau';
    } finally {
        loading = false;
    }
}

function renderVirtual() {
    const tableWrap = document.querySelector('.table-wrapper');
    const scrollTop = tableWrap.scrollTop;
    const startIndex = Math.floor(scrollTop / ROW_HEIGHT);
    const visibleRows = Math.ceil(tableWrap.clientHeight / ROW_HEIGHT) + 10;
    const endIndex = Math.min(startIndex + visibleRows, rowsCache.length);

    // Ne re-render que si la fenêtre visible a changé
    if (startIndex === lastStartIndex) return;
    lastStartIndex = startIndex;

    const frag = document.createDocumentFragment();

    // Spacer haut
    if (startIndex > 0) {
        const topSpacer = document.createElement('tr');
        topSpacer.style.height = `${startIndex * ROW_HEIGHT}px`;
        topSpacer.innerHTML = `<td colspan="8"></td>`;
        frag.appendChild(topSpacer);
    }

    // Lignes visibles
    const pageOffset = currentPage * PAGE_SIZE;
    for (let i = startIndex; i < endIndex; i++) {
        const entry = rowsCache[i];
        const tr = document.createElement('tr');
        tr.style.height = `${ROW_HEIGHT}px`;
        tr.innerHTML = `
            <td>${pageOffset + i + 1}</td>
            <td>${entry.date || ''}</td>
            <td>${entry.time || ''}</td>
            <td>${entry.srcip || ''}</td>
            <td>${entry.srcname || ''}</td>
            <td>${entry.dstip || ''}</td>
            <td>${entry.service || ''}</td>
            <td>${entry.action || ''}</td>
        `;
        tr.addEventListener('click', () => openDetail(rowsCache[i]));

        frag.appendChild(tr);
    }

    // Spacer bas — toujours présent
    const remaining = rowsCache.length - endIndex;
    const bottomSpacer = document.createElement('tr');
    bottomSpacer.style.height = `${Math.max(0, remaining) * ROW_HEIGHT}px`;
    bottomSpacer.innerHTML = '<td colspan="8"></td>';
    frag.appendChild(bottomSpacer);

    tbody.innerHTML = '';
    tbody.appendChild(frag);
}
// ── Detail panel ─────────────────────────────────────────────────────────────

const detailPanel = document.getElementById('detail-panel');
const detailOverlay = document.getElementById('detail-overlay');
const detailBody = document.getElementById('detail-body');
// Groupes et formatage pour le panneau détail
const FIELD_GROUPS = [
    { label: 'Horodatage',   keys: ['date','time','tz','eventtime','timestamp'] },
    { label: 'Identification', keys: ['logid','type','subtype','level','devname','devid','vd'] },
    { label: 'Source',        keys: ['srcip','srcname','srcport','srcintf','srcmac','srccountry','srchwvendor','devtype','osname','srcswversion'] },
    { label: 'Destination',   keys: ['dstip','dstport','dstintf','dstcountry','dstinetsvc'] },
    { label: 'Politique',     keys: ['action','service','policyid','policyname','proto','sessionid'] },
    { label: 'Utilisateur',   keys: ['user','authserver'] },
    { label: 'Application',   keys: ['app','appid','appcat','apprisk','hostname','msg'] },
    { label: 'Trafic',        keys: ['duration','sentbyte','rcvdbyte','sentpkt','rcvdpkt'] },
];

function formatValue(key, val) {
    if (val === undefined || val === null || val === '' || val === 0 || val === '0') return null;

    // timestamp numérique → date lisible
    if (key === 'timestamp' && !isNaN(Number(val))) {
        const t = Number(val) * 1000;
        try {
            const d = new Date(t);
            return d.toLocaleString();
        } catch (e) {
            return String(val);
        }
    }

    // Octets → lisible
    if (key === 'sentbyte' || key === 'rcvdbyte') {
        const n = parseInt(val);
        if (isNaN(n)) return val;
        if (n >= 1048576) return (n / 1048576).toFixed(2) + ' MB';
        if (n >= 1024)    return (n / 1024).toFixed(1) + ' KB';
        return n + ' B';
    }
    // Durée → secondes
    if (key === 'duration') return String(val) + ' s';
    // Proto → nom
    if (key === 'proto') {
        const protos = { 6: 'TCP', 17: 'UDP', 1: 'ICMP', 47: 'GRE', 50: 'ESP' };
        return protos[val] ? `${val} (${protos[val]})` : val;
    }
    // eventtime → tronquer
    if (key === 'eventtime') return String(val).substring(0, 16) + '…';

    return val;
}

function openDetail(entry) {
    detailBody.innerHTML = '';
    const frag = document.createDocumentFragment();

    // Header résumé
    const titleDiv = document.createElement('div');
    titleDiv.className = 'detail-entry-title';
    titleDiv.innerHTML = `
        <span class="det-host">${entry.srcname || entry.srcip || '—'}</span>
        <span class="det-arrow">→</span>
        <span class="det-host">${entry.dstinetsvc || entry.hostname || entry.dstip || '—'}</span>
        <span class="det-action ${(entry.action||'').replace('-','-')}">${entry.action || ''}</span>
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
            const row = document.createElement('div');
            // Si c'est le dernier élément et que le total est impair → pleine largeur
            const isLast = idx === rows.length - 1;
            const isOdd  = rows.length % 2 !== 0;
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


function renderPagination(start, sent) {
    pagination.innerHTML = '';

    if (currentPage > 0) {
        const prev = document.createElement('button');
        prev.textContent = '← Précédent';
        prev.onclick = async () => {
            if (loading) return; // bloquer si déjà en cours
            currentPage--;
            lastStartIndex = -1;
            await loadRows(currentPage * PAGE_SIZE);
        };
        pagination.appendChild(prev);
    }

    const info = document.createElement('span');
    info.textContent = `Page ${currentPage + 1}`;
    pagination.appendChild(info);

    if (sent >= PAGE_SIZE) {
        const next = document.createElement('button');
        next.textContent = 'Suivant →';
        next.onclick = async () => {
            if (loading) return; // bloquer si déjà en cours
            currentPage++;
            lastStartIndex = -1;
            await loadRows(currentPage * PAGE_SIZE);
        };
        pagination.appendChild(next);
    }
}


// Recherche — fix input vide
let debounceTimer = null;
searchInput.addEventListener('input', () => {
    clearTimeout(debounceTimer);
    debounceTimer = setTimeout(() => {
        currentPage = 0;
        queryStr = searchInput.value.trim(); // vide = rechargement normal sans filtre
        loadRows(0);
    }, 300);
});

// Scroll virtuel uniquement pour re-render, plus de chargement auto
document.querySelector('.table-wrapper').addEventListener('scroll', renderVirtual);

loadRows(0);