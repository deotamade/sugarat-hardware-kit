/* SPDX-License-Identifier: Apache-2.0 */
#pragma once
#include "sdgoods_gesture.h"
#include "sdgoods_input.h"
#include "sdgoods_board.h"
#include "sdgoods_cc.h"
#include "sdgoods_app_sdk.h"
#define sugarat_exit_override __wrap_sdgoods_launcher_return_to_launcher
#define sugarat_exit_original __real_sdgoods_launcher_return_to_launcher
