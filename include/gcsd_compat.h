#ifndef CLEANRIP_GCSD_COMPAT_H
#define CLEANRIP_GCSD_COMPAT_H

#include <ogc/disc_io.h>

#ifdef HW_DOL
#include <sdcard/gcsd.h>

/* The current stock libogc API exports these as DISC_INTERFACE objects,
 * rather than getter functions. Keep the existing call sites compatible. */
#define get_io_gcsda() ((DISC_INTERFACE *)&__io_gcsda)
#define get_io_gcsdb() ((DISC_INTERFACE *)&__io_gcsdb)
#define get_io_gcsd2() ((DISC_INTERFACE *)&__io_gcsd2)
#endif

/* Older stock libogc lacks the GameCube Port 1 and extended medium callback
 * declarations used by the M.2 loader interface. */
#ifndef FEATURE_GAMECUBE_PORT1
#define FEATURE_GAMECUBE_PORT1 0

typedef bool (*FN_MEDIUM_ERASESECTORS)(DISC_INTERFACE *, sec_t, sec_t);
typedef bool (*FN_MEDIUM_FLUSH)(DISC_INTERFACE *);
#endif

#endif
