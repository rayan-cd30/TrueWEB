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

    /* header une seule fois */
    cfg.helpers->print_header(argc - 1, cfg.total_size);

    Manifest manifest;
    manifest_init(&manifest);

    uint64_t total_entries = 0;

    for (int f = 1; f < argc; f++) {
        FileResult result;
        process_file(argv[f], &cfg, &result);

        if (result.ok) {
            total_entries += result.entries;
            manifest_add(&manifest, result.source, result.json,
                         result.idx, result.entries);
        }
    }

    if (manifest.count > 1)
        manifest_write(&manifest, OUTDIR);

    manifest_free(&manifest);

    printf("\n" "\x1b[1m" "Done." "\x1b[0m"
           " %llu entries parsed.\n\n",
           (unsigned long long)total_entries);

    return 0;
}