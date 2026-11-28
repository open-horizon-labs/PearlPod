#define _POSIX_C_SOURCE 200809L
#include "removal.h"
#include "library_index.h"
#include "media.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#define PLAN_BYTES (MEDIA_LIBRARY_SEGMENTS * PEARL_PATH)

static bool audio_path(const char *path) {
    const char *extension = strrchr(path, '.');
    if (!extension || (strcasecmp(extension, ".mp3") && strcasecmp(extension, ".flac") &&
                       strcasecmp(extension, ".wav"))) return false;
    const char *part = path;
    const char legacy[] = ".pearl/objects/";
    if (!strncmp(part, legacy, sizeof(legacy) - 1)) {
        const char *name = part + sizeof(legacy) - 1;
        return strlen(name) == 68 && strspn(name, "0123456789abcdef") == 64 && !strcmp(name + 64, ".mp3");
    }
    for (const unsigned char *p = (const unsigned char *)path;; p++) {
        if (*p && (*p < 32 || strchr("\\:?*\"<>|", *p))) return false;
        if (*p != '/' && *p) continue;
        if ((const char *)p == part || *part == '.' || p[-1] == ' ' || p[-1] == '.') return false;
        if (!*p) return true;
        part = (const char *)p + 1;
    }
}

static bool path_state(const char *path, bool remove) {
    struct stat info;
#ifdef ESP_PLATFORM
    int result = stat(path, &info);
#else
    int result = lstat(path, &info);
#endif
    if (result) return errno == ENOENT;
    return S_ISREG(info.st_mode) && (!remove || !unlink(path) || errno == ENOENT);
}

static bool plan_path(const char *root, char path[PEARL_PATH]) {
    return snprintf(path, PEARL_PATH, "%s/.pearl/removal", root) < PEARL_PATH;
}

bool pearl_removal_pending(const char *root) {
    char path[PEARL_PATH];
    struct stat info;
    return !plan_path(root, path) || !stat(path, &info) || errno != ENOENT;
}

/* A complete, validated plan is durable before the first multipart unlink. */
static bool apply_plan(const char *root, char *plan, bool remove) {
    char path[PEARL_PATH];
    unsigned count = 0;
    for (char *line = plan; *line;) {
        char *end = strchr(line, '\n');
        if (!end || ++count > MEDIA_LIBRARY_SEGMENTS) return false;
        *end = 0;
        bool ok = audio_path(line) && snprintf(path, sizeof(path), "%s/%s", root, line) < (int)sizeof(path)
                  && path_state(path, remove);
        *end = '\n';
        if (!ok) return false;
        line = end + 1;
    }
    return count > 1;
}

bool pearl_removal_recover(const char *root) {
    char path[PEARL_PATH];
    struct stat info;
    if (!plan_path(root, path)) return false;
    if (stat(path, &info)) return errno == ENOENT;
    if (!S_ISREG(info.st_mode)) return false;
    char *plan = media_text_read(path, PLAN_BYTES);
    bool ok = plan && strlen(plan) == (size_t)info.st_size && apply_plan(root, plan, false) && pearl_index_invalidate(root)
              && apply_plan(root, plan, true) && !unlink(path);
    free(plan);
    return ok;
}

static bool shared_segment(const pearl_library *library, const media_item *item, const char *path) {
    if (!library->media_catalog) return false;
    for (unsigned i = 0; i < library->media_catalog->item_count; i++) {
        const media_item *other = &library->media_catalog->items[i];
        if (other == item) continue;
        const media_representation *representation = media_item_representation(other, "mp3");
        if (!representation) continue;
        for (unsigned p = 0; p < representation->count; p++) {
            if (!strcasecmp(path, representation->segments[p].path)) return true;
        }
    }
    return false;
}

pearl_remove_result pearl_removal_apply(const pearl_library *library, unsigned track) {
    if (!pearl_track_playable(library, track) || !library->root || !library->root[0]) return PEARL_REMOVE_FAILED;
    const char *root = library->root;
    const char *path = library->tracks[track].path;
    size_t root_size = strlen(root);
    if (strncmp(root, path, root_size) || path[root_size] != '/' || !audio_path(path + root_size + 1))
        return PEARL_REMOVE_FAILED;

    const media_item *item = pearl_media_item(library, track);
    const media_representation *representation = item ? media_item_representation(item, "mp3") : NULL;
    if (item && (!representation || !representation->count)) return PEARL_REMOVE_FAILED;
    if (representation) {
        for (unsigned p = 0; p < representation->count; p++) {
            if (shared_segment(library, item, representation->segments[p].path)) return PEARL_REMOVE_FAILED;
        }
    }
    if (pearl_removal_pending(root) || !pearl_index_invalidate(root)) return PEARL_REMOVE_FAILED;
    if (!representation || representation->count == 1)
        return path_state(path, true) ? PEARL_REMOVE_OK : PEARL_REMOVE_FAILED;

    size_t size = 1;
    for (unsigned p = 0; p < representation->count; p++) size += strlen(representation->segments[p].path) + 1;
    char *plan = malloc(size);
    if (!plan) return PEARL_REMOVE_FAILED;
    char *end = plan;
    for (unsigned p = 0; p < representation->count; p++) {
        size_t length = strlen(representation->segments[p].path);
        memcpy(end, representation->segments[p].path, length);
        end += length;
        *end++ = '\n';
    }
    *end = 0;
    char journal[PEARL_PATH];
    bool saved = apply_plan(root, plan, false) && plan_path(root, journal) && media_text_replace(journal, plan);
    free(plan);
    if (!saved) return PEARL_REMOVE_FAILED;
    return pearl_removal_recover(root) ? PEARL_REMOVE_OK : PEARL_REMOVE_PENDING;
}

/* If reindexing fails after the disk change, prevent stale rows from opening
 * removed files while keeping the rest of the previous library usable. */
void pearl_removal_hide(pearl_library *library, unsigned track) {
    const media_item *item = pearl_media_item(library, track);
    for (unsigned i = 0; i < library->track_count; i++) {
        if (i != track && (!item || library->tracks[i].media != item)) continue;
        library->tracks[i].media = NULL;
        library->tracks[i].media_owned = true;
    }
    for (unsigned i = 0; i < library->collection_count; i++) {
        pearl_collection *group = &library->collections[i];
        unsigned kept = 0;
        for (unsigned n = 0; n < group->count; n++) {
            if (pearl_track_playable(library, group->tracks[n])) group->tracks[kept++] = group->tracks[n];
        }
        group->count = kept;
    }
}
