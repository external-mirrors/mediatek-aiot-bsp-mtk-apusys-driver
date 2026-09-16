#
# Copyright (C) 2019 MediaTek Inc.
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 2 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#

SRC := $(shell pwd)
top := $(src)
kernel_top := $(KERNEL_SRC)
export top
export kernel_top


# APUSYS feature set.  The recipe picks it from the machine's SoC.
#   full - every subsystem this driver carries (MT8171, MT8189/MT8391, MT8366)
#   mdla - MDLA data path only.  MT8894 exposes neither the MNOC nor the DEVAPC
#          block, carries no VPU/APS engine, drives the SMMU through the
#          in-tree arm-smmu-v3 driver and logs through hw_logger, so those
#          subsystems have no ATF or firmware side left to talk to.
APUSYS_FEATURE_SET ?= full
ifneq ($(APUSYS_FEATURE_SET),full)
ccflags-y += -DAPUSYS_FEATURE_SET_MDLA
endif

# MVPU is orthogonal to the feature set above: MT8894 needs the mdla set but
# its uP firmware does advertise MVPU (handshake dev_bmp bit 6), so it has to
# be switchable back on.  Only the v2.5 platform data is built -- mt6991, and
# therefore MT8894, is MVPU 2.5a.
ifeq ($(APUSYS_FEATURE_SET),full)
APUSYS_MVPU ?= y
else
APUSYS_MVPU ?= n
endif
ifeq ($(APUSYS_MVPU),y)
ccflags-y += -DAPUSYS_MVPU
endif

# The MediaTek SLBC, peak-power-budget and AEE headers ship with the ALPS
# kernel but not with every AIoT one.  _compat/ carries stubs for them; enable
# it only where the kernel does not provide the real headers, otherwise the
# stubs would shadow them.
ifeq ($(APUSYS_COMPAT_HEADERS),y)
ccflags-y += -I$(src)/_compat/
endif

# Kernels past 6.6 stopped providing these transitively.  Force-including them
# is a no-op where they already come in through another chain.
ccflags-y += -include linux/platform_device.h -include linux/dma-buf.h
ccflags-y += -include linux/dma-heap.h -include linux/of.h
ccflags-y += -include linux/vmalloc.h -include linux/string.h

# Kernel API shims.  Force-included so no source file has to ask for it; see
# the header for what differs between the 6.6 and 7.x kernels this builds on.
ccflags-y += -include $(top)/include/apusys_kcompat.h

# config
ifeq ($(APUSYS_FEATURE_SET),full)
CONFIG_MTK_APUSYS_VPU = y
else
CONFIG_MTK_APUSYS_VPU = n
endif
CONFIG_MTK_APUSYS_DEBUG = n
CONFIG_MTK_APUSYS_VPU_DEBUG = n
#CONFIG_FTRACE = y
#CONFIG_DEBUG_FS = y
ifeq ($(CONFIG_DEBUG_FS),y)
CONFIG_MTK_APUSYS_DEBUG = y
# The VPU tracing objects reference the VPU driver, so they can only be built
# where the VPU driver itself is.
CONFIG_MTK_APUSYS_VPU_DEBUG = $(CONFIG_MTK_APUSYS_VPU)
endif
ifeq ($(CONFIG_MTK_APUSYS_VPU),y)
ccflags-y += -DCONFIG_MTK_APUSYS_VPU
endif
#ccflags-y += -DCONFIG_FTRACE
ifeq ($(CONFIG_DEBUG_FS),y)
ccflags-y += -DCONFIG_MTK_APUSYS_DEBUG
ccflags-y += -DCONFIG_MTK_APUSYS_VPU_DEBUG
ccflags-y += -DCONFIG_DEBUG_FS
endif

# assign value
UTIL_DIR = util

# declare apusys version
APUSYS_VERSION_MIDWARE = 2.0
APUSYS_VERSION_SAMPLE = 2.0
APUSYS_VERSION_DEBUG = 1.0
APUSYS_VERSION_MNOC = 1.5
APUSYS_VERSION_VPU = 4.5
APUSYS_VERSION_REVISER = 2.0

# target object
obj-m += apusys_np8.o

# common include path
ccflags-y += -I$(src)/include/
ccflags-y += -I$(src)/drivers/misc/mediatek/geniezone/public/
# for mtk_sip_svc.h
ccflags-y += -I$(KERNEL_SRC)/include/linux/soc/mediatek/

