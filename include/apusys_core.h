/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2020 MediaTek Inc.
 */
#ifndef __APUSYS_CORE_H__
#define __APUSYS_CORE_H__
struct apusys_core_info {
	struct dentry *dbg_root;
};
/* declare init/exit func at other module */
int mdw_init(struct apusys_core_info *info);
void mdw_exit(void);
int edma_init(struct apusys_core_info *info);
void edma_exit(void);
int aps_init(struct apusys_core_info *info);
void aps_exit(void);
int mdla_init(struct apusys_core_info *info);
void mdla_exit(void);
int vpu_init(struct apusys_core_info *info);
void vpu_exit(void);
int mvpu_init(struct apusys_core_info *info);
void mvpu_exit(void);
int mnoc_init(struct apusys_core_info *info);
void mnoc_exit(void);
int apu_power_drv_init_np8(struct apusys_core_info *info);
void apu_power_drv_exit_np8(void);
int apupwr_init_tags(struct apusys_core_info *info);
void apupwr_exit_tags(void);
int debug_init(struct apusys_core_info *info);
void debug_exit(void);
int reviser_init(struct apusys_core_info *info);
void reviser_exit(void);
int apummu_init(struct apusys_core_info *info);
void apummu_exit(void);
int devapc_init(struct apusys_core_info *info);
void devapc_exit(void);
int apumem_init(struct apusys_core_info *info);
void apumem_exit(void);
int sw_logger_init(struct apusys_core_info *info);
void sw_logger_exit(void);
int hw_logger_init(struct apusys_core_info *info);
void hw_logger_exit(void);
int apu_rproc_init(struct apusys_core_info *info);
void apu_rproc_exit(void);
int apu_smmu_device_init(struct apusys_core_info *info);
void apu_smmu_device_exit(void);
int apu_pbm_drv_init(struct apusys_core_info *info);
void apu_pbm_drv_exit(void);
int apu_power_top_on_np8(void);
void apu_power_top_off_np8(void);

/*
 * APUSYS_FEATURE_SET_MDLA comes from the Makefile and marks a build that
 * carries the MDLA data path only; the subsystems it leaves out are not
 * linked in, so their entry points must go with them.  APUSYS_MVPU is a
 * separate switch: MT8894 wants the mdla set but keeps MVPU.
 */

/*
 * init function at other modulses
 * call init function in order at apusys.ko init stage
 */
static int (*apusys_init_func[])(struct apusys_core_info *) = {
#ifndef APUSYS_FEATURE_SET_MDLA
	sw_logger_init,
#endif
	hw_logger_init,
//	apupwr_init_tags,
	apu_power_drv_init_np8,
#ifndef APUSYS_FEATURE_SET_MDLA
	devapc_init,
	mnoc_init,
#endif
	reviser_init,
	apummu_init,
	apumem_init,
	mdw_init,
	edma_init,
#ifndef APUSYS_FEATURE_SET_MDLA
	aps_init,
#endif
	mdla_init,
#if IS_ENABLED(CONFIG_MTK_APUSYS_VPU)
	vpu_init,
#endif
#if IS_ENABLED(CONFIG_MTK_APUSYS_DEBUG)
	debug_init,
#endif
#ifdef APUSYS_MVPU
	mvpu_init,
#endif
#ifndef APUSYS_FEATURE_SET_MDLA
	apu_smmu_device_init,
#endif
	apu_pbm_drv_init,
	apu_rproc_init,
};

/*
 * exit function at other modulses
 * call exit function in order at apusys.ko exit stage
 */
static void (*apusys_exit_func[])(void) = {
	apu_rproc_exit,
	apu_pbm_drv_exit,
#ifndef APUSYS_FEATURE_SET_MDLA
	apu_smmu_device_exit,
#endif
	/*
	 * mvpu_exit() used to sit under CONFIG_MTK_APUSYS_DEBUG, so mvpu_init()
	 * ran without a matching exit whenever that was off.  It belongs with
	 * mvpu_init(), which is what gates whether mvpu is linked in at all.
	 */
#ifdef APUSYS_MVPU
	mvpu_exit,
#endif
#if IS_ENABLED(CONFIG_MTK_APUSYS_DEBUG)
	debug_exit,
#endif
#if IS_ENABLED(CONFIG_MTK_APUSYS_VPU)
	vpu_exit,
#endif
	mdla_exit,
	edma_exit,
#ifndef APUSYS_FEATURE_SET_MDLA
	aps_exit,
#endif
	mdw_exit,
	apumem_exit,
	reviser_exit,
	apummu_exit,
#ifndef APUSYS_FEATURE_SET_MDLA
	mnoc_exit,
	devapc_exit,
#endif
	apu_power_drv_exit_np8,
//	apupwr_exit_tags,
	hw_logger_exit,
#ifndef APUSYS_FEATURE_SET_MDLA
	sw_logger_exit,
#endif
};
#endif
