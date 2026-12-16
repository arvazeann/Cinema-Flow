#include "app.h"

#include <limits.h>
#include <string.h>
#include <time.h>

Status app_init(AppState *app)
{
    if (app == NULL) {
        return STATUS_INVALID;
    }
    memset(app, 0, sizeof *app);
    app->user.id = 1;
    memcpy(app->user.username, "Local User", sizeof "Local User");
    app->user.watchlists.next_id = 1;
    app->next_video_id = 1;
    app->playback.status = PLAYBACK_STOPPED;
    return STATUS_OK;
}

void app_free(AppState *app)
{
    if (app == NULL) {
        return;
    }
    catalog_free(&app->catalog);
    watchlists_free(&app->user.watchlists);
    history_free(&app->user.history);
    memset(app, 0, sizeof *app);
}

Status app_add_video(AppState *app, const Video *video, int *created_id)
{
    Video candidate;
    Status status;
    if (app == NULL || video == NULL || app->next_video_id <= 0 ||
        app->next_video_id == INT_MAX) {
        return STATUS_INVALID;
    }
    candidate = *video;
    candidate.id = app->next_video_id;
    status = catalog_add(&app->catalog, &candidate);
    if (status != STATUS_OK) {
        return status;
    }
    if (created_id != NULL) {
        *created_id = candidate.id;
    }
    ++app->next_video_id;
    return STATUS_OK;
}

Status app_update_video(AppState *app, int id, const Video *updated)
{
    if (app == NULL || updated == NULL) {
        return STATUS_INVALID;
    }
    return catalog_update(&app->catalog, id, updated);
}

Status app_remove_video(AppState *app, int id)
{
    size_t i;
    Status status;
    if (app == NULL || id <= 0) {
        return STATUS_INVALID;
    }
    if (catalog_find_by_id(&app->catalog, id) == NULL) {
        return STATUS_NOT_FOUND;
    }
    if ((app->user.watchlists.count > 0U &&
         app->user.watchlists.items == NULL) ||
        app->user.watchlists.count > app->user.watchlists.capacity ||
        (app->user.history.count > 0U && app->user.history.items == NULL) ||
        app->user.history.count > app->user.history.capacity) {
        return STATUS_INVALID;
    }
    for (i = 0U; i < app->user.watchlists.count; ++i) {
        const Watchlist *list = &app->user.watchlists.items[i];
        if (list->count > list->capacity ||
            (list->count > 0U && list->video_ids == NULL)) {
            return STATUS_INVALID;
        }
    }

    /* All operations below are allocation-free after state validation. */
    for (i = 0U; i < app->user.watchlists.count; ++i) {
        watchlist_remove_video_id(&app->user.watchlists.items[i], id);
    }
    history_remove_video(&app->user.history, id);
    if (app->playback.status == PLAYBACK_PLAYING &&
        app->playback.video_id == id) {
        (void)playback_stop(&app->playback);
    }
    status = catalog_remove(&app->catalog, id);
    return status;
}

Status app_create_watchlist(AppState *app, const char *name, int *created_id)
{
    if (app == NULL) {
        return STATUS_INVALID;
    }
    return watchlist_create(&app->user.watchlists, name, created_id);
}

Status app_rename_watchlist(AppState *app, int list_id, const char *new_name)
{
    Watchlist *list;
    if (app == NULL) {
        return STATUS_INVALID;
    }
    list = watchlist_find_by_id(&app->user.watchlists, list_id);
    return list == NULL ? STATUS_NOT_FOUND : watchlist_rename(list, new_name);
}

Status app_delete_watchlist(AppState *app, int list_id)
{
    if (app == NULL) {
        return STATUS_INVALID;
    }
    return watchlist_delete(&app->user.watchlists, list_id);
}

Status app_add_video_to_watchlist(AppState *app, int list_id, int video_id)
{
    Watchlist *list;
    if (app == NULL || video_id <= 0) {
        return STATUS_INVALID;
    }
    if (catalog_find_by_id(&app->catalog, video_id) == NULL) {
        return STATUS_NOT_FOUND;
    }
    list = watchlist_find_by_id(&app->user.watchlists, list_id);
    return list == NULL ? STATUS_NOT_FOUND : watchlist_add_video(list, video_id);
}

Status app_remove_video_from_watchlist(AppState *app, int list_id, int video_id)
{
    Watchlist *list;
    if (app == NULL) {
        return STATUS_INVALID;
    }
    list = watchlist_find_by_id(&app->user.watchlists, list_id);
    return list == NULL ? STATUS_NOT_FOUND
                        : watchlist_remove_video(list, video_id);
}

