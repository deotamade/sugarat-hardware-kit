/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include <stdbool.h>
#include "esp_err.h"

/** Start the single-client Sugarat Helm BLE peripheral. */
esp_err_t helm_ble_start(void);

/** Whether a client is subscribed to control notifications. */
bool helm_ble_subscribed(void);

/** Send normalized rudder and throttle. Invalid controls are sent at neutral. */
void helm_ble_send(bool ready, bool start, bool paused, float steer, float throttle, float roll, float pitch);
