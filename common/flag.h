#ifndef FLAG_H
#define FLAG_H
#include <stdint.h>

/* Last 1 KB page of the 64 KB layout: marks an in-progress firmware update. */
#define UPDATE_FLAG_ADDR   0x0800FC00u
#define UPDATE_FLAG_MAGIC  0x54445055u   /* "UPDT" in little-endian */

/* Returns 1 if the flag page is not blank (update in progress or interrupted), 0 if clear. */
int flag_is_set(void);

/* Marks an update as in progress. Call BEFORE erasing or writing the app area. */
int flag_set(void);

/* Clears the flag by erasing the flag page. Call AFTER the app header is written and verified. */
int flag_clear(void);
#endif
