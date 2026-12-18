/* transport: where the "cloud" lives. Two implementations:
 *   folder  - a local/network folder (EmuSync "SharedFolder" provider)
 *   rclone  - any rclone remote (Drive, Dropbox, OneDrive, S3, ...)
 * Everything above this layer only speaks file names. */
#pragma once
#ifndef SS_TRANSPORT_H
#define SS_TRANSPORT_H

#include "sync.h"

#define TRANSPORT_FOLDER 0
#define TRANSPORT_RCLONE 1
#define TRANSPORT_GDRIVE 2

/* both take a bare file name such as "game-stardew.zip" */
int transport_read(const Config* c, const char* name, const wchar_t* local_dst);
int transport_write(const Config* c, const char* name, const wchar_t* local_src);
int transport_delete(const Config* c, const char* name);
int transport_mirror(const Config* c,const char* from,const char* to,const wchar_t* local_src);
int transport_repair_mirror(const Config* c,const char* id);
/* copies one remote object to another (no data through us when the backend can) */
int transport_copy_remote(const Config* c, const char* from, const char* to);

/* connectivity check; returns 1 when the remote answers, 0 when it does not */
int transport_probe(const Config* c, wchar_t* message, int cch);

/* creates the destination when it is a plain folder (no-op for rclone) */
int transport_prepare(const Config* c);

const wchar_t* transport_rclone_binary(const Config* c);

#endif
