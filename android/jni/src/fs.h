/* Files and folders in the app's files folder
 * (Android/data/systems.hiraeth.ensoradio/files/), as on Linux. */
#ifndef ENSO_FS_H
#define ENSO_FS_H

#include <stddef.h>

typedef struct {
    char data[1024]; /* ends in '/' */
    char import_dir[1024];
    char stations[1024];
    char added_m3u[1024];
    char edits[1024]; /* edits.txt: the user's changes to stations */
} fs_paths;

extern fs_paths PATHS;

/* Fills PATHS from the files folder (ending in '/'). */
void fs_set_dir(const char *data);

void fs_mkdir(const char *path);
int fs_exists(const char *path);
/* Replace a file's contents (via a .tmp file). 0 on success. */
int fs_write_file(const char *path, const char *data, size_t len);
/* Append text, adding a newline first if the file doesn't end in one.
 * Creates the file with `header` first if it doesn't exist. 0 on success. */
int fs_append(const char *path, const char *text, const char *header);
/* dir_list_fn for core/ sources. */
int fs_list_dir(const char *dir, void (*emit)(const char *name, void *ud), void *ud);

#endif
