#ifndef MANIFEST_H
#define MANIFEST_H

#include <stdint.h>
#include <stdio.h>

/* ─── Une entrée du manifest ─────────────────────────────────────────────── */
typedef struct {
    char     source[512];
    char     json[512];
    char     idx[512];
    uint64_t entries;
} ManifestEntry;

/* ─── Contexte manifest ──────────────────────────────────────────────────── */
typedef struct {
    ManifestEntry *entries;
    int            count;
    int            capacity;
} Manifest;

void manifest_init  (Manifest *m);
void manifest_add   (Manifest *m, const char *source, const char *json,
                     const char *idx, uint64_t entries);
void manifest_write (const Manifest *m, const char *outdir);
void manifest_free  (Manifest *m);

#endif /* MANIFEST_H */