ccflags-y += -I$(KERNEL_SRC)/include/

ccflags-y += -I$(KERNEL_SRC)/drivers/misc/mediatek/iommu/

# core makefile
apusys_np8-objs += core/apusys_core.o

# middleware makefile
ccflags-y += -I$(src)/drivers/staging/android/ion
ccflags-y += -I$(src)/drivers/misc/mediatek/include/
ccflags-y += -I$(src)/drivers/misc/mediatek/include/mt-plat/
ccflags-y += -I$(src)/drivers/misc/mediatek/slbc/
ccflags-y += -I$(src)/debug/
ccflags-y += -I$(src)/midware/$(APUSYS_VERSION_MIDWARE)/
ccflags-y += -I$(src)/midware/$(APUSYS_VERSION_MIDWARE)/ap/
ccflags-y += -I$(src)/midware/$(APUSYS_VERSION_MIDWARE)/ap/sample/
ccflags-y += -I$(src)/midware/$(APUSYS_VERSION_MIDWARE)/rv/
ccflags-y += -I$(src)/midware/$(APUSYS_VERSION_MIDWARE)/ext/
ccflags-y += -I$(src)/midware/$(APUSYS_VERSION_MIDWARE)/cmd/
ccflags-y += -I$(src)/$(UTIL_DIR)/

apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_mem_drv.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_mem_rsc.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_drv.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_ctx.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_dev.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_ioctl.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_mem.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_mem_dma.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_mem_aram.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_mem_pool.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_cmd.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/cmd/mdw_cmd_v2.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/cmd/mdw_cmd_v3.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/cmd/mdw_cmd_v4.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/cmd/mdw_cmd_cmn.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_cmn.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_hs.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_sysfs.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_dbg.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_import.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/mdw_util.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ap/mdw_ap.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ap/mdw_ap_cmd.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ap/mdw_ap_sched.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ap/mdw_ap_dispr.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ap/mdw_ap_queue.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ap/mdw_ap_queue_deadline.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ap/mdw_ap_queue_norm.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ap/mdw_ap_rsc.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ap/mdw_ap_tag.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ap/sample/mdw_sample.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/rv/mdw_rv.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/rv/mdw_rv_cmd_v2.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/rv/mdw_rv_cmd_v3.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/rv/mdw_rv_cmd_v4.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/rv/mdw_rv_dev.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/rv/mdw_rv_tag.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/rv/mdw_rv_pb.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ext/mdw_ext.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ext/mdw_ext_ioctl.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ext/mdw_ext_cmd.o
apusys_np8-objs += midware/$(APUSYS_VERSION_MIDWARE)/ext/mdw_ext_hs.o

# support trace
CFLAGS_mtk_apu_events.o	:= -I$(src)
apusys_np8-$(CONFIG_FTRACE) += $(UTIL_DIR)/apusys_trace.o
apusys_np8-objs += $(UTIL_DIR)/apu_bmap.o

# edma driver makefile
apusys_np8-objs += edma/edma_driver.o
apusys_np8-objs += edma/edma_dbgfs.o
apusys_np8-objs += edma/edma_cmd_hnd.o
apusys_np8-objs += edma/edma_plat_device.o
apusys_np8-objs += edma/edma_v20.o
apusys_np8-objs += edma/edma_v30.o
apusys_np8-objs += edma/edma_rv.o
#apusys_np8-objs += edma/apusys_power_dummy.o

# apu_mem driver makefile
APU_MEM_ROOT=$(src)/apu_mem
ccflags-y   += -I$(APU_MEM_ROOT)
apusys_np8-objs += apu_mem/apu_mem_export.o

# reviser driver makefile
REVISER=$(src)
REVISER_PLAT=apu_mem/reviser/$(APUSYS_VERSION_REVISER)/platform
REVISER_COMN=apu_mem/reviser/$(APUSYS_VERSION_REVISER)/common

ccflags-y += -I$(REVISER)/$(REVISER_PLAT)
ccflags-y += -I$(REVISER)/$(REVISER_COMN)
ccflags-y += -I$(REVISER)/$(REVISER_PLAT)/v_1_0

