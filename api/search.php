$idxFile   = __DIR__ . '/logs.idx';
$filesFile = __DIR__ . '/logs.files';

// Charger la liste des fichiers sources
$sourceFiles = [];
foreach(file($filesFile, FILE_IGNORE_NEW_LINES | FILE_SKIP_EMPTY_LINES) as $line) {
    [$id, $path] = explode(':', $line, 2);
    $sourceFiles[(int)$id] = $path;
}

// Ouvrir les handles de fichiers à la demande (lazy)
$fileHandles = [];
function getHandle($fileId) use (&$fileHandles, $sourceFiles) {
    if(!isset($fileHandles[$fileId])) {
        $fileHandles[$fileId] = fopen($sourceFiles[$fileId], 'r');
    }
    return $fileHandles[$fileId];
}