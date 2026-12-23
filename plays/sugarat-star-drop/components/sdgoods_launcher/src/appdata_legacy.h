/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "esp_partition.h"

/** Convert a supported stock badge volume to the 16 MiB wear-levelling layout before mounting appdata.
 * The caller serializes partition access. A failed copy retains its checkpoint for the next startup.
 * @param part Live appdata partition descriptor.
 * @returns ESP_OK when regular mounting can proceed, or an error when migration could not finish.
 */
esp_err_t sdgoods_appdata_migrate_legacy(const esp_partition_t *part);

/** Report whether appdata has never held a file system: every data sector is erased and the
 * wear-levelling tail is erased or an unused fresh state. Only such a volume may be formatted on mount.
 * @param part Live appdata partition descriptor.
 * @param blank Receives true only for a never-formatted 16 MiB appdata volume.
 * @returns ESP_OK when the check completed, or the flash read or allocation error.
 */
esp_err_t sdgoods_appdata_check_blank(const esp_partition_t *part, bool *blank);
