<?php
$logFile = __DIR__ . '/logs.json';
$idxFile = __DIR__ . '/logs.idx';

if ($_SERVER['REQUEST_METHOD'] !== 'POST') {
    http_response_code(405);
    exit('Method not allowed');
}

$start    = max(0, intval($_POST['start'] ?? 0));
$limit    = max(1, intval($_POST['limit'] ?? 100));
$query    = trim((string)($_POST['query'] ?? ''));
$MAX_LINE = 65536;

$idxHandle = fopen($idxFile, 'rb');
if (!$idxHandle) { http_response_code(500); exit('Impossible d\'ouvrir l\'index'); }

$logHandle = fopen($logFile, 'r');
if (!$logHandle) { fclose($idxHandle); http_response_code(500); exit('Impossible d\'ouvrir le fichier logs'); }

fseek($idxHandle, 0, SEEK_END);
$totalEntries = (int)(ftell($idxHandle) / 12);
rewind($idxHandle);

// Headers streaming
header('Content-Type: application/x-ndjson; charset=utf-8');
header('X-Accel-Buffering: no');
header('Cache-Control: no-cache');
ob_end_flush();

$sent = 0;

if ($query === '') {
    fseek($idxHandle, $start * 12, SEEK_SET);

    for ($i = 0; $i < $limit && ($start + $i) < $totalEntries; $i++) {
        $binData = fread($idxHandle, 12);
        if (strlen($binData) < 12) break;

        $parts  = unpack('Qoffset/Llen', $binData);
        $offset = $parts['offset'];
        $len    = $parts['len'];
        if ($len <= 0 || $len > $MAX_LINE || $offset < 0) continue;

        fseek($logHandle, $offset, SEEK_SET);
        $line = rtrim(fread($logHandle, $len), "\n");

        $decoded = json_decode($line, true);
        echo json_encode(['type' => 'row', 'data' => $decoded ?? ['line' => $line]], JSON_UNESCAPED_UNICODE) . "\n";
        flush();
        $sent++;
    }

    echo json_encode(['type' => 'done', 'sent' => $sent, 'total' => $totalEntries, 'start' => $start]) . "\n";

} else {
    $matched = 0;
    rewind($idxHandle);

    for ($i = 0; $i < $totalEntries; $i++) {
        $binData = fread($idxHandle, 12);
        if (strlen($binData) < 12) break;

        $parts  = unpack('Qoffset/Llen', $binData);
        $offset = $parts['offset'];
        $len    = $parts['len'];
        if ($len <= 0 || $len > $MAX_LINE || $offset < 0) continue;

        fseek($logHandle, $offset, SEEK_SET);
        $line = rtrim(fread($logHandle, $len), "\n");

        if (stripos($line, $query) !== false) {
            $matched++;

            if ($matched > $start && $sent < $limit) {
                $decoded = json_decode($line, true);
                echo json_encode(['type' => 'row', 'data' => $decoded ?? ['line' => $line]], JSON_UNESCAPED_UNICODE) . "\n";
                flush();
                $sent++;
            }

            if ($sent >= $limit) break;
        }
    }

    echo json_encode(['type' => 'done', 'sent' => $sent, 'start' => $start]) . "\n";
}

flush();
fclose($idxHandle);
fclose($logHandle);