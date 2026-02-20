# API — Search Endpoint

Cette page documente l'endpoint utilisé par l'interface frontend pour rechercher et streamer
les résultats de logs.

Endpoint
--------

- URL: `POST /api/search.php`
- Contenu attendu: `multipart/form-data` (ou `application/x-www-form-urlencoded`) avec les champs suivants.

Paramètres
----------

- `query` (string) — chaîne de recherche à appliquer (peut être vide pour retourner tout).
- `start` (integer) — index de départ (offset) dans la liste de résultats (0 = début).
- `limit` (integer) — nombre maximum d'entrées à renvoyer (page size).

Comportement
------------

L'endpoint répond en mode streaming en renvoyant des lignes JSON séparées par des sauts de ligne
(NDJSON / newline-delimited JSON). Le client doit lire la réponse ligne-par-ligne et parser chaque
ligne en JSON.

Messages envoyés
----------------

Le serveur émet des objets JSON avec un champ `type` indiquant la nature du message. Les types
utilisés par le frontend courant sont :

- `row` — une ligne de résultat. Payload : `{ "type": "row", "data": { ... } }` où `data`
  contient l'objet d'une entrée de log (mêmes clés que le frontend attend).
- `done` — indique la fin du stream pour la requête courante. Payload : `{ "type": "done", "start": <requestedStart>, "sent": <rowsSent> }`.

Interprétation :

- Le client envoie `start` et `limit`. Le serveur renvoie successivement des messages `row` (0..N)
  puis un message `done` indiquant combien de lignes ont été envoyées (`sent`). Si `sent >= limit`
  il y a probablement d'autres résultats disponibles pour `start + sent`.

Exemples
--------

1) Exemple simple avec `curl` (streaming) :

```bash
curl -N -X POST \
  -F "query=error" \
  -F "start=0" \
  -F "limit=100" \
  http://localhost:8000/api/search.php
```

`-N` (ou `--no-buffer`) force `curl` à relayer le flux sans buffering.

2) Exemple `curl` + `jq` pour formater chaque message JSON :

```bash
curl -N -X POST -F "query=ssh" -F "start=0" -F "limit=100" http://localhost:8000/api/search.php \
  | jq -c .
```

3) Exemple minimal en JavaScript (fetch streaming) :

```js
const body = new FormData();
body.append('query', '');
body.append('start', 0);
body.append('limit', 100);

const res = await fetch('/api/search.php', { method: 'POST', body });
const reader = res.body.getReader();
const decoder = new TextDecoder();
let buffer = '';
while (true) {
  const { done, value } = await reader.read();
  if (done) break;
  buffer += decoder.decode(value, { stream: true });
  const lines = buffer.split('\n');
  buffer = lines.pop();
  for (const line of lines) {
    if (!line.trim()) continue;
    const msg = JSON.parse(line);
    if (msg.type === 'row') handleRow(msg.data);
    else if (msg.type === 'done') handleDone(msg.start, msg.sent);
  }
}
```

Erreurs et codes HTTP
---------------------

- Si la requête est invalide ou si une erreur serveur se produit, l'endpoint peut répondre avec
  un code HTTP 4xx/5xx. Le client doit vérifier `res.ok` avant d'essayer de lire le body en streaming.
- Le flux peut aussi inclure des lignes non-JSON (ex. logs ou messages de debug) — le client doit
  ignorer les lignes qui ne parsèrent pas en JSON.

Bonnes pratiques et recommandations
-----------------------------------

- Valider et limiter le paramètre `limit` côté serveur (ex: max 500) pour éviter des réponses trop
  volumineuses.
- Éviter d'exécuter la logique de recherche sans contrôle (sanitiser `query` si elle sert
  d'argument à un moteur externe).
- Supporter l'annulation côté client (AbortController) pour interrompre le streaming proprement.
- Considérer la mise en cache côté client pour les pages déjà consultées (ex: `start=0..99`).

Pagination
----------

Le modèle adopté est basé sur un offset `start`. Pour obtenir la page suivante augmenter `start`
de `sent` (la valeur fournie dans `done`). Exemple : si vous avez demandé `start=0, limit=100`
et reçu `sent=100`, pour la page suivante appelez `start=100, limit=100`.

Sécurité
--------

- Implémenter une limite de taux (rate limit) si l'API est exposée en production.
- S'assurer que l'API ne permet pas la lecture arbitraire de fichiers sur le système (vérifier
  chemins et accès à `output/`).

Évolution
---------

- Si vous souhaitez une documentation machine-consommable, je peux générer un schéma OpenAPI
  (yaml/json) décrivant cet endpoint et ses réponses NDJSON. Dites-moi si vous voulez que je
  l'ajoute.

Fichier lié
-----------

Voir aussi : `js/main.js` (implémentation client), `api/search.php` (implémentation serveur).
