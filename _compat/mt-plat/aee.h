/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 *
 * AEE compatibility interface for kernel configurations without MTK AEE.
 */

#ifndef __MT_PLAT_AEE_COMPAT_H__
#define __MT_PLAT_AEE_COMPAT_H__

#include <linux/printk.h>
#include <linux/stdarg.h>

static inline void aee_kernel_exception(const char *module, const char *msg,
						...)
{
	struct va_format vaf;
	va_list args;

	va_start(args, msg);
	vaf.fmt = msg;
	vaf.va = &args;
	pr_warn("%s: %pV\n", module, &vaf);
	va_end(args);
}

static inline void aee_kernel_warning(const char *module, const char *msg,
					      ...)
{
	struct va_format vaf;
	va_list args;

	va_start(args, msg);
	vaf.fmt = msg;
	vaf.va = &args;
	pr_warn("%s: %pV\n", module, &vaf);
	va_end(args);
}

#endif /* __MT_PLAT_AEE_COMPAT_H__ */
