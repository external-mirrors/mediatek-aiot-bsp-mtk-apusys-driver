// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <linux/devfreq.h>
#include <linux/devfreq_cooling.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/thermal.h>

#include "apu_top.h"
#include "mt8189_apupwr.h"
#include "mt8189_apupwr_prot.h"
#include "mt8189_apu_devfreq_cooling.h"

#define DEVFREQ_POOLING_INTERVAL        (0) /* ms, 0 means event trigger */

static struct devfreq *devfreq;
static spinlock_t lock;
static void __iomem *spare_reg_base;
static bool init_done;

int mt8189_apu_devfreq_cooling_init(void __iomem *reg_base)
{
	spin_lock_init(&lock);
	spare_reg_base = reg_base;
	apu_writel(0x0, spare_reg_base + THERMAL_SYNC_REG);
	return 0;
}

static int _plat_opp_table_add(struct device *dev)
{
	uint64_t freq = 0;
	uint32_t volt = 0;
	int i, ret = 0;

	for (i = 0; i < mt8189_tiny_dvfs_opp_tbl->tbl_size; i++) {
		if (mt8189_tiny_dvfs_opp_tbl->opp[i].pll_freq[PLL_DLA] == 0)
			continue;

		freq = (uint64_t)mt8189_tiny_dvfs_opp_tbl->opp[i].pll_freq[PLL_DLA]
			* 1000;
		volt = mt8189_tiny_dvfs_opp_tbl->opp[i].vapu;

		pr_info("%s: opp %d, rate = %lld, volt = %d\n",
			__func__, i, freq, volt);

		ret = dev_pm_opp_add(dev, freq, volt);
		if (ret) {
			pr_info("%s: Add opp %d failed\n", __func__, i);
			break;
		}
	}

	return ret;
}

static uint8_t _plat_freq_to_opp(unsigned long freq)
{
	uint8_t opp = 0;

	for (opp = 0; opp < mt8189_tiny_dvfs_opp_tbl->tbl_size - 1; opp++) {
		if (mt8189_tiny_dvfs_opp_tbl->opp[opp].pll_freq[PLL_DLA] &&
			(freq >= mt8189_tiny_dvfs_opp_tbl->opp[opp].pll_freq[PLL_DLA]))
			break;
	}

	if (opp == mt8189_tiny_dvfs_opp_tbl->tbl_size) {
		if (mt8189_tiny_dvfs_opp_tbl->tbl_size > 0)
			opp = mt8189_tiny_dvfs_opp_tbl->tbl_size - 1;
		else
			opp = 0;
	}

	return opp;
}

static void _plat_thermal_throttle(uint8_t opp)
{
	uint32_t reg_data = 0x0;
	int max_opp = 0;

	spin_lock(&lock);

	max_opp = opp;
	if (opp > mt8189_tiny_dvfs_opp_tbl->tbl_size)
		max_opp = mt8189_tiny_dvfs_opp_tbl->tbl_size - 1;

	reg_data = max_opp;
	pr_info("%s max_opp = 0x%08x\n", __func__, reg_data);
	apu_writel(reg_data, spare_reg_base + THERMAL_SYNC_REG);

	spin_unlock(&lock);
}

static int mt8189_apu_devfreq_set_target(struct device *dev,
					 unsigned long *freq, u32 flags)
{
	struct dev_pm_opp *opp;
	uint8_t normalize_opp = 0;
	unsigned long normalize_freq = 0;
	unsigned long ori_freq;

	if (!devfreq || !init_done || !freq) {
		pr_info("%s devfreq or freq is NULL\n", __func__);
		return -1;
	}

	/* The freq is an upper bound. opp should be lower */
	flags |= DEVFREQ_FLAG_LEAST_UPPER_BOUND;
	ori_freq = *freq;

	/*
	 * due to pm opp is not allow duplicated freq,
	 * so it is different with our freq table : pm_opp : 9 vs ours : 10
	 * we need to handle opp remap task as well.
	 * devfreq_recommended_opp will help to limit opp range (limit by therm)
	 */
	opp = devfreq_recommended_opp(dev, freq, flags);
	*freq = dev_pm_opp_get_freq(opp);
	normalize_freq = *freq / 1000;
	normalize_opp = _plat_freq_to_opp(normalize_freq);
	dev_pm_opp_put(opp);

	pr_info("%s: target:%lu limit:%lu (opp:%u)\n",
		__func__, ori_freq / 1000000, normalize_freq / 1000, normalize_opp);

	if (*freq == devfreq->previous_freq) {
		pr_info("%s: the same freq : %lu\n",
			__func__, normalize_freq / 1000);
		return 0;
	}

	pr_info("%s: prev freq = %lu, throttle freq = %lu\n",
		__func__, devfreq->previous_freq, *freq);

	_plat_thermal_throttle(normalize_opp);

	return 0;
}

