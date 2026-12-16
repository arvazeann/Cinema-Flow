#include "search.h"

#include <ctype.h>
#include <string.h>

static int contains_case_insensitive(const char *text, const char *query)
{
    size_t i;
    size_t length = strlen(query);
    for (i = 0U; text[i] != '\0'; ++i) {
        size_t j = 0U;
        while (j < length && text[i + j] != '\0' &&
               tolower((unsigned char)text[i + j]) ==
                   tolower((unsigned char)query[j])) {
            ++j;
        }
        if (j == length) {
            return 1;
        }
    }
    return 0;
}

int search_matches(const Video *video, const char *query)
{
    if (video == NULL || query == NULL || query[0] == '\0') {
        return 0;
    }
    return contains_case_insensitive(video->title, query) ||
           contains_case_insensitive(video->category, query);
}
