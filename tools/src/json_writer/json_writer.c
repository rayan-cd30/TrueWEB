#include "json_writer.h"
#include <string.h>

/* ─── Init ───────────────────────────────────────────────────────────────── */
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

/* ─── Formatage JSON ─────────────────────────────────────────────────────── */
int json_writer_format(const LogRecordEscaped *r, char *dst, size_t dst_size)
{
    return snprintf(dst, dst_size,
        "{"
        "\"date\":\"%s\",\"time\":\"%s\",\"eventtime\":\"%s\",\"tz\":\"%s\","
        "\"logid\":\"%s\",\"type\":\"%s\",\"subtype\":\"%s\",\"level\":\"%s\","
        "\"devname\":\"%s\",\"devid\":\"%s\",\"vd\":\"%s\","
        "\"srcip\":\"%s\",\"srcname\":\"%s\",\"srcport\":%s,\"srcintf\":\"%s\","
        "\"srcmac\":\"%s\",\"srccountry\":\"%s\","
        "\"srchwvendor\":\"%s\",\"devtype\":\"%s\",\"osname\":\"%s\",\"srcswversion\":\"%s\","
        "\"dstip\":\"%s\",\"dstport\":%s,\"dstintf\":\"%s\","
        "\"dstcountry\":\"%s\",\"dstinetsvc\":\"%s\","
        "\"proto\":%s,\"sessionid\":\"%s\","
        "\"action\":\"%s\",\"service\":\"%s\","
        "\"policyid\":\"%s\",\"policyname\":\"%s\","
        "\"user\":\"%s\",\"authserver\":\"%s\","
        "\"app\":\"%s\",\"appid\":%s,\"appcat\":\"%s\",\"apprisk\":\"%s\","
        "\"hostname\":\"%s\",\"msg\":\"%s\","
        "\"duration\":%s,\"sentbyte\":%s,\"rcvdbyte\":%s,"
        "\"sentpkt\":%s,\"rcvdpkt\":%s"
        "}\n",
        r->date,        r->time,        r->eventtime,   r->tz,
        r->logid,       r->type,        r->subtype,     r->level,
        r->devname,     r->devid,       r->vd,
        r->srcip,       r->srcname,     r->num_srcport, r->srcintf,
        r->srcmac,      r->srccountry,
        r->srchwvendor, r->devtype,     r->osname,      r->srcswversion,
        r->dstip,       r->num_dstport, r->dstintf,
        r->dstcountry,  r->dstinetsvc,
        r->num_proto,   r->sessionid,
        r->action,      r->service,
        r->policyid,    r->policyname,
        r->user,        r->authserver,
        r->app,         r->num_appid,   r->appcat,      r->apprisk,
        r->hostname,    r->msg,
        r->num_duration, r->num_sentbyte, r->num_rcvdbyte,
        r->num_sentpkt,  r->num_rcvdpkt
    );
}

/* ─── Flush buffer → disque ─────────────────────────────────────────────── */
void json_writer_flush(JsonWriter *w)
{
    if (w->pos > 0) {
        fwrite(w->buf, 1, w->pos, w->bin);
        w->pos = 0;
    }
}

/* ─── Append : formate + bufferise + met à jour l'index ─────────────────── */
void json_writer_append(JsonWriter *w, const LogRecordEscaped *r)
{
    char tmp[8192];
    int n = json_writer_format(r, tmp, sizeof(tmp));
    if (n <= 0) return;

    /* flush si plus de place dans le buffer */
    if (w->pos + (size_t)n >= w->buf_size)
        json_writer_flush(w);

    memcpy(w->buf + w->pos, tmp, n);
    w->pos += n;

    /* écriture de l'entrée d'index : offset (u64) + longueur (u32) */
    uint64_t off_le  = w->offset;
    uint32_t len32   = (uint32_t)n;
    fwrite(&off_le, sizeof(off_le), 1, w->idx);
    fwrite(&len32,  sizeof(len32),  1, w->idx);

    w->offset += n;
    w->entries++;
}