apusys_np8-objs += $(REVISER_COMN)/reviser_drv.o
apusys_np8-objs += $(REVISER_COMN)/reviser_dbg.o
apusys_np8-objs += $(REVISER_COMN)/reviser_export.o
apusys_np8-objs += $(REVISER_COMN)/reviser_import.o
apusys_np8-objs += $(REVISER_COMN)/reviser_hw_mgt.o
apusys_np8-objs += $(REVISER_COMN)/reviser_mem.o
apusys_np8-objs += $(REVISER_COMN)/reviser_power.o
apusys_np8-objs += $(REVISER_COMN)/reviser_table_mgt.o
apusys_np8-objs += $(REVISER_COMN)/reviser_remote.o
apusys_np8-objs += $(REVISER_COMN)/reviser_remote_cmd.o

apusys_np8-objs += $(REVISER_PLAT)/reviser_device.o
apusys_np8-objs += $(REVISER_PLAT)/reviser_plat.o

apusys_np8-objs += $(REVISER_PLAT)/v_1_0/reviser_hw_v1_0.o
apusys_np8-objs += $(REVISER_PLAT)/v_1_0/reviser_plat_v1_0.o
apusys_np8-objs += $(REVISER_PLAT)/v_1_0/reviser_reg_v1_0.o
apusys_np8-objs += $(REVISER_PLAT)/v_rv/reviser_hw_vrv.o
apusys_np8-objs += $(REVISER_PLAT)/v_rv/reviser_plat_vrv.o

# apummu driver makefile
APUMMU_ROOT=$(src)
APUMMU_PLAT=apu_mem/apummu/platform
APUMMU_COMN=apu_mem/apummu/common

ccflags-y += -I$(APUMMU_ROOT)/$(APUMMU_PLAT)
ccflags-y += -I$(APUMMU_ROOT)/$(APUMMU_COMN)

# apummu boot api
apusys_np8-objs += $(APUMMU_COMN)/apummu_boot.o
apusys_np8-objs += $(APUMMU_COMN)/apummu_rvbt.o

apusys_np8-objs += $(APUMMU_COMN)/apummu_drv.o
apusys_np8-objs += $(APUMMU_COMN)/apummu_dbg.o
apusys_np8-objs += $(APUMMU_COMN)/apummu_export.o
apusys_np8-objs += $(APUMMU_COMN)/apummu_import.o
apusys_np8-objs += $(APUMMU_COMN)/apummu_mem.o
apusys_np8-objs += $(APUMMU_COMN)/apummu_remote.o
apusys_np8-objs += $(APUMMU_COMN)/apummu_remote_cmd.o
apusys_np8-objs += $(APUMMU_COMN)/apummu_mgt.o

apusys_np8-objs += $(APUMMU_PLAT)/apummu_device.o
apusys_np8-objs += $(APUMMU_PLAT)/apummu_plat.o

# mnoc makefile
ccflags-y += -I$(src)/mnoc/$(APUSYS_VERSION_MNOC)/common/
ccflags-y += -I$(src)/mnoc/$(APUSYS_VERSION_MNOC)/platform/
ccflags-y += -I$(src)/mnoc/$(APUSYS_VERSION_MNOC)/utilities/
ccflags-y += -I$(src)/mnoc/$(APUSYS_VERSION_MNOC)/interface/

ifeq ($(APUSYS_FEATURE_SET),full)
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/common/mnoc_drv.o
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/common/mnoc_pmu.o
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/common/mnoc_tag.o
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/common/mnoc_rv.o
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/platform/mnoc_plat_device.o
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/platform/v1_50/mnoc_hw_v1_50.o
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/platform/v1_51/mnoc_hw_v1_51.o
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/platform/v1_52/mnoc_hw_v1_52.o
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/utilities/mnoc_util.o
ifneq (, $(CONFIG_MTK_QOS_FRAMEWORK))
ccflags-y += -I$(srctree)/drivers/misc/mediatek/qos/
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/common/mnoc_dbg.o
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/common/mnoc_qos.o
apusys_np8-objs += mnoc/$(APUSYS_VERSION_MNOC)/common/mnoc_qos_sys.o
endif
endif

# debug makefile
ccflags-y += -I$(src)/debug/$(APUSYS_VERSION_DEBUG)/common/
ccflags-y += -I$(src)/debug/$(APUSYS_VERSION_DEBUG)/interface/
ccflags-y += -I$(src)/debug/$(APUSYS_VERSION_DEBUG)/platform/

