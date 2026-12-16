#ifndef CINEFLOW_STORAGE_PLATFORM_H
#define CINEFLOW_STORAGE_PLATFORM_H

#include <stddef.h>
#include <stdio.h>

int storage_platform_create_temp(const char *target, char *temp_path,
                                 size_t temp_path_capacity, FILE **stream);
int storage_platform_sync_file(FILE *stream);
int storage_platform_replace(const char *temp_path, const char *target_path);
void storage_platform_remove(const char *path);

#endif
