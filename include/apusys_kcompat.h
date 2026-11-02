/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 *
 * Kernel API shims for the out-of-tree APUSYS driver.
 *
 * One source tree is built against two kernels that are far apart:
 *
 *	6.6  - AIoT kernel used by Genio 720  (mt8391/mt8366/mt8171)
 *	7.2  - AIoT kernel used by Genio Pro 5100 (mt8894)
 *
 * Everything that differs between them is resolved here or behind a
 * LINUX_VERSION_CODE test at the site that needs it -- never behind a per-SoC
 * #ifdef, because both SoCs run the same code.  This header is force-included
 * from the Makefiles, so nothing has to #include it explicitly.
 *
 * Where a delta has a known upstream boundary the check names that release.
 * A few of them I could only bracket ("6.6 has the old spelling, 7.2 has the
 * new one"); those share APU_KERNEL_LEGACY.  Building against a kernel in
 * between means filling in the real boundary, not adding another #ifdef.
 */

#ifndef __APUSYS_KCOMPAT_H__
#define __APUSYS_KCOMPAT_H__

#include <linux/version.h>
#include <linux/dma-fence.h>
#include <linux/hrtimer.h>
#include <linux/min_heap.h>
#include <linux/platform_device.h>
#include <linux/soc/mediatek/mtk_sip_svc.h>

#define APU_KERNEL_LEGACY	(LINUX_VERSION_CODE < KERNEL_VERSION(6, 7, 0))

/*
 * The APUSYS SMC function IDs live in mtk_sip_svc.h on the AIoT kernel but not
 * upstream, so a kernel that has never carried an in-tree APUSYS driver does
 * not declare them.  Declaring them here keeps the SMC ABI in one place and
 * keeps the driver out-of-tree; the numbers are fixed by BL31.
 */
#ifndef MTK_SIP_APUSYS_CONTROL
#define MTK_SIP_APUSYS_CONTROL		MTK_SIP_SMC_CMD(0x51E)
#endif
#ifndef MTK_SIP_APUPWR_CONTROL
#define MTK_SIP_APUPWR_CONTROL		MTK_SIP_SMC_CMD(0x526)
#endif

/*
 * platform_driver::remove lost its return value in 6.11 (0edb555a65d1).  The
 * bodies here all have early-out error paths that want to return a code, so
 * keep them as-is and drop the value on the kernels that no longer take one.
 * A failing remove() is a bug either way; log it so it is not silent.
 */
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 11, 0)
#define APUSYS_PLATFORM_REMOVE(_name)					\
	static int _name(struct platform_device *pdev)
#else
#define APUSYS_PLATFORM_REMOVE(_name)					\
	static int _name##_impl(struct platform_device *pdev);		\
	static void _name(struct platform_device *pdev)			\
	{								\
		int ret = _name##_impl(pdev);				\
									\
		if (ret)						\
			dev_err(&pdev->dev, "remove failed (%d)\n", ret); \
	}								\
	static int _name##_impl(struct platform_device *pdev)
#endif

/*
 * dma_fence_signal() became void and the bool-returning "did I actually
 * signal it" variant was split out as dma_fence_check_and_signal().
 */
#if APU_KERNEL_LEGACY
#define apu_dma_fence_signal(_f)	dma_fence_signal(_f)
#else
#define apu_dma_fence_signal(_f)	dma_fence_check_and_signal(_f)
#endif

/* MODULE_IMPORT_NS() takes a string literal since 6.13 (cdd30ebb1b9f). */
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 13, 0)
#define APU_IMPORT_NS_DMA_BUF		MODULE_IMPORT_NS(DMA_BUF)
#define APU_IMPORT_NS_DMA_BUF_HEAP	MODULE_IMPORT_NS(DMA_BUF_HEAP)
#else
#define APU_IMPORT_NS_DMA_BUF		MODULE_IMPORT_NS("DMA_BUF")
/*
 * The heap entry points -- dma_heap_find()/dma_heap_put()/dma_heap_buffer_alloc()
 * -- are exported from DMA_BUF_HEAP, not from DMA_BUF (c922a4662619), so the
 * DMA_BUF import above does not cover them.  On a kernel predating that split
 * this import matches nothing, which modpost allows.
 */