ifeq ($(CONFIG_MTK_APUSYS_DEBUG),y)
apusys_np8-objs += debug/apu_tags.o
apusys_np8-objs += debug/apu_tp.o

apusys_np8-objs += debug/$(APUSYS_VERSION_DEBUG)/common/debug_drv.o
apusys_np8-objs += debug/$(APUSYS_VERSION_DEBUG)/platform/debug_plat_device.o
apusys_np8-objs += debug/$(APUSYS_VERSION_DEBUG)/platform/debug_platform.o
endif

ccflags-y += -I$(src)/debug/
ccflags-y += -I$(src)/include/
ccflags-y += -I$(src)/midware/$(APUSYS_VERSION_MIDWARE)/

apusys_np8-objs += power/2.5/common/apu-tag.o
ccflags-y += -I$(src)/power/2.5/inc/
ccflags-y += -I$(src)/power/3.0/inc/
ccflags-y += -I$(src)/power/3.0/inc/platform/
obj-m += power/


# apusys power budget
ccflags-y += -I$(src)/drivers/misc/mediatek/pbm/
ccflags-y += -I$(src)/pbm/
apusys_np8-objs += pbm/apu_power_budget.o

# mdla
MDLA=$(src)
ccflags-y += -I$(src)/mdla/
apusys_np8-objs += $(shell cd $(MDLA) && find mdla -name "*.c" | sed 's/\.c/\.o/g')

# vpu
VPU = vpu/$(APUSYS_VERSION_VPU)
ccflags-y += -I$(src)/$(VPU)
ifeq ($(CONFIG_MTK_APUSYS_VPU_DEBUG),y)
apusys_np8-objs += $(VPU)/vpu_tag.o
apusys_np8-objs += $(VPU)/vpu_met.o
endif
ifeq ($(CONFIG_MTK_APUSYS_VPU),y)
apusys_np8-objs += $(VPU)/vpu_main.o
apusys_np8-objs += $(VPU)/vpu_algo.o
apusys_np8-objs += $(VPU)/vpu_cmd.o
apusys_np8-objs += $(VPU)/vpu_hw.o
apusys_np8-objs += $(VPU)/vpu_mem.o
apusys_np8-objs += $(VPU)/vpu_power.o
apusys_np8-objs += $(VPU)/vpu_cfg.o
apusys_np8-objs += $(VPU)/vpu_debug.o
apusys_np8-objs += $(VPU)/vpu_dump.o
endif

# devapc
ifeq ($(APUSYS_FEATURE_SET),full)
apusys_np8-objs += devapc/dapc.o
apusys_np8-objs += devapc/dapc_cfg.o
endif

# apusys rv
ccflags-y += -I$(src)/apusys_rv/
ccflags-y += -I$(src)/power/
apusys_np8-objs += apusys_rv/apu_config.o
apusys_np8-objs += apusys_rv/apu_coredump.o
apusys_np8-objs += apusys_rv/apu_excep.o
apusys_np8-objs += apusys_rv/apu_ipi.o
apusys_np8-objs += apusys_rv/apu_mbox.o
apusys_np8-objs += apusys_rv/apu_mem.o
apusys_np8-objs += apusys_rv/apu_rproc.o
apusys_np8-objs += apusys_rv/apu_procfs.o
apusys_np8-objs += apusys_rv/apu_timesync.o
apusys_np8-objs += apusys_rv/apu_deepidle.o
apusys_np8-objs += apusys_rv/apu_regdump.o
apusys_np8-objs += apusys_rv/apu_debug.o
apusys_np8-objs += apusys_rv/apusys_rv_tag.o
apusys_np8-objs += apusys_rv/aov_recovery.o
ifneq ($(APUSYS_FEATURE_SET),full)
apusys_np8-objs += apusys_rv/apusys_rv_stubs.o
endif

ifneq ($(wildcard $(src)/apusys_rv/2.0/mt8171_plat.c),)
subdir-ccflags-y += -DMT8171_APUSYS_RV_PLAT_DATA
apusys_np8-objs += apusys_rv/2.0/mt8171_plat.o
endif
ifneq ($(wildcard $(src)/apusys_rv/2.0/mt8189_plat.c),)
subdir-ccflags-y += -DMT8189_APUSYS_RV_PLAT_DATA
apusys_np8-objs += apusys_rv/2.0/mt8189_plat.o
endif
ifneq ($(wildcard $(src)/apusys_rv/3.0/mt6991_plat.c),)
subdir-ccflags-y += -DMT6991_APUSYS_RV_PLAT_DATA
apusys_np8-objs += apusys_rv/3.0/mt6991_plat.o
endif

