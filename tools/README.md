# Convert tools

Est un outils qui permet de re structurer les logs d'un serveur TrueNas en une structure :

C:\Users\user\dev\TrueWEB\output>dir
 Le volume dans le lecteur C s’appelle SYSTEM
 Le numéro de série du volume est 700B-CA8C

 Répertoire de C:\Users\user\dev\TrueWEB\output

19/02/2026  09:25    <DIR>          .
19/02/2026  09:24    <DIR>          ..
19/02/2026  09:27         6 226 164 06H-GMT.log.idx
19/02/2026  09:27       440 129 306 06H-GMT.log.json
19/02/2026  09:27        37 706 868 18H-GMT.log.idx
19/02/2026  09:27     2 663 105 218 18H-GMT.log.json
               4 fichier(s)    3 147 167 556 octets
               2 Rép(s)  78 511 558 656 octets libres

C:\Users\user\dev\TrueWEB\output>

---

# Le fichier idx sortie

Le .idx est un index binaire qui permet d'accéder directement à n'importe quelle entrée du .json sans le scanner entièrement.

Chaque entrée dans le .idx fait 12 octets :

[ offset: uint64 (8 bytes) ][ longueur: uint32 (4 bytes) ]

# Exemple dans un tableau

.idx                          .json
┌─────────────────────┐       ┌─────────────────────────────┐
│ entrée 0            │       │ offset 0                    │
│  offset=0           │──────▶│ {"date":"2024-01-15", ...}  │
│  len=312            │       ├─────────────────────────────┤
├─────────────────────┤       │ offset 312                  │
│ entrée 1            │──────▶│ {"date":"2024-01-15", ...}  │
│  offset=312         │       ├─────────────────────────────┤
│  len=287            │       │ ...                         │
├─────────────────────┤       │                             │
│ entrée 500 000      │──────▶│ offset 157,842,300          │
│  offset=157842300   │       │ {"date":"2024-01-15", ...}  │
│  len=301            │       └─────────────────────────────┘
└─────────────────────┘

# Exemple en python pour lire une ligne N

# Python
import struct

with open("output.idx", "rb") as idx:
    idx.seek(N * 12)
    offset, length = struct.unpack("<QI", idx.read(12))

with open("output.json", "rb") as json:
    json.seek(offset)
    line = json.read(length)
