# common part
EXTRA_CFLAGS += -I$(top)/drivers/devfreq/
EXTRA_CFLAGS += -I$(top)/drivers/soc/mediatek/
EXTRA_CFLAGS += -I$(top)/drivers/misc/mediatek/include
EXTRA_CFLAGS += -I$(top)/debug/
# for mtk_sip_svc.h
EXTRA_CFLAGS += -I$(kernel_top)/include/linux/soc/mediatek/
EXTRA_CFLAGS += -I$(kernel_top)/drivers/devfreq/
EXTRA_CFLAGS += -DCONFIG_MTK_APUSYS_APPEND_IOMMU_PAGE_TBL=1

# apusys power driver v2.5
EXTRA_CFLAGS += -I$(top)/include/
EXTRA_CFLAGS += -I$(top)/power/2.5/inc/
SRC := 2.5/common/apu-clk.o 2.5/common/apu-common.o 2.5/common/apu-regulator.o 2.5/common/apu-rpc.o 2.5/common/apu-of.o 2.5/common/apu-plat.o  2.5/common/apu-driver.o 2.5/common/apu-dbg.o 2.5/common/apu-trace.o
SRC += 2.5/governor/gov-apusys.o 2.5/governor/gov-user.o 2.5/governor/common.o 2.5/governor/gov-constrain.o 2.5/governor/gov-apusys-pe.o
SRC += 2.5/devices/dev-freq-core.o 2.5/devices/dev-freq-conn.o 2.5/devices/dev-freq-vpu.o 2.5/devices/dev-freq-mdla.o 2.5/devices/dev-cb.o 2.5/devices/dev-freq-iommu.o 2.5/devices/dev-vb.o
SRC += 2.5/backward_compatible/apu_power_table.o

# apusys power driver v3.0
EXTRA_CFLAGS += -I$(top)/power/
EXTRA_CFLAGS += -I$(top)/power/3.0/inc/
EXTRA_CFLAGS += -I$(top)/power/3.0/inc/platform/
SRC += 3.0/aputop_drv.o
SRC += 3.0/aputop_rpmsg.o

ifneq ($(wildcard $(top)/power/3.0/platform/mt8171_aputop.c),)
subdir-EXTRA_CFLAGS += -DMT8171_PLAT_DATA
SRC += 3.0/platform/mt8171_aputop.o
SRC += 3.0/platform/mt8171_ao.o
endif
ifneq ($(wildcard $(top)/power/3.0/platform/mt8171_pwr_func.c),)
SRC += 3.0/platform/mt8171_pwr_func.o
endif

ifneq ($(wildcard $(top)/power/3.0/platform/mt8189_aputop.c),)
subdir-EXTRA_CFLAGS += -DMT8189_PLAT_DATA
SRC += 3.0/platform/mt8189_aputop.o
SRC += 3.0/platform/mt8189_ao.o
endif
ifneq ($(wildcard $(top)/power/3.0/platform/mt8189_pwr_func.c),)
SRC += 3.0/platform/mt8189_pwr_func.o
endif

EXTRA_CFLAGS += -I$(top)/apusys_rv/
EXTRA_CFLAGS += -I$(top)/ipi/
SRC += apu_loadimage.o

SRC += apu_top_entry.o

ifneq (,$(findstring aging,$(PROJECT_DTB_NAMES)))
subdir-EXTRA_CFLAGS += -DAGING_MARGIN
endif

ifeq ($(CONFIG_DEVFREQ_THERMAL),y)
SRC += 3.0/apu_devfreq_cooling.o
ifneq ($(wildcard $(top)/power/3.0/platform/mt8189_apu_devfreq_cooling.c),)
SRC += 3.0/platform/mt8189_apu_devfreq_cooling.o
endif
ifneq ($(wildcard $(top)/power/3.0/platform/mt8171_apu_devfreq_cooling.c),)
SRC += 3.0/platform/mt8171_apu_devfreq_cooling.o
endif
endif
obj-m += apu_top_np8.o
apu_top_np8-objs = $(SRC)
