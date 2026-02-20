<?php
$manifestFile = __DIR__ . '/../output/manifest.json';
$MAX_LINE     = 65536;

if ($_SERVER['REQUEST_METHOD'] !== 'POST') {
    http_response_code(405);
    exit('Method not allowed');
}

$start = max(0, intval($_POST['start'] ?? 0));
$limit = max(1, intval($_POST['limit'] ?? 100));
$query = trim((string)($_POST['query'] ?? ''));

/* ─── Charger le manifest ────────────────────────────────────────────────── */
if (!file_exists($manifestFile)) {
    http_response_code(500);
    exit('manifest.json introuvable');
}

$manifest = json_decode(file_get_contents($manifestFile), true);
if (!$manifest || empty($manifest['files'])) {
    http_response_code(500);
    exit('manifest.json invalide ou vide');
}

/* ─── Construire la liste des fichiers ───────────────────────────────────── */
$files        = [];
$totalEntries = 0;

foreach ($manifest['files'] as $f) {
    $jsonPath = __DIR__ . '/../output/' . basename($f['json']);
    $idxPath  = __DIR__ . '/../output/' . basename($f['idx']);
    if (!file_exists($jsonPath) || !file_exists($idxPath)) continue;

    $entries = (int)$f['entries'];
    $files[] = [
        'json'         => $jsonPath,
        'idx'          => $idxPath,
        'entries'      => $entries,
        'globalOffset' => $totalEntries,
    ];
    $totalEntries += $entries;
}

if (empty($files)) {
    http_response_code(500);
    exit('Aucun fichier valide trouvé');
}

/* ─── Headers streaming ──────────────────────────────────────────────────── */
header('Content-Type: application/x-ndjson; charset=utf-8');
header('X-Accel-Buffering: no');
header('Cache-Control: no-cache');
if (ob_get_level()) ob_end_flush();

/* ─── Helpers ────────────────────────────────────────────────────────────── */
function lp_find_file(array $files, int $globalIdx): ?array
{
    foreach (array_reverse($files) as $f) {
        if ($globalIdx >= $f['globalOffset']) return $f;
    }
    return null;
}

function lp_read_line(string $idxPath, string $jsonPath, int $localIdx, int $maxLine): ?string
{
    $fIdx = fopen($idxPath, 'rb');
    if (!$fIdx) return null;
    fseek($fIdx, $localIdx * 12, SEEK_SET);
    $bin = fread($fIdx, 12);
    fclose($fIdx);
    if (strlen($bin) < 12) return null;

    $p      = unpack('Qoffset/Llen', $bin);
    $offset = $p['offset'];
    $len    = $p['len'];
    if ($len <= 0 || $len > $maxLine || $offset < 0) return null;

    $fJson = fopen($jsonPath, 'r');
    if (!$fJson) return null;
    fseek($fJson, $offset, SEEK_SET);
    $line = rtrim(fread($fJson, $len), "\n");
    fclose($fJson);
    return $line;
}

function lp_emit(string $line): void
{
    $decoded = json_decode($line, true);
    echo json_encode(
        ['type' => 'row', 'data' => $decoded ?? ['line' => $line]],
        JSON_UNESCAPED_UNICODE
    ) . "\n";
    flush();
}

$sent = 0;

/* ─── Sans filtre : accès direct via .idx ────────────────────────────────── */
if ($query === '') {

    for ($i = 0; $i < $limit && ($start + $i) < $totalEntries; $i++) {
        $globalIdx = $start + $i;
        $f         = lp_find_file($files, $globalIdx);
        if (!$f) continue;

        $localIdx = $globalIdx - $f['globalOffset'];
        $line     = lp_read_line($f['idx'], $f['json'], $localIdx, $MAX_LINE);
        if ($line === null) continue;

        lp_emit($line);
        $sent++;
    }

    echo json_encode([
        'type'  => 'done',
        'sent'  => $sent,
        'total' => $totalEntries,
        'start' => $start,
    ]) . "\n";

/* ─── Avec filtre : grep streamé ligne par ligne ─────────────────────────── */
} else {

    $jsonPaths = implode(' ', array_map(fn($f) => escapeshellarg($f['json']), $files));
    $cmd       = "grep -ih " . escapeshellarg($query) . " $jsonPaths 2>/dev/null";

    $descriptors = [
        0 => ['pipe', 'r'],  // stdin
        1 => ['pipe', 'w'],  // stdout → on lit ici
        2 => ['pipe', 'w'],  // stderr → on ignore
    ];

    $proc = proc_open($cmd, $descriptors, $pipes);
    if (!$proc) {
        echo json_encode(['type' => 'done', 'sent' => 0, 'start' => $start]) . "\n";
        flush();
        exit;
    }

    fclose($pipes[0]); // pas besoin de stdin
    stream_set_blocking($pipes[1], false); // lecture non bloquante
    fclose($pipes[2]);

    $lineNum = 0;
    $buffer  = '';

    while (true) {
        $chunk = fread($pipes[1], 8192);

        if ($chunk === false || ($chunk === '' && feof($pipes[1]))) break;

        $buffer .= $chunk;
        $newline = strrpos($buffer, "\n");
        if ($newline === false) continue;

        // Traiter toutes les lignes complètes
        $complete = substr($buffer, 0, $newline + 1);
        $buffer   = substr($buffer, $newline + 1);

        foreach (explode("\n", rtrim($complete, "\n")) as $line) {
            if ($line === '') continue;

            $lineNum++;
            if ($lineNum <= $start) continue; // pagination

            lp_emit($line);
            $sent++;

            if ($sent >= $limit) goto done; // sortir proprement
        }
    }

    done:
    fclose($pipes[1]);
    proc_terminate($proc);
    proc_close($proc);

    echo json_encode([
        'type'  => 'done',
        'sent'  => $sent,
        'start' => $start,
    ]) . "\n";
}

flush();