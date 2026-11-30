/* Copyright (c) 2026 Deotaland. SPDX-License-Identifier: Apache-2.0 */
/** Execute the actual mount helper against logical storage, including its final partial read. */
#include "appdata_mount.h"
#include "esp_vfs_fat.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned char data[8192+17];
static unsigned mounts,closes,reads;
static bool live,missing_handle;
static esp_err_t initial,second,read_error,close_error;
static size_t logical_size;
static void reset(void)
{
    memset(data,0xff,sizeof(data));mounts=closes=reads=0;live=false;missing_handle=false;
    initial=ESP_FAIL;second=ESP_OK;read_error=close_error=ESP_OK;logical_size=sizeof(data);
}
size_t wl_size(wl_handle_t handle){assert(live&&handle==7);return logical_size;}
esp_err_t wl_read(wl_handle_t handle,size_t offset,void *out,size_t size)
{
    assert(live&&handle==7&&offset+size<=logical_size);++reads;
    if(read_error!=ESP_OK)return read_error;
    memcpy(out,data+offset,size);return ESP_OK;
}
esp_err_t wl_unmount(wl_handle_t handle)
{assert(live&&handle==7);++closes;if(close_error==ESP_OK)live=false;return close_error;}
esp_err_t esp_vfs_fat_spiflash_mount_rw_wl(const char *base,const char *label,const esp_vfs_fat_mount_config_t *config,wl_handle_t *handle)
{
    assert(!live&&!strcmp(base,"/appdata")&&!strcmp(label,"appdata"));
    assert(config->format_if_mount_failed==(mounts==1));++mounts;
    if(!missing_handle){*handle=7;live=true;}
    return mounts==1?initial:second;
}
int main(void)
{
    wl_handle_t handle;
    reset();initial=ESP_OK;assert(sugarat_appdata_mount("/appdata","appdata",&handle)==ESP_OK&&handle==7&&mounts==1&&!reads&&!closes);
    reset();assert(sugarat_appdata_mount("/appdata","appdata",&handle)==ESP_OK&&handle==7&&mounts==2&&closes==1&&reads==3);
    for(size_t i=0;i<sizeof(data);++i){reset();data[i]=0;assert(sugarat_appdata_mount("/appdata","appdata",&handle)==ESP_FAIL&&handle==WL_INVALID_HANDLE&&mounts==1&&closes==1&&!live);}
    reset();read_error=ESP_ERR_INVALID_STATE;assert(sugarat_appdata_mount("/appdata","appdata",&handle)==read_error&&mounts==1&&closes==1&&handle==WL_INVALID_HANDLE);
    reset();close_error=ESP_ERR_INVALID_STATE;assert(sugarat_appdata_mount("/appdata","appdata",&handle)==close_error&&mounts==1&&handle==WL_INVALID_HANDLE);
    reset();initial=ESP_ERR_NO_MEM;assert(sugarat_appdata_mount("/appdata","appdata",&handle)==initial&&mounts==1&&!reads&&closes==1);
    reset();missing_handle=true;assert(sugarat_appdata_mount("/appdata","appdata",&handle)==ESP_FAIL&&mounts==1&&!reads&&!closes);
    reset();logical_size=0;assert(sugarat_appdata_mount("/appdata","appdata",&handle)==ESP_FAIL&&mounts==1&&closes==1);
    reset();second=ESP_FAIL;assert(sugarat_appdata_mount("/appdata","appdata",&handle)==ESP_FAIL&&mounts==2&&closes==2&&handle==WL_INVALID_HANDLE&&!live);
    puts("PASS: erased logical storage initializes once; every non-erased byte, read failure, mount failure and cleanup failure prevents destructive initialization");
}
