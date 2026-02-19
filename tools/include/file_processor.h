#ifndef FILE_PROCESSOR_H
#define FILE_PROCESSOR_H

#include <stdint.h>
#include "log_helper.h"

/* ─── Configuration globale du processor ────────────────────────────────── */
typedef struct {
    size_t      block_size;
    size_t      out_buf_size;
    const char *outdir;
    LogHelper  *helpers;
    uint64_t    total_size;
    uint64_t   *total_processed;
    double      start_clock;
} ProcessorConfig;

/* ─── Résultat par fichier (pour le manifest) ────────────────────────────── */
typedef struct {
    char     source[512];
    char     json[512];
    char     idx[512];
    uint64_t entries;
    int      ok;           /* 0 = échec, 1 = succès */
} FileResult;

void     process_file       (const char *path, ProcessorConfig *cfg, FileResult *result);
uint64_t compute_total_size (int argc, char *argv[]);

#endif /* FILE_PROCESSOR_H */