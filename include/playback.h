#ifndef CINEFLOW_PLAYBACK_H
#define CINEFLOW_PLAYBACK_H

#include "common.h"

typedef enum {
    PLAYBACK_STOPPED,
    PLAYBACK_PLAYING
} PlaybackStatus;

typedef struct {
    int video_id;
    PlaybackStatus status;
    int progress_minutes;
    double progress_seconds;
} Playback;

/* Mulai simulasi pemutaran. */
Status playback_start(Playback *playback, int video_id);
/* Hentikan simulasi pemutaran. */
Status playback_stop(Playback *playback);

#endif
