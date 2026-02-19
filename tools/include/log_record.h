#ifndef LOG_RECORD_H
#define LOG_RECORD_H

#include "log_helper.h"

/* ─── Champs bruts extraits de la ligne ─────────────────────────────────── */
typedef struct {
    char date[32],         time[32],        eventtime[32],     tz[16];
    char logid[32],        type[32],         subtype[64],       level[32];
    char devname[128],     devid[128],       vd[64];
    char srcip[64],        srcname[128],     srcport[16],       srcintf[64];
    char srcmac[32],       srccountry[64],   srchwvendor[64];
    char devtype[64],      osname[64],       srcswversion[16];
    char dstip[64],        dstport[16],      dstintf[64];
    char dstcountry[64],   dstinetsvc[128];
    char proto[16],        sessionid[32];
    char action[64],       service[128];
    char policyid[32],     policyname[128];
    char user[128],        authserver[64];
    char app[128],         appid[16],        appcat[64],        apprisk[32];
    char hostname[128],    msg[256];
    char duration[16],     sentbyte[16],     rcvdbyte[16];
    char sentpkt[16],      rcvdpkt[16];
} LogRecord;

/* ─── Champs après escape JSON ───────────────────────────────────────────── */
typedef struct {
    char date[64],         time[64],         eventtime[64],     tz[32];
    char logid[64],        type[64],          subtype[128],      level[64];
    char devname[256],     devid[256],        vd[128];
    char srcip[128],       srcname[256],      srcport[32],       srcintf[128];
    char srcmac[64],       srccountry[128],   srchwvendor[128];
    char devtype[128],     osname[128],       srcswversion[32];
    char dstip[128],       dstport[32],       dstintf[128];
    char dstcountry[128],  dstinetsvc[256];
    char proto[32],        sessionid[64];
    char action[128],      service[256];
    char policyid[64],     policyname[256];
    char user[256],        authserver[128];
    char app[256],         appid[32],         appcat[128],       apprisk[64];
    char hostname[256],    msg[512];
    /* numériques : on garde la valeur brute ou "0" si absent */
    char num_srcport[32],  num_dstport[32],   num_proto[32],     num_appid[32];
    char num_duration[16], num_sentbyte[32],  num_rcvdbyte[32];
    char num_sentpkt[16],  num_rcvdpkt[16];
} LogRecordEscaped;

/* ─── API ────────────────────────────────────────────────────────────────── */
void log_record_parse (LogHelper *h, const char *line, LogRecord *out);
void log_record_escape(LogHelper *h, const LogRecord *in,  LogRecordEscaped *out);

#endif /* LOG_RECORD_H */