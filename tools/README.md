# Convert tools

Outils pour convertir et indexer des logs TrueNAS en fichiers consommables par l'interface web.

Objectif
--------
Ce dossier contient un petit programme en C (`log_parser`) qui lit un ou plusieurs fichiers de
logs bruts et produit dans `output/` :

- un fichier JSON par fichier d'entrée (`*.json`) où chaque entrée de log est sur une ligne JSON distincte ;
- un fichier d'index binaire (`*.idx`) permettant d'accéder rapidement à une entrée sans parser le JSON complet ;
- un `manifest.json` décrivant les sorties produites.

Build
-----
Pré-requis : `gcc`, `make`.

Depuis la racine du projet :

```bash
cd tools
make
```

Le binaire `log_parser` sera généré (voir `Makefile`).

Utilisation
-----------
Exemple d'exécution :

```bash
./log_parser /chemin/vers/log1.log /chemin/vers/log2.log
```

Le programme crée le répertoire `output/` (s'il n'existe pas) et y écrit les fichiers `*.json` et `*.idx` ainsi que `manifest.json`.

Format du fichier `.idx`
------------------------
Le `.idx` est un index binaire à lecture aléatoire. Chaque entrée occupe 12 octets (little-endian) :

- `offset` : uint64 (8 octets) — position en octets dans le fichier `.json` où commence la ligne JSON ;
- `length` : uint32 (4 octets) — longueur en octets de la ligne JSON correspondante.

Disposition (conceptuelle)

Le `.idx` contient des paires (offset,length) permettant de localiser précisément
la ligne JSON correspondante dans le fichier `.json` sans parcouri r tout le fichier.

Conceptuellement :

```
.idx (binaire)           .json (texte ligne par ligne)
-----------------        ------------------------------------
entry 0 -> (offset0,len0) -> bytes @ offset0 => { ... }\n
entry 1 -> (offset1,len1) -> bytes @ offset1 => { ... }\n
...                      ...
```

Chaque entrée `.idx` = 12 octets little-endian : 8 octets `uint64 offset`, 4 octets `uint32 length`.

Lire l'entrée N (exemple Python)
---------------------------------
Voici un exemple minimal en Python pour lire l'entrée N à partir de `output.idx` et `output.json` :

```python
import struct

def read_entry(idx_path, json_path, n):
    with open(idx_path, 'rb') as fidx:
        fidx.seek(n * 12)
        data = fidx.read(12)
        offset, length = struct.unpack('<QI', data)

    with open(json_path, 'rb') as fj:
        fj.seek(offset)
        line = fj.read(length)
    return line.decode('utf-8')

# Exemple
print(read_entry('output/2026-02-13_06H-GMT.log.idx', 'output/2026-02-13_06H-GMT.log.json', 0))
```

Notes et bonnes pratiques
-------------------------
- Les fichiers `.json` sont écrits en mode append ; chaque ligne est un objet JSON complet, la lecture peut être faite en lecture séquentielle ou via l'`.idx` pour un accès aléatoire.
- L'index `.idx` réduit significativement le temps nécessaire pour afficher une ligne précise dans l'interface (évite de parser tout le JSON).
- Les offsets sont calculés en octets depuis le début du fichier `.json`.

Traiter un dossier complet (exemple `find`)
-----------------------------------------
`log_parser` accepte une liste de chemins en arguments. Pour traiter tous les fichiers `*.log`
dans un répertoire (et ses sous-répertoires), vous pouvez utiliser `find` :

```bash
# passage direct de la liste de fichiers trouvés
./tools/log_parser $(find /mnt/POOL/iocage/syslog -name "*.log")

# ou, pour éviter les problèmes liés à la longueur de la liste d'arguments,
# utiliser find + xargs (gestion des espaces / noms spéciaux avec -print0 / -0)
find /mnt/POOL/iocage/syslog -name "*.log" -print0 | xargs -0 -n 100 ./tools/log_parser
```

Le second exemple exécute `log_parser` par lots de 100 fichiers pour éviter l'erreur
"argument list too long" sur certains systèmes.

Wrapper shell pratique
----------------------
Si vous traitez souvent un gros répertoire, vous pouvez créer un petit script `tools/process_all.sh` :

```bash
#!/usr/bin/env bash
set -euo pipefail
DIR=${1:-/mnt/POOL/iocage/syslog}
find "$DIR" -name "*.log" -print0 | xargs -0 -n 100 ./log_parser
```

Rendre exécutable :

```bash
chmod +x tools/process_all.sh
./tools/process_all.sh /mnt/POOL/iocage/syslog
```

Dépannage
---------
- Si `make` échoue, vérifiez que `gcc` est installé et accessible.
- Vérifiez les permissions d'écriture dans le répertoire `output/`.

Organisation des sources
-----------------------
- `src/` : sources C (parser, writer, helpers).
- `include/` : headers publics.
- `Makefile` : règle simple pour construire `log_parser` (voir `tools/Makefile`).

Licence
-------
Ajoutez ici la licence souhaitée (ex: MIT) si vous souhaitez en expliciter les termes.

Contact
-------
Pour toute question sur l'outil, contactez l'équipe qui maintient ce dépôt.

