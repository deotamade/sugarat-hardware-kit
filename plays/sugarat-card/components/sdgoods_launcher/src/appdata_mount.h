/* Copyright (c) 2026 Deotaland. SPDX-License-Identifier: Apache-2.0 */
/** FAT mounting with first-use initialization restricted to erased logical storage. */
#pragma once
#include "esp_err.h"
#include "wear_levelling.h"

/** Mount a FAT volume without replacing existing contents. The caller serializes all volume access.
 * @param base_path - VFS mount path.
 * @param label - FAT partition label.
 * @param handle - Receives the mounted wear-levelling handle on success; invalid on failure.
 * @returns ESP_OK after mounting, or a mount/read/cleanup error. Failed cleanup prevents initialization.
 */
esp_err_t sugarat_appdata_mount(const char *base_path,const char *label,wl_handle_t *handle);
