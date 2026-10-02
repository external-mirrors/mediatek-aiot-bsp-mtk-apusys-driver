/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef APU_LOADIMAGE_H
#define APU_LOADIMAGE_H

#include <apu.h>

#include <linux/firmware.h>
#include <linux/of_reserved_mem.h>
#include <linux/of_address.h>

#define ROUNDUP(a, b) (((a) + ((b)-1)) & ~((b)-1))

#define APUSYS_MEM_ALIGN		(0x10000)	/* 64K (minimal size for EMI MPU) */
#define APUSYS_AEE_COREDUMP_MEM_ALIGN 0x10000  /* 64K (minimal size for EMI MPU) */
#define APUSYS_IOVA_PAGE		(0x4000)	/* secure iova page table size*/

#ifdef APU_SMMU_SUPPORT
#define APUSYS_SEC_MEM_ALIGN 0x200000   /* 2M (for SMMU stage 2 mapping alignment) */
/* BL31's mtk_iommu_linear_secure_map() rejects a PA not aligned to 2M blocks */
#define APUSYS_MEM_IOVA_ALIGN	(0x200000)	/* 2M (for secure iova mapping) */
#else
#define APUSYS_SEC_MEM_ALIGN 0x100000   /* 1M (for secure IOMMU IOVA mapping alignment) */
#define APUSYS_MEM_IOVA_ALIGN	(0x100000)	/* 1M (for secure iova mapping) */
#endif /* APU_SMMU_SUPPORT */

#define APUSYS_IMG_SIZE	(0x300000) /* 3M //platform/mediatek/mt6897/include/platform/apusys_rv_plat.h/*/
#ifdef APUSYS_IMG_SIZE
#define USE_APUSYS_IMG_SZ (1)
#else
#define USE_APUSYS_IMG_SZ (0)
#define APUSYS_IMG_SIZE (0)
#endif /* APUSYS_IMG_SIZE */

/* apusys_rv loader function implemented by platform */
int apu_load_apusys_rv_img(char *rv_compat);
int apu_load_get_mem_info(struct mtk_apu *apu);
int apu_load_check_sapu_datamem_size(void);

#endif /*APU_LOADIMAGE_H*/