static int mt8189_apu_devfreq_get_status(struct device *dev,
			      struct devfreq_dev_status *stat)
{
	if (!devfreq || !init_done || !stat) {
		pr_info("%s devfreq or stat is NULL\n", __func__);
		return -1;
	}

	/* total_time = busy_time could force simple_ondemand return max freq */
	stat->total_time = 100;
	stat->busy_time  = 100;
	stat->current_frequency = devfreq->previous_freq;
	pr_info("%s: stat->current_frequency: %lu\n",
				__func__, stat->current_frequency / 1000000);

	return 0;
}

static int mt8189_apu_devfreq_get_cur_freq(struct device *dev,
					   unsigned long *freq)
{
	if (!devfreq || !init_done || !freq) {
		pr_info("%s devfreq or freq is NULL\n", __func__);
		return -1;
	}

	*freq = devfreq->previous_freq;

	pr_info("%s: freq = %lu\n", __func__, *freq);
	return 0;
}

static struct devfreq_dev_profile devfreq_dev_profile = {
	.initial_freq		= MDLA_DEFAULT_FREQ * MHZ,
	.polling_ms		= DEVFREQ_POOLING_INTERVAL,
	.target			= mt8189_apu_devfreq_set_target,
	.get_dev_status		= mt8189_apu_devfreq_get_status,
	.get_cur_freq		= mt8189_apu_devfreq_get_cur_freq,
	.is_cooling_device	= true,
};

int mt8189_apu_devfreq_cooling_register(struct platform_device *pdev)
{
	struct device *dev;
	int ret;

	/*
	 *  Due to need the updated opp table,
	 *  wait for aputop late init done
	 */
	if (mt8189_apu_top_late_init_done() == false)
		return -EPROBE_DEFER;

	dev = &pdev->dev;
	ret = _plat_opp_table_add(dev);
	if (ret) {
		pr_info("%s: parsing opp table failed!\n", __func__);
		return ret;
	}

	devfreq = devm_devfreq_add_device(dev, &devfreq_dev_profile,
					  DEVFREQ_GOV_SIMPLE_ONDEMAND, NULL);
	if (IS_ERR_OR_NULL(devfreq)) {
		pr_info("%s: cannot add device to devfreq! (%ld)\n",
			__func__, PTR_ERR(devfreq));

		return PTR_ERR(devfreq);
	}

	ret = devm_devfreq_register_opp_notifier(dev, devfreq);
	if (ret) {
		pr_info("%s failed to register OPP notifier (%d)\n",
			__func__, ret);
		goto remove_devfreq;
	}

	init_done = true;
	pr_info("%s: dev name = %s --\n", __func__, dev_name(dev));

	return 0;

remove_devfreq:
	devm_devfreq_remove_device(dev, devfreq);
	return ret;
}

void mt8189_apu_devfreq_cooling_unregister(struct platform_device *pdev)
{
	pr_info("%s: ++\n", __func__);

	if (devfreq && init_done) {
		devm_devfreq_unregister_opp_notifier(devfreq->dev.parent, devfreq);
		devm_devfreq_remove_device(devfreq->dev.parent, devfreq);
	}

	init_done = false;
	devfreq = NULL;
}

void mt8189_apu_devfreq_cooling_start_monitor(struct platform_device *pdev)
{
	pr_info("%s: ++\n", __func__);

	if (devfreq && init_done)
		devfreq_resume_device(devfreq);
}

void mt8189_apu_devfreq_cooling_stop_monitor(struct platform_device *pdev)
{
	pr_info("%s: ++\n", __func__);

	if (devfreq && init_done)
		devfreq_suspend_device(devfreq);
}

void mt8189_apu_devfreq_cooling_start(void)
{
	int ret;

	pr_info("%s: ++\n", __func__);
	if (devfreq && init_done) {
		ret = devfreq_resume_device(devfreq);
		if (ret)
			pr_info("%s: devfreq_resume_device failed\n", __func__);
	}
}

void mt8189_apu_devfreq_cooling_stop(void)
{
	int ret;

	pr_info("%s: ++\n", __func__);

	if (devfreq && init_done) {
		ret = devfreq_suspend_device(devfreq);
		if (ret)
			pr_info("%s: devfreq_suspend_device failed\n", __func__);
	}
}
