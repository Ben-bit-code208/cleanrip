#ifndef CLEANRIP_GCSD_COMPAT_H
#define CLEANRIP_GCSD_COMPAT_H

#include <ogc/disc_io.h>

#ifdef HW_DOL
#include <sdcard/gcsd.h>

/* The stock libogc API exports these as DISC_INTERFACE objects,
 * rather than getter functions. */
#ifndef get_io_gcsda
#define get_io_gcsda() ((DISC_INTERFACE *)&__io_gcsda)
#endif
#ifndef get_io_gcsdb
#define get_io_gcsdb() ((DISC_INTERFACE *)&__io_gcsdb)
#endif
#ifndef get_io_gcsd2
#define get_io_gcsd2() ((DISC_INTERFACE *)&__io_gcsd2)
#endif
#endif

/* Identifies the stock libogc DISC_INTERFACE layout. */
#ifndef FEATURE_GAMECUBE_PORT1
#define FEATURE_GAMECUBE_PORT1 0
#define CLEANRIP_STOCK_LIBOGC_DISC_IO 1
#endif

#endif