#define APU_IMPORT_NS_DMA_BUF_HEAP	MODULE_IMPORT_NS("DMA_BUF_HEAP")
#endif

/* TP_fast_assign()'s __assign_str() dropped its redundant second arg in 6.10. */
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 10, 0)
#define apu_assign_str(_n)		__assign_str(_n, _n)
#else
#define apu_assign_str(_n)		__assign_str(_n)
#endif

/* hrtimer_init() + ->function assignment folded into hrtimer_setup() in 6.15. */
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 15, 0)
#define apu_hrtimer_setup(_t, _fn, _clk, _mode)				\
	do {								\
		hrtimer_init(_t, _clk, _mode);				\
		(_t)->function = (_fn);					\
	} while (0)
#else
#define apu_hrtimer_setup(_t, _fn, _clk, _mode)				\
	hrtimer_setup(_t, _fn, _clk, _mode)
#endif

/*
 * dma_buf_attachment::dma_map_attrs was removed; exporters no longer get to
 * see the importer's attrs.  Keep honouring them where the field still
 * exists -- dropping them on 6.6 would silently change cache behaviour for
 * importers that ask for DMA_ATTR_SKIP_CPU_SYNC.
 */
#if APU_KERNEL_LEGACY
#define apu_attach_map_attrs(_a)	((_a)->dma_map_attrs)
#else
#define apu_attach_map_attrs(_a)	0
#endif

/* dma_set_max_seg_size() stopped reporting errors in 6.9 (334304ac2bc0). */
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 9, 0)
#define apu_dma_set_max_seg_size(_d, _sz)	dma_set_max_seg_size(_d, _sz)
#else
#define apu_dma_set_max_seg_size(_d, _sz)				\
	({ dma_set_max_seg_size(_d, _sz); 0; })
#endif

/* rpmsg_endpoint_ops send/sendto/trysend took a const payload pointer. */
#if APU_KERNEL_LEGACY
#define APU_RPMSG_CONST
#else
#define APU_RPMSG_CONST			const
#endif

/*
 * min_heap grew typed storage, moved elem_size out of the callbacks and gave
 * both callbacks an @args cookie in 6.11.  The driver is written against the
 * new API; this brings the old one up to it.  Only a uint64_t heap is used.
 */
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 11, 0)
typedef struct min_heap apu_min_heap_u64;
#define APU_MIN_HEAP_ARGS
#define APU_MIN_HEAP_ELEM_SIZE(_type)	.elem_size = sizeof(_type),
#define apu_min_heap_init(_h, _data, _size)				\
	do {								\
		(_h)->data = (_data);					\
		(_h)->nr = 0;						\
		(_h)->size = (_size);					\
	} while (0)
#define apu_min_heap_push(_h, _e, _f)	min_heap_push(_h, _e, _f)
#define apu_min_heap_pop(_h, _f)	min_heap_pop(_h, _f)
#else
typedef DEFINE_MIN_HEAP(uint64_t, __apu_min_heap_u64) apu_min_heap_u64;
#define APU_MIN_HEAP_ARGS		, void *args
#define APU_MIN_HEAP_ELEM_SIZE(_type)
#define apu_min_heap_init(_h, _data, _size)				\
	min_heap_init_inline(_h, _data, _size)
#define apu_min_heap_push(_h, _e, _f)	min_heap_push_inline(_h, _e, _f, NULL)
#define apu_min_heap_pop(_h, _f)	min_heap_pop_inline(_h, _f, NULL)
#endif

/*
 * bin_attribute::read/write/mmap took a const attribute and attribute_group
 * grew a const bin_attrs array in 6.14 (6ca80c8ca4ed and friends).
 */
#if LINUX_VERSION_CODE < KERNEL_VERSION(6, 14, 0)
#define APU_BIN_ATTR_CONST
#define APU_BIN_ATTRS(_name)	static struct bin_attribute *_name[]
#else
#define APU_BIN_ATTR_CONST	const
#define APU_BIN_ATTRS(_name)						\
	static const struct bin_attribute * const _name[]
#endif

#endif /* __APUSYS_KCOMPAT_H__ */
