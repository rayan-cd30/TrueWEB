#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "log_helper.h"
#include "file_processor.h"
#include "manifest.h"

#define OUTDIR "output"

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <logfile1> [logfile2] ...\n", argv[0]);
        return 1;
    }

    if (mkdir(OUTDIR, 0755) != 0 && errno != EEXIST) {
        perror("mkdir");
        return 1;
    }

    uint64_t total_processed = 0;

    ProcessorConfig cfg = {
        .block_size      = 8ULL * 1024 * 1024,
        .out_buf_size    = 8ULL * 1024 * 1024,
        .outdir          = OUTDIR,
        .helpers         = log_helper_get(),
        .total_size      = compute_total_size(argc, argv),
        .total_processed = &total_processed,
        .start_clock     = (double)clock(),
    };

    Manifest manifest;
    manifest_init(&manifest);

    uint64_t total_entries = 0;

    for (int f = 1; f < argc; f++) {
        FileResult result;
        process_file(argv[f], &cfg, &result);

        if (result.ok) {
            total_entries += result.entries;
            /* on ajoute au manifest seulement si plusieurs fichiers,
               ou toujours — au choix. Ici on ajoute toujours. */
            manifest_add(&manifest,
                         result.source,
                         result.json,
                         result.idx,
                         result.entries);
        }
    }

    cfg.helpers->print_progress(total_processed, cfg.total_size, cfg.start_clock);
    printf("\nConversion JSON terminée ! %llu entrées\n",
           (unsigned long long)total_entries);

    /* écrire le manifest uniquement si plusieurs fichiers traités */
    if (manifest.count > 1)
        manifest_write(&manifest, OUTDIR);

    manifest_free(&manifest);
    return 0;
}