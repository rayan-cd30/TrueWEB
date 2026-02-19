#include "manifest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MANIFEST_FILENAME "manifest.json"
#define INITIAL_CAPACITY  16

void manifest_init(Manifest *m)
{
    m->entries  = malloc(sizeof(ManifestEntry) * INITIAL_CAPACITY);
    m->count    = 0;
    m->capacity = INITIAL_CAPACITY;
}

void manifest_add(Manifest *m, const char *source, const char *json,
                  const char *idx, uint64_t entries)
{
    /* agrandissement dynamique si nécessaire */
    if (m->count >= m->capacity) {
        m->capacity *= 2;
        m->entries   = realloc(m->entries, sizeof(ManifestEntry) * m->capacity);
    }

    ManifestEntry *e = &m->entries[m->count++];
    snprintf(e->source,  sizeof(e->source),  "%s", source);
    snprintf(e->json,    sizeof(e->json),    "%s", json);
    snprintf(e->idx,     sizeof(e->idx),     "%s", idx);
    e->entries = entries;
}

void manifest_write(const Manifest *m, const char *outdir)
{
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", outdir, MANIFEST_FILENAME);

    FILE *f = fopen(path, "w");
    if (!f) { perror("manifest fopen"); return; }

    fprintf(f, "{\n  \"files\": [\n");
    for (int i = 0; i < m->count; i++) {
        const ManifestEntry *e = &m->entries[i];
        fprintf(f,
            "    { \"source\": \"%s\", \"json\": \"%s\", \"idx\": \"%s\", \"entries\": %llu }%s\n",
            e->source, e->json, e->idx,
            (unsigned long long)e->entries,
            i < m->count - 1 ? "," : ""   /* pas de virgule sur le dernier */
        );
    }
    fprintf(f, "  ]\n}\n");
    fclose(f);

    printf("Manifest écrit : %s\n", path);
}

void manifest_free(Manifest *m)
{
    free(m->entries);
    m->entries  = NULL;
    m->count    = 0;
    m->capacity = 0;
}