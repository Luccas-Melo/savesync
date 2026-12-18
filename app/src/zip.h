/* zip: thin wrapper over miniz (public domain / MIT), no external runtime. */
#pragma once
#ifndef SS_ZIP_H
#define SS_ZIP_H

#ifdef _WIN32
#include <windows.h>
#endif

/* Zips every file under srcDir (recursive) into zipPath.
 * Returns 1 on success. */
int zip_create_dir(const wchar_t* srcDir, const wchar_t* zipPath);

/* Extracts zipPath into destDir. When force_mtime is set, every extracted file
 * and directory gets that timestamp - this is how the sync state stays stable
 * across machines (same trick EmuSync uses). */
int zip_extract(const wchar_t* zipPath, const wchar_t* destDir, const FILETIME* force_mtime);

#endif

#include "v2.h"
int zip_manifest(const wchar_t* path,V2Manifest* out);
int zip_replace_dir(const wchar_t* zipPath, const wchar_t* destDir, const FILETIME* mtime);
