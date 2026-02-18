<!DOCTYPE html>
<html lang="fr">

<head>
    <meta charset="UTF-8">
    <title>DISI - Logs</title>
    <link rel="stylesheet" href="css/index.css">
</head>

<div id="detail-panel" class="detail-panel">
    <div class="detail-header">
        <span class="detail-title">Détail de l'entrée</span>
        <button id="detail-close">✕</button>
    </div>
    <div id="detail-body" class="detail-body"></div>
</div>
<div id="detail-overlay" class="detail-overlay"></div>


<body>
    <div class="app">
        <main class="main">
            <div class="search-top">
                <div class="search-container">
                    <input type="text" id="search" placeholder="Rechercher...">
                </div>
                <div id="status"></div>
            </div>

            <div class="table-wrapper">
                <table class="logs-table">
                    <thead>
                        <tr>
                            <th>ID</th>
                            <th>Date</th>
                            <th>Time</th>
                            <th>Src IP</th>
                            <th>Src Name</th>
                            <th>Dst IP</th>
                            <th>Service</th>
                            <th>Action</th>
                        </tr>
                    </thead>
                    <tbody id="tbody"></tbody>
                </table>
            </div>

            <div id="pagination"></div>
        </main>
    </div>
    <script src="js/main.js"></script>
</body>

</html>