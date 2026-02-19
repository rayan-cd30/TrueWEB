#include "log_record.h"
#include <stdio.h>
#include <string.h>

/* Macro utilitaire : évite la répétition get_field / escape_json */
#define GF(field)  h->get_field (line,  #field, out->field,      sizeof(out->field))
#define ESC(field) h->escape_json(out->field, in->field, sizeof(out->field))

/* Helper interne : retourne src si non vide, sinon "0" */
static const char *num_or_zero(const char *s) { return s[0] ? s : "0"; }

/* ─── Extraction des champs bruts ───────────────────────────────────────── */
void log_record_parse(LogHelper *h, const char *line, LogRecord *out)
{
    GF(date);  GF(time);  GF(eventtime);  GF(tz);
    GF(logid); GF(type);  GF(subtype);    GF(level);
    GF(devname); GF(devid); GF(vd);

    GF(srcip);  GF(srcname);  GF(srcport);  GF(srcintf);
    GF(srcmac); GF(srccountry); GF(srchwvendor);
    GF(devtype); GF(osname); GF(srcswversion);

    GF(dstip);  GF(dstport);  GF(dstintf);
    GF(dstcountry); GF(dstinetsvc);

    GF(proto); GF(sessionid);
    GF(action); GF(service);
    GF(policyid); GF(policyname);
    GF(user); GF(authserver);

    GF(app); GF(appid); GF(appcat); GF(apprisk);
    GF(hostname); GF(msg);

    GF(duration); GF(sentbyte); GF(rcvdbyte);
    GF(sentpkt);  GF(rcvdpkt);
}

/* ─── Escape JSON de tous les champs ────────────────────────────────────── */
void log_record_escape(LogHelper *h, const LogRecord *in, LogRecordEscaped *out)
{
    ESC(date);  ESC(time);  ESC(eventtime);  ESC(tz);
    ESC(logid); ESC(type);  ESC(subtype);    ESC(level);
    ESC(devname); ESC(devid); ESC(vd);

    ESC(srcip);  ESC(srcname);  ESC(srcport);  ESC(srcintf);
    ESC(srcmac); ESC(srccountry); ESC(srchwvendor);
    ESC(devtype); ESC(osname); ESC(srcswversion);

    ESC(dstip);  ESC(dstport);  ESC(dstintf);
    ESC(dstcountry); ESC(dstinetsvc);

    ESC(proto); ESC(sessionid);
    ESC(action); ESC(service);
    ESC(policyid); ESC(policyname);
    ESC(user); ESC(authserver);

    ESC(app); ESC(appid); ESC(appcat); ESC(apprisk);
    ESC(hostname); ESC(msg);

    /* valeurs numériques : on passe par les champs bruts pour éviter
       l'échappement superflu sur des chiffres, et on fallback sur "0" */
    snprintf(out->num_srcport,  sizeof(out->num_srcport),  "%s", num_or_zero(in->srcport));
    snprintf(out->num_dstport,  sizeof(out->num_dstport),  "%s", num_or_zero(in->dstport));
    snprintf(out->num_proto,    sizeof(out->num_proto),    "%s", num_or_zero(in->proto));
    snprintf(out->num_appid,    sizeof(out->num_appid),    "%s", num_or_zero(in->appid));
    snprintf(out->num_duration, sizeof(out->num_duration), "%s", num_or_zero(in->duration));
    snprintf(out->num_sentbyte, sizeof(out->num_sentbyte), "%s", num_or_zero(in->sentbyte));
    snprintf(out->num_rcvdbyte, sizeof(out->num_rcvdbyte), "%s", num_or_zero(in->rcvdbyte));
    snprintf(out->num_sentpkt,  sizeof(out->num_sentpkt),  "%s", num_or_zero(in->sentpkt));
    snprintf(out->num_rcvdpkt,  sizeof(out->num_rcvdpkt),  "%s", num_or_zero(in->rcvdpkt));
}