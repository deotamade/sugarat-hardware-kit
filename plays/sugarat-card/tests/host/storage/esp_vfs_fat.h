/* Host adapter for the FAT mount operation and its initialization flag. */
#pragma once
#include "wear_levelling.h"
#include <stdbool.h>
typedef struct {bool format_if_mount_failed;int max_files;size_t allocation_unit_size;} esp_vfs_fat_mount_config_t;
esp_err_t esp_vfs_fat_spiflash_mount_rw_wl(const char *base,const char *label,const esp_vfs_fat_mount_config_t *config,wl_handle_t *handle);
