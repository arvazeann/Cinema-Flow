#ifndef CINEFLOW_STORAGE_H
#define CINEFLOW_STORAGE_H

#include "common.h"

typedef struct AppState AppState;

Status storage_load(const char *path, AppState *app);
Status storage_save(const char *path, const AppState *app);

#endif
