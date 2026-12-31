/*
 * Copyright (c) 2026 ld50themetaler
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>

#define LOTOM_TB_MIN_CPI 200
#define LOTOM_TB_MAX_CPI 3200

#ifndef CONFIG_LOTOM_TB_DEFAULT_CPI
#define CONFIG_LOTOM_TB_DEFAULT_CPI 800
#endif

uint32_t lotom_get_active_cpi(void);
