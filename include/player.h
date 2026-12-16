#ifndef CINEFLOW_PLAYER_H
#define CINEFLOW_PLAYER_H

#include "app.h"

typedef enum { PLAYER_BACK, PLAYER_MENU } PlayerResult;

/* Putar (atau lanjutkan) video; posisi disimpan ke data video saat keluar. */
PlayerResult player_run(AppState *app, int video_id);

#endif
