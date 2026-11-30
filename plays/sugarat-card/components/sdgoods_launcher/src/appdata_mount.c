/* Copyright (c) 2026 Deotaland. SPDX-License-Identifier: Apache-2.0 */
/** Inspect all usable wear-levelled bytes before permitting a first FAT filesystem. */
#include "appdata_mount.h"
#include "esp_vfs_fat.h"
#include <stdbool.h>
#include <stdint.h>

static esp_err_t erased(wl_handle_t handle,bool *blank)
{
    uint8_t bytes[4096];size_t size=wl_size(handle);*blank=false;
    if(!size)return ESP_FAIL;
    for(size_t offset=0;offset<size;) {
        size_t count=size-offset<sizeof(bytes)?size-offset:sizeof(bytes);
        esp_err_t result=wl_read(handle,offset,bytes,count);
        if(result!=ESP_OK)return result;
        for(size_t i=0;i<count;++i)if(bytes[i]!=0xff)return ESP_OK;
        offset+=count;
    }
    *blank=true;return ESP_OK;
}
esp_err_t sugarat_appdata_mount(const char *base_path,const char *label,wl_handle_t *handle)
{
    *handle=WL_INVALID_HANDLE;
    esp_vfs_fat_mount_config_t config={.format_if_mount_failed=false,.max_files=8,.allocation_unit_size=4096};
    wl_handle_t mounted=WL_INVALID_HANDLE;
    esp_err_t result=esp_vfs_fat_spiflash_mount_rw_wl(base_path,label,&config,&mounted);
    if(result==ESP_OK){*handle=mounted;return ESP_OK;}
    bool blank=false;
    if(mounted!=WL_INVALID_HANDLE) {
        /* ESP-IDF 5.5.4 retains this handle after a failed FAT mount; its logical range excludes WL metadata. */
        if(result==ESP_FAIL) {
            esp_err_t checked=erased(mounted,&blank);
            if(checked!=ESP_OK)result=checked;
        }
        esp_err_t closed=wl_unmount(mounted);
        if(closed!=ESP_OK)return closed;
    }
    if(!blank)return result;
    config.format_if_mount_failed=true;mounted=WL_INVALID_HANDLE;
    result=esp_vfs_fat_spiflash_mount_rw_wl(base_path,label,&config,&mounted);
    if(result==ESP_OK){*handle=mounted;return ESP_OK;}
    if(mounted!=WL_INVALID_HANDLE) {
        esp_err_t closed=wl_unmount(mounted);
        if(closed!=ESP_OK)return closed;
    }
    return result;
}
