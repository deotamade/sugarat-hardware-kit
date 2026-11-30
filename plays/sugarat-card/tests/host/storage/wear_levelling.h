/* Host adapter for the wear-levelled logical storage API. */
#pragma once
#include "esp_err.h"
#include <stddef.h>
typedef int wl_handle_t;
#define WL_INVALID_HANDLE -1
size_t wl_size(wl_handle_t handle);
esp_err_t wl_read(wl_handle_t handle,size_t offset,void *out,size_t size);
esp_err_t wl_unmount(wl_handle_t handle);
