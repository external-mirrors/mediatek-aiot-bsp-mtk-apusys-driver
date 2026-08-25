// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 *
 * The APUSYS remoteproc driver calls into the MVPU config and software
 * logger subsystems unconditionally, but neither of them is built on
 * MT8894.  Provide no-op definitions here instead of making every call site
 * conditional, so that dropping those subsystems stays a build-level
 * decision.
 */

#include <linux/platform_device.h>

#include "apu.h"

int mvpu_config_init(struct mtk_apu *apu)
{
	return 0;
}

int mvpu_config_remove(struct mtk_apu *apu)
{
	return 0;
}

int sw_logger_config_init_np8(struct mtk_apu *apu)
{
	return 0;
}

int sw_logger_ipi_init(struct mtk_apu *apu)
{
	return 0;
}

void sw_logger_ipi_remove(struct mtk_apu *apu)
{
}
