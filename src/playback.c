#include "playback.h"

Status playback_start(Playback *playback, int video_id)
{
    if (playback == NULL || video_id <= 0) {
        return STATUS_INVALID;
    }
    if (playback->status == PLAYBACK_PLAYING) {
        return STATUS_BUSY;
    }
    if (playback->status != PLAYBACK_STOPPED || playback->video_id != 0 ||
        playback->progress_minutes != 0 || playback->progress_seconds != 0.0) {
        return STATUS_INVALID;
    }
    playback->video_id = video_id;
    playback->progress_minutes = 0;
    playback->progress_seconds = 0.0;
    playback->status = PLAYBACK_PLAYING;
    return STATUS_OK;
}

Status playback_stop(Playback *playback)
{
    if (playback == NULL ||
        (playback->status != PLAYBACK_STOPPED &&
         playback->status != PLAYBACK_PLAYING)) {
        return STATUS_INVALID;
    }
    playback->video_id = 0;
    playback->progress_minutes = 0;
    playback->progress_seconds = 0.0;
    playback->status = PLAYBACK_STOPPED;
    return STATUS_OK;
}
