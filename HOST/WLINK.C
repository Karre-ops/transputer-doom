/*
 *  WLINK.C - B004-Link-Treiber fuer DOOMHOST (Open Watcom), ersetzt B004LINK.C.
 *  Version 1, 2026-11-23.
 *
 *  Gleiche Schnittstelle wie B004LINK.C aus dem iserver-Quellcode (D7214).
 *  Unterschied: Zeitueberschreitungen in echter Zeit (BIOS-Uhr, 18,2 Hz)
 *  statt 10000 Schleifendurchlaeufen. Das Original ist auf schnellen PCs
 *  zu ungeduldig ("timed out getting the request body").
 *  Timeout-Parameter: Zehntelsekunden wie im iserver (TIMEOUT = 10).
 *
 *  B004-Register: base+0 Eingang, +1 Ausgang, +2 Eingangsstatus,
 *  +3 Ausgangsstatus, +16 Reset/Error, +17 Analyse.
 */
#include <stdio.h>
#include <conio.h>
#include <i86.h>
#include "inmos.h"
#include "iserver.h"

#define NULL_LINK (-1)

extern volatile int DoomAbort;              /* DOOMVGA.C: Notausstieg Strg+Alt+Q */

PRIVATE LINK ActiveLink = NULL_LINK;
PRIVATE unsigned base, idr, odr, isr, osr, rst, err, ana;

PRIVATE unsigned long Ticks(void)
{
    return *(unsigned long far *) MK_FP(0x0040, 0x006C);
}

/* Zehntelsekunden -> BIOS-Ticks (mindestens 2) */
PRIVATE unsigned long ToTicks(int tenths)
{
    unsigned long t = ((unsigned long) tenths * 182UL + 99UL) / 100UL;
    return t < 2 ? 2 : t;
}

PUBLIC LINK OpenLink(char *Name)
{
    if (ActiveLink != NULL_LINK)
        return ER_LINK_CANT;
    if (Name == (char *) 0 || *Name == '\0')
        base = 0x150;
    else if (sscanf(Name, "#%x", &base) != 1 && sscanf(Name, "%x", &base) != 1)
        return ER_LINK_BAD;
    idr = base; odr = base + 1; isr = base + 2; osr = base + 3;
    rst = base + 16; err = base + 16; ana = base + 17;
    outp(isr, 0);                          /* Adapter-Interrupts aus */
    outp(osr, 0);
    ActiveLink = 1;
    return ActiveLink;
}

PUBLIC int CloseLink(LINK LinkId)
{
    if (LinkId != ActiveLink)
        return -1;
    ActiveLink = NULL_LINK;
    return TRUE;
}

/*
 *  Buendelung: Der Link-Adapter der B004 muss mindestens alle 4 Bytes
 *  abgefragt werden. Mit LINKTEST auf einer B004 (T414, C003 im C002-Modus,
 *  PC10-III mit 9,54 MHz) gemessen: 4 Bytes je Statusabfrage sind in beiden
 *  Richtungen fehlerfrei, 8 Bytes scheitern beim Empfangen. Vier Bytes je
 *  Abfrage ergeben rund 158 statt 99 KB/s.
 */
PUBLIC int ReadLink(LINK LinkId, char *Buffer, unsigned int Count, int Timeout)
{
    unsigned int n;
    unsigned long t0, lim;
    unsigned spin;

    if (LinkId != ActiveLink) return -1;
    if (Count < 1) return -2;
    lim = ToTicks(Timeout);
    t0 = Ticks();
    n = 0;
    while (Count - n >= 4)                     /* Vier Bytes je Statusabfrage */
    {
        spin = 0;
        while (!(inp(isr) & 1))
        {
            if (++spin == 0)
            {
                if (DoomAbort) return ER_LINK_SOFT;
                if (Ticks() - t0 > lim) return (int) n;
            }
        }
        Buffer[0] = (char) inp(idr);
        Buffer[1] = (char) inp(idr);
        Buffer[2] = (char) inp(idr);
        Buffer[3] = (char) inp(idr);
        Buffer += 4;
        n += 4;
        t0 = Ticks();
    }
    while (n < Count)                          /* Rest einzeln */
    {
        spin = 0;
        while (!(inp(isr) & 1))
        {
            if (++spin == 0)
            {
                if (DoomAbort) return ER_LINK_SOFT;
                if (Ticks() - t0 > lim) return (int) n;
            }
        }
        *Buffer++ = (char) inp(idr);
        n++;
        t0 = Ticks();
    }
    return (int) n;
}

PUBLIC int WriteLink(LINK LinkId, char *Buffer, unsigned int Count, int Timeout)
{
    unsigned int n;
    unsigned long t0, lim;
    unsigned spin;

    if (LinkId != ActiveLink) return -1;
    if (Count < 1) return -2;
    lim = ToTicks(Timeout);
    t0 = Ticks();
    n = 0;
    while (Count - n >= 4)                     /* Vier Bytes je Statusabfrage */
    {
        spin = 0;
        while (!(inp(osr) & 1))
        {
            if (++spin == 0)
            {
                if (DoomAbort) return ER_LINK_SOFT;
                if (Ticks() - t0 > lim) return (int) n;
            }
        }
        outp(odr, (unsigned char) Buffer[0]);
        outp(odr, (unsigned char) Buffer[1]);
        outp(odr, (unsigned char) Buffer[2]);
        outp(odr, (unsigned char) Buffer[3]);
        Buffer += 4;
        n += 4;
        t0 = Ticks();
    }
    while (n < Count)                          /* Rest einzeln */
    {
        spin = 0;
        while (!(inp(osr) & 1))
        {
            if (++spin == 0)
            {
                if (DoomAbort) return ER_LINK_SOFT;
                if (Ticks() - t0 > lim) return (int) n;
            }
        }
        outp(odr, (unsigned char) *Buffer++);
        n++;
        t0 = Ticks();
    }
    return (int) n;
}

PUBLIC int ResetLink(LINK LinkId)
{
    int i;
    if (LinkId != ActiveLink) return -1;
    outp(ana, 0); delay(10);
    outp(rst, 0); delay(10);
    outp(rst, 1); delay(10);
    outp(rst, 0); delay(10);
    for (i = 0; i < 16 && (inp(isr) & 1); i++)   /* liegengebliebenes Byte verwerfen */
        (void) inp(idr);
    return 1;
}

PUBLIC int AnalyseLink(LINK LinkId)
{
    if (LinkId != ActiveLink) return -1;
    outp(ana, 0); delay(10);
    outp(ana, 1); delay(10);
    outp(rst, 1); delay(10);
    outp(rst, 0); delay(10);
    outp(ana, 0); delay(10);
    return 1;
}

PUBLIC int TestError(LINK LinkId)
{
    if (LinkId != ActiveLink) return -1;
    return (inp(err) & 1) ? 0 : 1;
}

PUBLIC int TestRead(LINK LinkId)
{
    if (LinkId != ActiveLink) return -1;
    return (inp(isr) & 1) ? 0 : 1;
}

PUBLIC int TestWrite(LINK LinkId)
{
    if (LinkId != ActiveLink) return -1;
    return (inp(osr) & 1) ? 0 : 1;
}
