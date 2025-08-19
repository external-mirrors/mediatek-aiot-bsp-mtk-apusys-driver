# common part
ccflags-y += -I$(srctree)/drivers/devfreq/
ccflags-y += -I$(srctree)/drivers/soc/mediatek/
ccflags-y += -I$(srctree)/drivers/misc/mediatek/include
ccflags-y += -I$(srctree)/drivers/misc/mediatek/apusys/debug/
# for mtk_sip_svc.h
ccflags-y += -I$(srctree)/include/linux/soc/mediatek/

# apusys power driver v2.5
ccflags-y += -I$(srctree)/drivers/misc/mediatek/apusys/include/
ccflags-y += -I$(srctree)/drivers/misc/mediatek/apusys/power/2.5/inc/
SRC := 2.5/common/apu-clk.o 2.5/common/apu-common.o 2.5/common/apu-regulator.o 2.5/common/apu-rpc.o 2.5/common/apu-of.o 2.5/common/apu-plat.o  2.5/common/apu-driver.o 2.5/common/apu-dbg.o 2.5/common/apu-trace.o
SRC += 2.5/governor/gov-apusys.o 2.5/governor/gov-user.o 2.5/governor/common.o 2.5/governor/gov-constrain.o 2.5/governor/gov-apusys-pe.o
SRC += 2.5/devices/dev-freq-core.o 2.5/devices/dev-freq-conn.o 2.5/devices/dev-freq-vpu.o 2.5/devices/dev-freq-mdla.o 2.5/devices/dev-cb.o 2.5/devices/dev-freq-iommu.o 2.5/devices/dev-vb.o
SRC += 2.5/backward_compatible/apu_power_table.o

# apusys power driver v3.0
ccflags-y += -I$(srctree)/drivers/misc/mediatek/apusys/power/
ccflags-y += -I$(srctree)/drivers/misc/mediatek/apusys/power/3.0/inc/
ccflags-y += -I$(srctree)/drivers/misc/mediatek/apusys/power/3.0/inc/platform/
SRC += 3.0/aputop_drv.o
SRC += 3.0/aputop_rpmsg.o

ifneq ($(wildcard $(srctree)/drivers/misc/mediatek/apusys/power/3.0/platform/mt8171_aputop.c),)
subdir-ccflags-y += -DMT8171_PLAT_DATA
SRC += 3.0/platform/mt8171_aputop.o
SRC += 3.0/platform/mt8171_ao.o
endif
ifneq ($(wildcard $(srctree)/drivers/misc/mediatek/apusys/power/3.0/platform/mt8171_pwr_func.c),)
SRC += 3.0/platform/mt8171_pwr_func.o
endif

ifneq ($(wildcard $(srctree)/drivers/misc/mediatek/apusys/power/3.0/platform/mt8189_aputop.c),)
subdir-ccflags-y += -DMT8189_PLAT_DATA
SRC += 3.0/platform/mt8189_aputop.o
SRC += 3.0/platform/mt8189_ao.o
endif
ifneq ($(wildcard $(srctree)/drivers/misc/mediatek/apusys/power/3.0/platform/mt8189_pwr_func.c),)
SRC += 3.0/platform/mt8189_pwr_func.o
endif

ifneq ($(CONFIG_MTK_APUSYS_KERNEL_LOAD_IMAGE),)
ccflags-y += -I$(srctree)/drivers/misc/mediatek/apusys/apusys_rv/
ccflags-y += -I$(srctree)/drivers/misc/mediatek/apusys/ipi/
SRC += apu_loadimage.o
endif

SRC += apu_top_entry.o

ifneq (,$(findstring aging,$(PROJECT_DTB_NAMES)))
subdir-ccflags-y += -DAGING_MARGIN
endif

ifeq ($(CONFIG_DEVFREQ_THERMAL),y)
SRC += 3.0/apu_devfreq_cooling.o
ifneq ($(wildcard $(srctree)/drivers/misc/mediatek/apusys/power/3.0/platform/mt8189_apu_devfreq_cooling.c),)
SRC += 3.0/platform/mt8189_apu_devfreq_cooling.o
endif
ifneq ($(wildcard $(srctree)/drivers/misc/mediatek/apusys/power/3.0/platform/mt8171_apu_devfreq_cooling.c),)
SRC += 3.0/platform/mt8171_apu_devfreq_cooling.o
endif
endif
obj-$(CONFIG_MTK_APUSYS_SUPPORT) += apu_top.o
apu_top-objs = $(SRC)
