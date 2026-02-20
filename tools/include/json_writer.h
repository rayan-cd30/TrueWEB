#ifndef JSON_WRITER_H
#define JSON_WRITER_H

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

/* ─── Contexte d'écriture (buffer + fichiers de sortie) ─────────────────── */
typedef struct {
    FILE    *bin;
    FILE    *idx;
    char    *buf;
    size_t   buf_size;
    size_t   pos;
    uint64_t offset;
    uint64_t entries;
} JsonWriter;

void json_writer_init  (JsonWriter *w, FILE *bin, FILE *idx,
                        char *buf, size_t buf_size);
void json_writer_flush (JsonWriter *w);
void json_writer_raw   (JsonWriter *w, const char *data, size_t len);

#endif /* JSON_WRITER_H */