Status app_play_from_watchlist(AppState *app, int list_id, int video_id)
{
    const Watchlist *list;
    size_t i;
    if (app == NULL || video_id <= 0) {
        return STATUS_INVALID;
    }
    if (app->playback.status == PLAYBACK_PLAYING) {
        return STATUS_BUSY;
    }
    if (app->playback.status != PLAYBACK_STOPPED ||
        app->playback.video_id != 0 || app->playback.progress_minutes != 0 ||
        app->playback.progress_seconds != 0.0) {
        return STATUS_INVALID;
    }
    if (catalog_find_by_id(&app->catalog, video_id) == NULL) {
        return STATUS_NOT_FOUND;
    }
    list = watchlist_find_by_id_const(&app->user.watchlists, list_id);
    if (list == NULL) {
        return STATUS_NOT_FOUND;
    }
    if (list->count > 0U && list->video_ids == NULL) {
        return STATUS_INVALID;
    }
    for (i = 0U; i < list->count; ++i) {
        if (list->video_ids[i] == video_id) {
            break;
        }
    }
    if (i == list->count) {
        return STATUS_NOT_FOUND;
    }

    return app_play(app, video_id);
}

Status app_play(AppState *app, int video_id)
{
    time_t now;
    Video *video;
    Status status;
    if (app == NULL || video_id <= 0) {
        return STATUS_INVALID;
    }
    if (app->playback.status == PLAYBACK_PLAYING) {
        return STATUS_BUSY;
    }
    video = catalog_find_by_id_mut(&app->catalog, video_id);
    if (video == NULL) {
        return STATUS_NOT_FOUND;
    }
    now = time(NULL);
    if (now == (time_t)-1 || (long long)now < 0) {
        return STATUS_IO_ERROR;
    }
    /* Allocate history capacity before changing either history or playback. */
    status = history_add(&app->user.history, video_id, (long long)now);
    if (status != STATUS_OK) {
        return status;
    }
    status = playback_start(&app->playback, video_id);
    if (status != STATUS_OK) {
        --app->user.history.count;
        return status;
    }
    if (video->resume_seconds > 0) {
        app->playback.progress_seconds = (double)video->resume_seconds;
        app->playback.progress_minutes = video->resume_seconds / 60;
    }
    video->last_played = (long long)now;
    return STATUS_OK;
}

Status app_finish_playback(AppState *app, int completed)
{
    Video *video;
    if (app == NULL || app->playback.status != PLAYBACK_PLAYING) {
        return STATUS_INVALID;
    }
    video = catalog_find_by_id_mut(&app->catalog, app->playback.video_id);
    if (video != NULL) {
        video->resume_seconds =
            completed ? -1 : (int)app->playback.progress_seconds;
    }
    return playback_stop(&app->playback);
}

Status app_stop_playback(AppState *app)
{
    if (app == NULL) {
        return STATUS_INVALID;
    }
    return playback_stop(&app->playback);
}

Status app_advance_playback(AppState *app, int minutes)
{
    const Video *video;
    int remaining;
    if (app == NULL || minutes <= 0) {
        return STATUS_INVALID;
    }
    if (app->playback.status != PLAYBACK_PLAYING) {
        return STATUS_INVALID;
    }
    video = catalog_find_by_id(&app->catalog, app->playback.video_id);
    if (video == NULL || app->playback.progress_minutes < 0 ||
        app->playback.progress_minutes > video->duration_minutes ||
        app->playback.progress_seconds < 0.0 ||
        app->playback.progress_seconds > (double)video->duration_minutes * 60.0) {
        return STATUS_INVALID;
    }
    remaining = video->duration_minutes - app->playback.progress_minutes;
    if (minutes >= remaining) {
        app->playback.progress_minutes = video->duration_minutes;
        app->playback.progress_seconds = (double)video->duration_minutes * 60.0;
    } else {
        app->playback.progress_minutes += minutes;
        app->playback.progress_seconds += (double)minutes * 60.0;
    }
    return STATUS_OK;
}

Status app_rate_watched_video(AppState *app, int video_id, int rating)
{
    Video *video;
    if (app == NULL || video_id <= 0 || rating < 1 || rating > 5) {
        return STATUS_INVALID;
    }
    if (!history_contains(&app->user.history, video_id)) {
        return STATUS_NOT_FOUND;
    }
    video = catalog_find_by_id_mut(&app->catalog, video_id);
    if (video == NULL) {
        return STATUS_NOT_FOUND;
    }
    return video_set_user_rating(video, rating);
}

Status app_clear_history(AppState *app)
{
    if (app == NULL ||
        (app->user.history.count > 0U && app->user.history.items == NULL) ||
        app->user.history.count > app->user.history.capacity) {
        return STATUS_INVALID;
    }
    history_clear(&app->user.history);
    {
        size_t i;
        for (i = 0U; i < app->catalog.count; ++i) {
            app->catalog.items[i].resume_seconds = 0;
            app->catalog.items[i].last_played = 0;
        }
    }
    return STATUS_OK;
}
