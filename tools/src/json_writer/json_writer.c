#include "json_writer.h"
#include <string.h>

void json_writer_init(JsonWriter *w, FILE *bin, FILE *idx,
                      char *buf, size_t buf_size)
{
    w->bin      = bin;
    w->idx      = idx;
    w->buf      = buf;
    w->buf_size = buf_size;
    w->pos      = 0;
    w->offset   = 0;
    w->entries  = 0;
}

void json_writer_flush(JsonWriter *w)
{
    if (w->pos > 0) {
        fwrite(w->buf, 1, w->pos, w->bin);
        w->pos = 0;
    }
}

void json_writer_raw(JsonWriter *w, const char *data, size_t len)
{
    if (w->pos + len >= w->buf_size)
        json_writer_flush(w);

    memcpy(w->buf + w->pos, data, len);
    w->pos += len;

    uint64_t off_le = w->offset;
    uint32_t len32  = (uint32_t)len;
    fwrite(&off_le, sizeof(off_le), 1, w->idx);
    fwrite(&len32,  sizeof(len32),  1, w->idx);

    w->offset += len;
    w->entries++;
}