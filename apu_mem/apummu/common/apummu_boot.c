// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include "apummu_cmn.h"
#include "apummu_drv.h"
#include "apummu_boot.h"

extern struct apummu_dev_info *g_adv;


int rv_boot(u32 uP_seg_output, u8 uP_hw_thread,
	u32 logger_seg_output, enum eAPUMMUPAGESIZE logger_page_size,
	u32 XPU_seg_output, enum eAPUMMUPAGESIZE XPU_page_size)
{
	if (g_adv == NULL || g_adv->plat.ops.rv_boot == NULL) {
		AMMU_LOG_ERR("Invalid g_adv\n");
		return -EINVAL;
	}
	return g_adv->plat.ops.rv_boot(uP_seg_output, uP_hw_thread, logger_seg_output,
		logger_page_size, XPU_seg_output, XPU_page_size);
}