# apusys ce
ccflags-y += -I$(src)/apusys_ce/
ccflags-y += -I$(src)/apusys_ce/1.0/
apusys_np8-objs += apusys_ce/apu_ce_excep.o
apusys_np8-objs += apusys_ce/1.0/apu_ce_excep_v1.o

# ipi
ccflags-y += -I$(src)/ipi/
ccflags-y += -I$(src)/drivers/rpmsg/
apusys_np8-objs += ipi/mtk_apu_rpmsg.o

# sw logger
ccflags-y += -I$(src)/sw_logger/
ifeq ($(APUSYS_FEATURE_SET),full)
apusys_np8-objs += sw_logger/sw_logger.o
endif

# mvpu
ccflags-y += -I$(src)/mvpu/common/
ccflags-y += -I$(src)/mvpu/platform/v2/
ifeq ($(APUSYS_MVPU),y)
ccflags-y += -I$(src)/mvpu/platform/v2/2.5/
# mvpu_plat.c only emits the tentative platdata definitions for the versions
# that are *not* linked in; without this the mt6991 platdata would resolve to
# a zeroed common symbol and ->ops would be NULL.
subdir-ccflags-y += -DMVPU_V25_PLAT_DATA
apusys_np8-objs += mvpu/common/mvpu_driver.o
apusys_np8-objs += mvpu/common/mvpu_plat.o
apusys_np8-objs += mvpu/common/mvpu_sysfs.o
apusys_np8-objs += mvpu/common/mvpu_config.o
apusys_np8-objs += mvpu/platform/v2/2.5/mvpu25_platdata.o
apusys_np8-objs += mvpu/platform/v2/2.5/mvpu25_ipi.o
apusys_np8-objs += mvpu/platform/v2/2.5/mvpu25_handler.o
apusys_np8-objs += mvpu/platform/v2/2.5/mvpu25_sec.o
apusys_np8-objs += mvpu/platform/v2/2.5/mvpu25_valid.o
endif


# aps
ccflags-y += -I$(src)/aps/
ifeq ($(APUSYS_FEATURE_SET),full)
apusys_np8-objs += aps/aps_driver.o
apusys_np8-objs += aps/aps_ipi.o
apusys_np8-objs += aps/aps_sysfs.o
endif

# hw logger
ccflags-y += -I$(src)/hw_logger/
apusys_np8-objs += hw_logger/hw_logger.o

# sapu
#obj-$(CONFIG_MTK_APUSYS_SUPPORT) += sapu/

# hw_sema
ccflags-y += -I$(src)/power/3.0/inc/

# smmu device driver
ifeq ($(APUSYS_FEATURE_SET),full)
apusys_np8-objs += secure_mem/smmu_device.o
endif

# aov
##ccflags-y += -I$(srctree)/drivers/misc/mediatek/apusys/aov
##ccflags-y += -I$(srctree)/drivers/misc/mediatek/apusys/include
##ccflags-y += -I$(srctree)/drivers/misc/mediatek/scp/include
##ccflags-y += -I$(srctree)/drivers/misc/mediatek/slbc
##ccflags-y += -I$(srctree)/drivers/iommu/arm/arm-smmu-v3
##
##AOV_SRC := aov/aov_init.o
##AOV_SRC += aov/plat/v1/aov_rpmsg_v1.o
##AOV_SRC += aov/plat/v1/aov_recovery_v1.o
##AOV_SRC += aov/plat/v2/aov_mem_service_v2.o
##AOV_SRC += aov/plat/v2/aov_recovery_v2.o
##AOV_SRC += aov/plat/aov_plat.o
##
##obj-$(CONFIG_MTK_APUSYS_SUPPORT) += apu_aov.o
##apu_aov-objs = $(AOV_SRC)
##

all:
	$(MAKE) -C $(KERNEL_SRC) M=$(SRC)
modules_install:
	$(MAKE) -C $(KERNEL_SRC) M=$(SRC) modules_install
clean:
	$(MAKE) -C $(KERNEL_SRC) M=$(SRC) clean