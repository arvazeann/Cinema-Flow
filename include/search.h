#ifndef CINEFLOW_SEARCH_H
#define CINEFLOW_SEARCH_H

#include "video.h"

/* Cocok bila judul atau genre mengandung query (tanpa beda huruf besar). */
int search_matches(const Video *video, const char *query);

#endif
