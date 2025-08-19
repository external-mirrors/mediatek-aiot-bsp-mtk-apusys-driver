// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/of_device.h>

#include "apummu_cmn.h"
#include "apummu_plat.h"
#include "apummu_device.h"

static struct apummu_plat mt6897_drv = {
	.slb_wait_time                   = 0,
	.is_general_SLB_support          = true,
	.alloc_DRAM_FB_in_session_create = true,
	.ops = {},
};

static struct apummu_plat mt6989_drv = {
	.slb_wait_time                   = 0,
	.is_general_SLB_support          = true,
	.alloc_DRAM_FB_in_session_create = true,
	.ops = {},
};

static struct apummu_plat mt6878_drv = {
	.slb_wait_time			= 0,
	.is_general_SLB_support	= false,
	.alloc_DRAM_FB_in_session_create = true,
	.ops = {},
};

static struct apummu_plat mt6991_drv = {
	.slb_wait_time                   = 0,
	.is_general_SLB_support          = true,
	.alloc_DRAM_FB_in_session_create = false,
	.ops = {},
};

static struct apummu_plat mt6899_drv = {
	.slb_wait_time                   = 0,
	.is_general_SLB_support          = true,
	.alloc_DRAM_FB_in_session_create = false,
	.ops = {
		.rv_boot = mt6899_rv_boot,
	},
};

static struct apummu_plat mt8171_drv = {
	.slb_wait_time                   = 0,
	.is_general_SLB_support          = false,
	.alloc_DRAM_FB_in_session_create = false,
	.ops = {
		.rv_boot = mt8171_rv_boot,
	},
};

static struct apummu_plat mt8189_drv = {
	.slb_wait_time                   = 0,
	.is_general_SLB_support          = false,
	.alloc_DRAM_FB_in_session_create = false,
	.ops = {
		.rv_boot = mt8189_rv_boot,
	},
};

static const struct of_device_id apummu_of_match[] = {
	{ .compatible = "mediatek,rv-apummu",        .data = &mt6897_drv },
	{ .compatible = "mediatek,rv-apummu-mt6989", .data = &mt6989_drv },
	{ .compatible = "mediatek,rv-apummu-mt6878", .data = &mt6878_drv },
	{ .compatible = "mediatek,rv-apummu-mt6991", .data = &mt6991_drv },
	{ .compatible = "mediatek,rv-apummu-mt6899", .data = &mt6899_drv },
	{ .compatible = "mediatek,rv-apummu-mt8171", .data = &mt8171_drv },
	{ .compatible = "mediatek,rv-apummu-mt8189", .data = &mt8189_drv },
	{ /* end of list */ },
};

MODULE_DEVICE_TABLE(of, apummu_of_match);

const struct of_device_id *apummu_get_of_device_id(void)
{
	return apummu_of_match;
}
