// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/of.h>
#include <linux/of_irq.h>
#include <linux/of_address.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/pm.h>
#include <linux/regulator/consumer.h>

#include "apusys_secure.h"
#include "aputop_rpmsg.h"
#include "apu_top.h"
#include "aputop_log.h"
#include "apu_hw_sema.h"
#include "mt8171_apupwr.h"
#include "mt8171_apupwr_prot.h"
#include "apu_loadimage.h"

#include "mt8171_apu_devfreq_cooling.h"

#define LOCAL_DBG	(1)
#define RPC_ALIVE_DBG	(0)
/* Below reg_name has to 1-1 mapping DTS's name */
static const char *reg_name[APUPW_MAX_REGS] = {
	"sys_vlp", "sys_spm", "sys_apmixedsys", "apu_rcx", "apu_rcx_dla", "apu_are",
	"apu_vcore", "apu_md32_mbox", "apu_rpc", "apu_pcu", "apu_ao_ctl",
	"apu_acc", "apu_rpctop_mdla", "apu_toppmu"
};

static struct apu_power apupw = {
	.env = MP,
	.rcx = RPC_HW,
};

/* regulator id */
#if ENABLE_SW_BUCK_CTL
static struct regulator *vapu_reg_id;
static struct regulator *vcore_reg_id;
static struct regulator *vsram_reg_id;
static uint32_t use_regulator_in_kernel;
#endif

/************** IMPORTANT !! *******************
 * APU Top preclk
 * The following name of each clock struct
 * MUST mapping to clock-names @dts
 **********************************************/
/* apu clk from APUPLL */
static struct clk *clk_apupll_apupll;
static struct clk *clk_apupll_apupll2;

struct tiny_dvfs_opp_tbl *mt8171_tiny_dvfs_opp_tbl;
static bool late_init_done;

#if THERMAL_TEMP_UPDATE
static const char *tz_name;
static struct work_struct apu_thermal_work;
static struct timer_list apu_thermal_timer;

static void mt8171_apu_thermal_timer_func(struct timer_list *t)
{
	schedule_work(&apu_thermal_work);
	mod_timer(t, jiffies + msecs_to_jiffies(TEMP_UPDATE_TIME));
}

static void mt8171_apu_update_temperature_work(struct work_struct *work)
{
	mt8171_apu_temperature_sync(tz_name);
}

static int init_apu_thermal(struct platform_device *pdev)
{
	struct device_node *node = pdev->dev.of_node;

	INIT_WORK(&apu_thermal_work, &mt8171_apu_update_temperature_work);

	if (of_property_read_string(node, "apusys,thermal-zones", &tz_name)) {
		pr_info("%s: parse apu thermal-zones name failed\n", __func__);
		return -EINVAL;
	}
	return 0;
}

static void destroy_apu_thermal(void)
{
	/* make sure no work_func running after timer delete */
	cancel_work_sync(&apu_thermal_work);
}
#endif /* THERMAL_TEMP_UPDATE */

static void plt_pwr_res_ctl(int enable)
{
	int ret;
	int ret_clk = 0;

	if (log_lvl)
		pr_info("%s %d ++ %u\n", __func__, __LINE__, use_regulator_in_kernel);

	if (enable) {
#if ENABLE_SW_BUCK_CTL
		if (use_regulator_in_kernel) {
			if (log_lvl)
				pr_info("%s: regulator_enable\n", __func__);

			/* enable vapu_sram buck and set back to default voltage */
			if (!IS_ERR(vsram_reg_id)) {
				ret = regulator_enable(vsram_reg_id);
				if (ret < 0)
					pr_info("%s fail to enable vapu_sram : %d\n",
						__func__, ret);
				ret = regulator_set_voltage(vsram_reg_id,
					VAPU_SRAM_DEF_VOLT, VAPU_SRAM_DEF_VOLT);
				if (ret < 0)
					pr_info("%s fail to set vapu_sram to default volt : %d\n",
						__func__, ret);
			}
			/* enable vapu buck*/
			if (!IS_ERR(vapu_reg_id)) {
				ret = regulator_enable(vapu_reg_id);
				if (ret < 0)
					pr_info("%s fail enable vapu : %d\n",
						__func__, ret);
			}
			apu_setl(0x1, apupw.regs[sys_spm] + SPM2APU_CON);
			apu_clearl(0x1<<8, apupw.regs[sys_spm] + SOC_BUCK_ISO_CON);
		}
#else
		if (log_lvl)
			pr_info("%s skip en regulator since HW auto ctrl\n", __func__);
#endif
		/* enable all apupll clk src */
		ENABLE_CLK(clk_apupll_apupll);
		ENABLE_CLK(clk_apupll_apupll2);
		if (ret_clk < 0)
			pr_info("%s fail enable clk : %d\n", __func__, ret_clk);

		/* manually enable APU_ACC_CGEN_APU */
		apu_writel(APU_ACC_CGEN_APU, apupw.regs[apu_acc] + MNOC_ACC_BASE + APU_ACC_CONFG_SET0);
		apu_writel(APU_ACC_SEL_APU,  apupw.regs[apu_acc] + MNOC_ACC_BASE + APU_ACC_CONFG_SET0);

		apu_writel(APU_ACC_CGEN_APU, apupw.regs[apu_acc] + MDLA_ACC_BASE + APU_ACC_CONFG_SET0);
		apu_writel(APU_ACC_SEL_APU,  apupw.regs[apu_acc] + MDLA_ACC_BASE + APU_ACC_CONFG_SET0);
	} else {
		/* manually disable APU_ACC_CGEN_APU */
		apu_writel(APU_ACC_CGEN_APU, apupw.regs[apu_acc] + MDLA_ACC_BASE + APU_ACC_CONFG_CLR0);
		apu_writel(APU_ACC_CGEN_APU, apupw.regs[apu_acc] + MNOC_ACC_BASE + APU_ACC_CONFG_CLR0);

		/* disable all apupll clk src */
		DISABLE_CLK(clk_apupll_apupll2);
		DISABLE_CLK(clk_apupll_apupll);

#if ENABLE_SW_BUCK_CTL
		if (use_regulator_in_kernel) {
			apu_setl(0x1, apupw.regs[sys_spm] + SPM2APU_CON);
			apu_clearl(0x1<<8, apupw.regs[sys_spm] + SOC_BUCK_ISO_CON);

			if (!IS_ERR(vapu_reg_id)) {
				ret = regulator_disable(vapu_reg_id);
				if (ret < 0)
					pr_info("%s fail disable vapu : %d\n",
						__func__, ret);
				udelay(10);
			}

			if (!IS_ERR(vsram_reg_id)) {
				ret = regulator_set_voltage(vsram_reg_id,
					VAPU_SRAM_RETENTION_VOL, VAPU_SRAM_RETENTION_VOL);
				if (ret < 0)
					pr_info("%s fail set vapu_sram to retention volt : %d\n",
							__func__, ret);

				udelay(10);
			}
		}
#else
		if (log_lvl)
			pr_info("%s skip dis regulator since HW auto ctrl\n", __func__);
#endif
	}

	if (log_lvl)
		pr_info("%s %d --\n", __func__, __LINE__);
}

static void aputop_dump_reg(enum apupw_reg idx, uint32_t offset, uint32_t size)
{
	char buf[32];
	int ret = 0;

	/* prepare pa address */
	memset(buf, 0, sizeof(buf));
	ret = snprintf(buf, 32, "phys 0x%08lx: ",
			(ulong)(apupw.phy_addr[idx]) + offset);

	/* dump content with pa as prefix */
	if (!ret)
		print_hex_dump(KERN_ERR, buf, DUMP_PREFIX_OFFSET, 16, 4,
			       apupw.regs[idx] + offset, size, true);
}

static int init_reg_base(struct platform_device *pdev)
{
	struct resource *res;
	int idx = 0;

	pr_info("%s %d APUPW_MAX_REGS = %d\n",
			__func__, __LINE__, APUPW_MAX_REGS);

	for (idx = 0; idx < APUPW_MAX_REGS; idx++) {

		res = platform_get_resource_byname(
				pdev, IORESOURCE_MEM, reg_name[idx]);

		if (res == NULL) {
			pr_info("%s: get resource \"%s\" fail\n",
					__func__, reg_name[idx]);
			return -ENODEV;
		}

		pr_info("%s: get resource \"%s\" pass\n",
				__func__, reg_name[idx]);

		apupw.regs[idx] = ioremap(res->start,
				res->end - res->start + 1);

		if (IS_ERR_OR_NULL(apupw.regs[idx])) {
			pr_info("%s: %s remap base fail\n",
					__func__, reg_name[idx]);
			return -ENOMEM;
		}

		pr_info("%s: %s remap base 0x%llx to 0x%llx\n",
				__func__, reg_name[idx],
				res->start, (uint64_t)apupw.regs[idx]);

		apupw.phy_addr[idx] = res->start;
	}

	return 0;
}

static int init_opp_table(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct device_node *np, *child_np = NULL;
	uint64_t freq = 0;
	uint32_t volt = 0;
	int opp_num = 0, opp_idx = 0;
	int i, ret = 0;

	if (mt8171_tiny_dvfs_opp_tbl) {
		pr_info("%s: mt8171_tiny_dvfs_opp_tbl is not NULL\n", __func__);
		return -1;
	}

	np = of_parse_phandle(dev->of_node, "operating-points-v2", 0);
	if (!np) {
		pr_info("%s: of_node_get fail\n", __func__);
		return -1;
	}

	opp_num = of_get_child_count(np);
	mt8171_tiny_dvfs_opp_tbl = kzalloc(sizeof(struct tiny_dvfs_opp_tbl) +
				    opp_num * sizeof(struct tiny_dvfs_opp_entry),
				    GFP_KERNEL);
	if (IS_ERR_OR_NULL(mt8171_tiny_dvfs_opp_tbl)) {
		pr_info("%s: alloc mt8171_tiny_dvfs_opp_tbl fail\n", __func__);
		return -1;
	}

	mt8171_tiny_dvfs_opp_tbl->tbl_size = opp_num;
	do {
		child_np = of_get_next_available_child(np, child_np);
		if (child_np) {
			of_property_read_u64(child_np, "opp-hz", &freq);
			do_div(freq, 1000); /* HZ to KHZ*/
			mt8171_tiny_dvfs_opp_tbl->opp[opp_idx].pll_freq[PLL_DLA]
				= (uint32_t)freq;

			of_property_read_u32(child_np,
					     "opp-microvolt", &volt);
			mt8171_tiny_dvfs_opp_tbl->opp[opp_idx].vapu
				= volt;

			pr_debug("%s: opp %d, freq = %lld, volt = %d\n",
				__func__, opp_idx, freq, volt);
			opp_idx++;
		}
	} while (child_np && (opp_idx < opp_num));
	of_node_put(np);

	for (i = 0; i < mt8171_tiny_dvfs_opp_tbl->tbl_size; i++) {
		freq = mt8171_tiny_dvfs_opp_tbl->opp[i].pll_freq[PLL_DLA] * 1000;
		volt = mt8171_tiny_dvfs_opp_tbl->opp[i].vapu;

		pr_info("%s: opp %d, rate = %lld, volt = %d\n",
			__func__, i, freq, volt);
	}

	return ret;
}

#if !APUPW_DUMP_FROM_APMCU
static uint32_t apusys_pwr_smc_call(struct device *dev, uint32_t smc_id,
		uint32_t a2)
{
	struct arm_smccc_res res;

	arm_smccc_smc(MTK_SIP_APUSYS_CONTROL, smc_id,
			a2, 0, 0, 0, 0, 0, &res);
	if (((int) res.a0) < 0)
		dev_info(dev, "%s: smc call %d return error(%ld)\n",
				__func__,
				smc_id, res.a0);
	return res.a0;
}
#endif

/*
 * APU_PCU_SEMA_CTRL
 * [15:00]      SEMA_KEY_SET    Each bit corresponds to different user.
 * [31:16]      SEMA_KEY_CLR    Each bit corresponds to different user.
 *
 * ctl:
 *      0x1 - acquire hw semaphore
 *      0x0 - release hw semaphore
 */
 #if APU_HW_SEMA_CTRL
static int apu_hw_sema_ctl(struct device *dev, uint32_t sema_offset,
		uint8_t usr_bit, uint8_t ctl, int32_t timeout)
{
	static uint16_t timeout_cnt_max;
	uint16_t timeout_cnt = 0;
	uint8_t ctl_bit = 0;
	int smc_op;

	if (ctl == 0x1) {
		/* acquire is set */
		ctl_bit = usr_bit;
		smc_op = SMC_HW_SEMA_PWR_CTL_LOCK;

	} else if (ctl == 0x0) {
		/* release is clear */
		ctl_bit = usr_bit + 16;
		smc_op = SMC_HW_SEMA_PWR_CTL_UNLOCK;

	} else {
		return -1;
	}

	if (log_lvl)
		pr_info("%s ++ usr_bit:%d ctl:%d (0x%08llx = 0x%08x)\n",
				__func__, usr_bit, ctl,
				(uint64_t)(apupw.regs[apu_pcu] + sema_offset),
				apu_readl(apupw.regs[apu_pcu] + sema_offset));

	apusys_pwr_smc_call(dev,
			MTK_APUSYS_KERNEL_OP_APUSYS_PWR_RCX,
			smc_op);
	udelay(1);

	while ((apu_readl(apupw.regs[apu_pcu] + sema_offset) & BIT(ctl_bit))
			>> ctl_bit != ctl) {

		if (timeout >= 0 && timeout_cnt++ >= timeout) {
			pr_info(
			"%s timeout usr_bit:%d ctl:%d rnd:%d (0x%08llx = 0x%08x)\n",
				__func__, usr_bit, ctl, timeout_cnt,
				(uint64_t)(apupw.regs[apu_pcu] + sema_offset),
				apu_readl(apupw.regs[apu_pcu] + sema_offset));

			return -1;
		}

		if (ctl == 0x1) {
			apusys_pwr_smc_call(dev,
					MTK_APUSYS_KERNEL_OP_APUSYS_PWR_RCX,
					smc_op);
		}

		udelay(1);
	}

	if (timeout_cnt > timeout_cnt_max)
		timeout_cnt_max = timeout_cnt;

	if (log_lvl)
		pr_info("%s -- usr_bit:%d ctl:%d (0x%08llx = 0x%08x) mx:%d\n",
				__func__, usr_bit, ctl,
				(uint64_t)(apupw.regs[apu_pcu] + sema_offset),
				apu_readl(apupw.regs[apu_pcu] + sema_offset),
				timeout_cnt_max);
	return 0;
}
#endif

/*
 * APU_PCU_SEMA_READ
 * [15:00]      SEMA_KEY_SET    Each bit corresponds to different user.
 */
static uint32_t plat_apu_boot_host(void)
{
	uint32_t host = 0;
	uint32_t sema_offset = APU_HW_SEMA_PWR_CTL;

	host = apu_readl(apupw.regs[apu_pcu] + sema_offset) & 0x0000FFFF;

	if (host == BIT(SYS_APMCU))
		return SYS_APMCU;
	else if  (host == BIT(SYS_APU))
		return SYS_APU;
	else if  (host == BIT(SYS_SCP_LP))
		return SYS_SCP_LP;
	else if  (host == BIT(SYS_SCP_NP))
		return SYS_SCP_NP;
	else
		return SYS_MAX;
}

static void aputop_dump_pwr_reg(struct device *dev)
{
#if APUPW_DUMP_FROM_APMCU
#else
	/* dump reg in ATF log */
	apusys_pwr_smc_call(dev,
			MTK_APUSYS_KERNEL_OP_APUSYS_PWR_DUMP,
			SMC_PWR_DUMP_ALL);
	/* dump reg in AEE db */
	apusys_pwr_smc_call(dev,
			MTK_APUSYS_KERNEL_OP_APUSYS_REGDUMP, 0);
#endif
}

static void aputop_dump_rpc_data(void)
{
	aputop_dump_reg(apu_rpc, 0x0, 0x20);
}

static void aputop_dump_pcu_data(struct device *dev)
{
	aputop_dump_reg(apu_pcu, 0x0, 0x20);
	aputop_dump_reg(apu_pcu, 0x80, 0x20);

#if APUPW_DUMP_FROM_APMCU
#else
	apusys_pwr_smc_call(dev,
			MTK_APUSYS_KERNEL_OP_APUSYS_PWR_DUMP,
			SMC_PWR_DUMP_PCU);
#endif
}

#if APUPW_DUMP_FROM_APMCU
static void aputop_dump_pll_data(void)
{
	uint32_t pll_hfctl_cfg[] = {APMIXEDSYS_FHCTL10_CFG};
	uint32_t pll_con1[] = {APUPLL2_CON1};
	uint32_t pll_fhctl_dds[] = {APMIXEDSYS_FHCTL10_DDS};
	uint32_t pll_common_ofs_arr[] = {APMIXEDSYS_FHCTL_HP_EN,
					 APMIXEDSYS_FHCTL_RST_CON,
					 APMIXEDSYS_FHCTL_CLK_CON};
	int base_arr_size = 1; /* dump MNOC(RV33) pll for aputop debug */
	int offset_arr_size = sizeof(pll_common_ofs_arr) / sizeof(uint32_t);
	int pll_idx;
	int ofs_idx;
	uint32_t phy_addr;
	uint32_t reg_value;

	/* dump pll common offset part */
	for (ofs_idx = 0 ; ofs_idx < offset_arr_size ; ofs_idx++) {

		phy_addr = apupw.phy_addr[sys_apmixedsys] +
				pll_common_ofs_arr[ofs_idx];
		reg_value = apu_readl(apupw.regs[sys_apmixedsys] +
				pll_common_ofs_arr[ofs_idx]);

		pr_info("%s reg:0x%08x = 0x%08x\n", __func__,
			(u32)phy_addr, reg_value);
	}

	/* dump pll individual offset part */
	for (pll_idx = 0 ; pll_idx < base_arr_size ; pll_idx++) {
		/* APMIXEDSYS_FHCTLX_CFG */
		phy_addr = (apupw.phy_addr[sys_apmixedsys] +
				pll_hfctl_cfg[pll_idx]);
		reg_value = apu_readl(apupw.regs[sys_apmixedsys] +
				pll_hfctl_cfg[pll_idx]);
		pr_info("%s APMIXEDSYS_FHCTLX_CFG reg:0x%08x = 0x%08x\n",
			__func__, (u32)phy_addr, reg_value);
		/* APU_PLLX_CON1 */
		phy_addr = apupw.phy_addr[sys_apmixedsys] + pll_con1[pll_idx];
		reg_value = apu_readl(apupw.regs[sys_apmixedsys] +
				pll_con1[pll_idx]);
		pr_info("%s APU_PLLX_CON1 reg:0x%08x = 0x%08x\n",
			__func__, (u32)phy_addr, reg_value);
		/* APMIXEDSYS_FHCTLX_DDS */
		phy_addr = (apupw.phy_addr[sys_apmixedsys] +
				pll_fhctl_dds[pll_idx]);
		reg_value = apu_readl(apupw.regs[sys_apmixedsys] +
				pll_fhctl_dds[pll_idx]);
		pr_info("%s APMIXEDSYS_FHCTLX_DDS reg:0x%08x = 0x%08x\n",
			__func__, (u32)phy_addr, reg_value);
	}
}
static void aputop_dump_acc_data(void)
{
	/* need to 1-1 in order mapping with array in __apu_acc_init func */
	uint32_t acc_base_arr[] = {MNOC_ACC_BASE};
	uint32_t acc_offset_arr[] = {
				APU_ACC_CONFG_SET0, APU_ACC_CONFG_CLR0};
	int base_arr_size = ARRAY_SIZE(acc_base_arr);
	int offset_arr_size = ARRAY_SIZE(acc_offset_arr);
	int acc_idx;
	int ofs_idx;
	char buf[256];
	int ret = 0;

	for (acc_idx = 0 ; acc_idx < base_arr_size ; acc_idx++) {

		memset(buf, 0, sizeof(buf));

		for (ofs_idx = 0 ; ofs_idx < offset_arr_size ; ofs_idx++) {

			ret = snprintf(buf + strlen(buf),
					sizeof(buf) - strlen(buf),
					" 0x%08x",
					apu_readl(apupw.regs[apu_acc] +
						acc_base_arr[acc_idx] +
						acc_offset_arr[ofs_idx]));
			if (ret <= 0)
				break;
		}

		if (ret <= 0)
			break;

		pr_info("%s acc_base:0x%08x = %s\n", __func__,
				apupw.phy_addr[apu_acc] + acc_base_arr[acc_idx],
				buf);
	}
}

static void mtk_clk_acc_get_rate(void)
{
	int32_t output = 0, i = 0, j = 0;
	uint32_t tempValue = 0;
	bool timeout = false;
	ulong fm_confg_set, fm_confg_clr, fm_sel, fm_cnt;
	uint32_t loop_ref = 0;  /* 0 for Max freq  ~ 1074MHz */
	int32_t retry = 30;

	uint32_t acc_base_arr[] = {MNOC_ACC_BASE};
	int base_arr_size = ARRAY_SIZE(acc_base_arr);
	uint32_t acc_offset_arr[] = {APU_ACC_CONFG_SET0, APU_ACC_FM_SEL,
				     APU_ACC_FM_CONFG_SET, APU_ACC_FM_CONFG_CLR,
				     APU_ACC_FM_CNT};

	for (j = 0 ; j < base_arr_size ; j++) {
		fm_sel = (ulong)apupw.regs[apu_acc] + acc_base_arr[j] + acc_offset_arr[1];
		fm_confg_set = (ulong)apupw.regs[apu_acc] + acc_base_arr[j] + acc_offset_arr[2];
		fm_confg_clr = (ulong)apupw.regs[apu_acc] + acc_base_arr[j] + acc_offset_arr[3];
		fm_cnt = (ulong)apupw.regs[apu_acc] + acc_base_arr[j] + acc_offset_arr[4];

		/* reset */
		apu_writel(0x0, (void __iomem *)fm_sel);
		apu_writel(apu_readl((void __iomem *)fm_sel), (void __iomem *)fm_sel);
		apu_writel(apu_readl((void __iomem *)fm_sel) | (loop_ref << 16),
			(void __iomem *)fm_sel);
		apu_writel(BIT(0), (void __iomem *)fm_confg_set);
		apu_writel(BIT(1), (void __iomem *)fm_confg_set);

		/* wait frequency meter finish */
		while (!(apu_readl((void __iomem *)fm_confg_set) & BIT(4))) {
			udelay(10);
			i++;
			if (i > retry) {
				timeout = true;
				pr_info("%s acc error, fm_sel = 0x%08x, fm_confg_set = 0x%08x\n",
					__func__,
					apu_readl((void __iomem *)fm_sel),
					apu_readl((void __iomem *)fm_confg_set));
				break;
			}
		}

		if ((!timeout) &&
			!(apu_readl((void __iomem *)fm_confg_set) & BIT(5))) {
			tempValue = apu_readl((void __iomem *)fm_cnt);
			tempValue = tempValue & 0xFFFFF;
			output = tempValue * 16384 / ((loop_ref + 1) * 1000);  /* KHz */
		} else {
			output = 0;
		}
		pr_info("%s: MNOC/UP ACC:%d\n", __func__, output);

		apu_writel(BIT(4), (void __iomem *)fm_confg_clr);
		apu_writel(BIT(1), (void __iomem *)fm_confg_clr);
		apu_writel(BIT(0), (void __iomem *)fm_confg_clr);
	}
}
#endif

static int __apu_wake_rpc_rcx(struct device *dev)
{
	int ret = 0, val = 0;

	if (log_lvl)
		dev_info(dev, "%s before wakeup RCX APU_RPC_INTF_PWR_RDY 0x%x = 0x%x\n",
			 __func__,
			 (u32)(apupw.phy_addr[apu_rpc] + APU_RPC_INTF_PWR_RDY),
			 readl(apupw.regs[apu_rpc] + APU_RPC_INTF_PWR_RDY));

#if APUPW_DUMP_FROM_APMCU
	apu_setl(0x1 << 16, apupw.regs[apu_rpc] + APU_RPC_TOP_SEL_1);
#else
	apusys_pwr_smc_call(dev,
			MTK_APUSYS_KERNEL_OP_APUSYS_PWR_RCX,
			SMC_RCX_PWR_AFC_EN);
#endif

#if APUPW_DUMP_FROM_APMCU
	apu_writel(0x00000100, apupw.regs[apu_rpc] + APU_RPC_TOP_CON);
#else
	/* wake up RPC */
	apusys_pwr_smc_call(dev,
			MTK_APUSYS_KERNEL_OP_APUSYS_PWR_RCX,
			SMC_RCX_PWR_WAKEUP_RPC);
#endif

	ret = readl_relaxed_poll_timeout_atomic(
			(apupw.regs[apu_rpc] + APU_RPC_INTF_PWR_RDY),
			val, (val & 0x1UL), 50, 10000);
	if (ret) {
		pr_info("%s polling RPC RDY timeout, ret %d\n", __func__, ret);
		/* show powerack info */
		dev_info(dev, "%s RCX APU_RPC_PWR_ACK 0x%x = 0x%x\n",
					 __func__,
					 (u32)(apupw.phy_addr[apu_rpc] + APU_RPC_PWR_ACK),
					 readl(apupw.regs[apu_rpc] + APU_RPC_PWR_ACK));
		goto out;
	}

	/*  show this once per 500ms */
	apu_info_ratelimited(dev, "%s after wakeup RCX APU_RPC_INTF_PWR_RDY 0x%x = 0x%x\n",
			     __func__,
			     (u32)(apupw.phy_addr[apu_rpc] + APU_RPC_INTF_PWR_RDY),
			     readl(apupw.regs[apu_rpc] + APU_RPC_INTF_PWR_RDY));

	/* polling FSM @RPC-lite to ensure RPC is in on/off stage */
	ret |= readl_relaxed_poll_timeout_atomic(
			(apupw.regs[apu_rpc] + APU_RPC_STATUS_1),
			val, (val & (0x1 << 13)), 50, 10000);

	ret |= readl_relaxed_poll_timeout_atomic(
			(apupw.regs[apu_rpc] + APU_RPC_PWR_ACK),
			val, (val & 0x3UL), 50, 10000);

	if (ret) {
		pr_info("%s polling ARE FSM timeout, ret %d\n", __func__, ret);
		/* show powerack info */
		dev_info(dev, "%s RCX APU_RPC_PWR_ACK 0x%x = 0x%x\n",
					 __func__,
					 (u32)(apupw.phy_addr[apu_rpc] + APU_RPC_PWR_ACK),
					 readl(apupw.regs[apu_rpc] + APU_RPC_PWR_ACK));
		goto out;
	}

#if APUPW_DUMP_FROM_APMCU
	apu_writel(0xFFFFFFFF, apupw.regs[apu_vcore] + APUSYS_VCORE_CG_CLR);
	apu_writel(0xFFFFFFFF, apupw.regs[apu_rcx] + APU_RCX_CG_CLR);

	mtk_clk_acc_get_rate();

	dev_info(dev, "%s RCX before Spare RG 0x%x = 0x%x\n",
		__func__,
		(u32)(apupw.phy_addr[apu_rcx] + 0x0300),
		readl(apupw.regs[apu_rcx] + 0x0300));

	dev_info(dev, "%s RCX before Spare RG 0x%x = 0x%x\n",
		__func__,
		(u32)(apupw.phy_addr[apu_rcx] + 0x0304),
		readl(apupw.regs[apu_rcx] + 0x0304));

	/* access spare RG */
	apu_writel(0x12345678, apupw.regs[apu_rcx] + 0x0300);
	apu_writel(0x12345678, apupw.regs[apu_rcx] + 0x0304);

	dev_info(dev, "%s RCX after Spare RG 0x%x = 0x%x\n",
		__func__,
		(u32)(apupw.phy_addr[apu_rcx] + 0x0300),
		readl(apupw.regs[apu_rcx] + 0x0300));

	dev_info(dev, "%s RCX after Spare RG 0x%x = 0x%x\n",
		__func__,
		(u32)(apupw.phy_addr[apu_rcx] + 0x0304),
		readl(apupw.regs[apu_rcx] + 0x0304));

	mtk_clk_acc_get_rate();
#else
	/* clear vcore/rcx cgs */
	apusys_pwr_smc_call(dev,
			MTK_APUSYS_KERNEL_OP_APUSYS_PWR_RCX,
			SMC_RCX_PWR_CG_EN);
#endif

out:
	return ret;
}

static int mt8171_apu_top_on(struct device *dev)
{
	int ret = 0;

	if (apupw.env < MP)
		return 0;

	if (log_lvl)
		pr_info("%s +\n", __func__);

	plt_pwr_res_ctl(1);

	// acquire hw sema
#if APU_HW_SEMA_CTRL
	apu_hw_sema_ctl(dev, APU_HW_SEMA_PWR_CTL, SYS_APMCU, 1, -1);
#endif

	ret = __apu_wake_rpc_rcx(dev);

#if APUPW_DUMP_FROM_APMCU
	aputop_dump_pll_data();
	aputop_dump_acc_data();
#endif
	if (ret) {
		pr_info("%s fail to wakeup RPC, ret %d\n", __func__, ret);
		aputop_dump_pwr_reg(dev);
		aputop_dump_rpc_data();
		aputop_dump_pcu_data(dev);
#if APUPW_DUMP_FROM_APMCU
		aputop_dump_pll_data();
#endif
		if (ret == -EIO)
			apupw_aee_warn("APUSYS_POWER",
					"APUSYS_POWER_RPC_CFG_ERR");
		else
			apupw_aee_warn("APUSYS_POWER",
					"APUSYS_POWER_WAKEUP_FAIL");
		return -1;
	}

	mt8171_apu_devfreq_cooling_start();

#if THERMAL_TEMP_UPDATE
	/* always update apu temp once aputop pwr on */
	mt8171_apu_temperature_sync(tz_name);

	/* use timer to schedule timer to get apu temperature periodically */
	if (pwr_data->plat_apu_thermal_timer_func) {
		timer_setup(&apu_thermal_timer,
				pwr_data->plat_apu_thermal_timer_func, 0);
		apu_thermal_timer.expires =
			jiffies + msecs_to_jiffies(TEMP_UPDATE_TIME);

		add_timer(&apu_thermal_timer);
	}
#endif

	if (log_lvl)
		pr_info("%s -\n", __func__);
	return 0;
}

#if APMCU_REQ_RPC_SLEEP
/* backup solution : send request for RPC sleep from APMCU */
static int __apu_sleep_rpc_rcx(struct device *dev)
{
	/* REG_WAKEUP_CLR */
	pr_info("%s step1. set REG_WAKEUP_CLR\n", __func__);
	apu_writel(0x1 << 12, apupw.regs[apu_rpc] + APU_RPC_TOP_CON);
	udelay(10);

	/* mask RPC IRQ and bypass WFI */
	pr_info("%s step2. mask RPC IRQ and bypass WFI\n", __func__);
	apu_setl(1 << 7, apupw.regs[apu_rpc] + APU_RPC_TOP_SEL);
	udelay(10);

	pr_info("%s step3. raise up sleep request.\n", __func__);
	apu_writel(1, apupw.regs[apu_rpc] + APU_RPC_TOP_CON);
	udelay(100);

	dev_info(dev, "%s RCX APU_RPC_INTF_PWR_RDY 0x%x = 0x%x\n",
			__func__,
			(u32)(apupw.phy_addr[apu_rpc] + APU_RPC_INTF_PWR_RDY),
			readl(apupw.regs[apu_rpc] + APU_RPC_INTF_PWR_RDY));

	return 0;
}
#endif

static int mt8171_apu_top_off(struct device *dev)
{
	int ret = 0, val = 0;
	int rpc_timeout_val = 500000; /* 500 ms */

	if (apupw.env < MP)
		return 0;

	if (log_lvl)
		pr_info("%s +\n", __func__);

#if THERMAL_TEMP_UPDATE
	if (pwr_data->plat_apu_thermal_timer_func)
		del_timer_sync(&apu_thermal_timer);
#endif

	mt8171_apu_devfreq_cooling_stop();

#if APMCU_REQ_RPC_SLEEP
	__apu_sleep_rpc_rcx(dev);
#endif
	/* blocking until sleep success or timeout, delay 50 us per round */
	ret = readl_relaxed_poll_timeout_atomic(
			(apupw.regs[apu_rpc] + APU_RPC_INTF_PWR_RDY),
			val, (val & 0x1UL) == 0x0, 50, rpc_timeout_val);
	if (ret) {
		pr_info("%s polling PWR RDY timeout\n", __func__);
	} else {
		ret = readl_relaxed_poll_timeout_atomic(
				(apupw.regs[apu_rpc] + APU_RPC_STATUS),
				val, (val & 0x1UL) == 0x1, 50, 10000);
		if (ret) {
			pr_info("%s polling PWR STATUS timeout\n", __func__);
			return -1;
		}
	}

	if (ret) {
		pr_info("%s timeout to wait RPC sleep (val:%d), ret %d\n",
			__func__, rpc_timeout_val, ret);
		aputop_dump_pwr_reg(dev);
		aputop_dump_rpc_data();
		aputop_dump_pcu_data(dev);
#if APUPW_DUMP_FROM_APMCU
		aputop_dump_pll_data();
#endif
		apupw_aee_warn("APUSYS_POWER", "APUSYS_POWER_SLEEP_TIMEOUT");
		return -1;
	}

	/* release hw sema */
#if APU_HW_SEMA_CTRL
	apu_hw_sema_ctl(dev, APU_HW_SEMA_PWR_CTL, SYS_APMCU, 0, -1);
#endif

	plt_pwr_res_ctl(0);

	if (log_lvl)
		pr_info("%s -\n", __func__);
	return 0;
}

static int mt8171_apu_top_pb(struct platform_device *pdev)
{
	int ret = 0;
	int ret_clk = 0;
	int idx;

	ret = init_reg_base(pdev);
	if (ret)
		goto fail;

	ret = init_opp_table(pdev);
	if (ret)
		goto fail;

#if THERMAL_TEMP_UPDATE
	ret = init_apu_thermal(pdev);
	if (ret)
		goto fail;
#endif

	if (apupw.env < MP) {
		ret = mt8171_all_on(pdev, &apupw);
		if (ret)
			goto fail;
		ret = apu_load_apusys_rv_img("mediatek,mt8171-apusys_rv");
		if (ret)
			goto fail;
	} else {
		pr_info("%s, Kernel load flow-smc call RV_INIT\n", __func__);
		apusys_pwr_smc_call(&pdev->dev,
				MTK_APUSYS_KERNEL_OP_APUSYS_RV_INIT, 0);
		apu_load_apusys_rv_img("mediatek,mt8171-apusys_rv");

#if ENABLE_SW_BUCK_CTL
		if (of_property_read_u32(pdev->dev.of_node, "use-regulator-in-kernel", &use_regulator_in_kernel) == 0
			&& use_regulator_in_kernel == 1) {
			pr_info("%s, Use regulator in kernel\n", __func__);
		} else {
			use_regulator_in_kernel = 0;
			pr_info("%s, Do not use regulator in kernel\n", __func__);
		}
		if (use_regulator_in_kernel) {
			/* prepare buck */
			vapu_reg_id = regulator_get(&pdev->dev, "vapu");
			if (IS_ERR(vapu_reg_id)) {
				pr_info("regulator_get vapu_reg_id failed\n");
				ret = -ENOENT;
				goto fail;
			}

			vcore_reg_id = regulator_get(&pdev->dev, "vcore");
			if (IS_ERR(vcore_reg_id)) {
				pr_info("regulator_get vcore_reg_id failed\n");
				ret = -ENOENT;
				goto fail;
			}

			vsram_reg_id = regulator_get(&pdev->dev, "vsram");
			if (IS_ERR(vsram_reg_id)) {
				pr_info("regulator_get vsram_reg_id failed\n");
				ret = -ENOENT;
				goto fail;
			}

			pr_info("%s %d vapu = %d(uv, %s) --\n",
				__func__, __LINE__,
				regulator_get_voltage(vapu_reg_id),
				regulator_is_enabled(vapu_reg_id) ? "enabled" : "disabled");
			pr_info("%s %d vapu_sram = %d(uv, %s) --\n",
				__func__, __LINE__,
				regulator_get_voltage(vsram_reg_id),
				regulator_is_enabled(vsram_reg_id) ? "enabled" : "disabled");
		}
#endif
		/* prepare clk */
		PREPARE_CLK(clk_apupll_apupll);
		if (ret_clk < 0) {
			pr_info("%s fail prepare clk : %d\n", __func__, ret_clk);
			ret = -ENOENT;
			goto fail;
		}
		PREPARE_CLK(clk_apupll_apupll2);
		if (ret_clk < 0) {
			pr_info("%s fail prepare clk : %d\n", __func__, ret_clk);
			ret = -ENOENT;
			goto fail;
		}

		/* enable all apupll clk src */
		ENABLE_CLK(clk_apupll_apupll);
		ENABLE_CLK(clk_apupll_apupll2);
		if (ret_clk < 0) {
			pr_info("%s fail enable clk : %d\n", __func__, ret_clk);
			ret = -EINVAL;
			goto fail;
		}

		clk_set_rate(clk_apupll_apupll2, APUTOP_DEFAULT_FREQ * MHZ);
		clk_set_rate(clk_apupll_apupll, MDLA_DEFAULT_FREQ * MHZ);
		pr_info("%s apupll:%ld apupll2: %ld\n",
				__func__,
				clk_get_rate(clk_apupll_apupll),
				clk_get_rate(clk_apupll_apupll2));

		/* disable all apupll clk src */
		DISABLE_CLK(clk_apupll_apupll);
		DISABLE_CLK(clk_apupll_apupll2);
		if (ret_clk < 0) {
			pr_info("%s fail disable clk : %d\n", __func__, ret_clk);
			ret = -EINVAL;
			goto fail;
		}
	}

	mt8171_init_remote_data_sync(apupw.regs[apu_md32_mbox]);
	mt8171_apu_devfreq_cooling_init(apupw.regs[apu_md32_mbox]);
	return ret;

fail:
	UNPREPARE_CLK(clk_apupll_apupll2);
	UNPREPARE_CLK(clk_apupll_apupll);

#if ENABLE_SW_BUCK_CTL
	if (use_regulator_in_kernel) {
		if (!IS_ERR(vsram_reg_id))
			regulator_put(vsram_reg_id);
		if (!IS_ERR(vcore_reg_id))
			regulator_put(vcore_reg_id);
		if (!IS_ERR(vapu_reg_id))
			regulator_put(vapu_reg_id);
	}
#endif
	for (idx = 0; idx < APUPW_MAX_REGS; idx++)
		if (!IS_ERR_OR_NULL(apupw.regs[idx]))
			iounmap(apupw.regs[idx]);

	return ret;
}

static int mt8171_apu_top_rm(struct platform_device *pdev)
{
	int idx;

	pr_info("%s +\n", __func__);

	if (apupw.env < MP)
		mt8171_all_off(pdev);

#if THERMAL_TEMP_UPDATE
	destroy_apu_thermal();
#endif

	for (idx = 0; idx < APUPW_MAX_REGS; idx++)
		iounmap(apupw.regs[idx]);

	UNPREPARE_CLK(clk_apupll_apupll2);
	UNPREPARE_CLK(clk_apupll_apupll);

#if ENABLE_SW_BUCK_CTL
	if (use_regulator_in_kernel) {
		if (!IS_ERR(vsram_reg_id))
			regulator_put(vsram_reg_id);
		if (!IS_ERR(vcore_reg_id))
			regulator_put(vcore_reg_id);
		if (!IS_ERR(vapu_reg_id))
			regulator_put(vapu_reg_id);
	}
#endif

	pr_info("%s -\n", __func__);
	return 0;
}

static int mt8171_apu_top_prepare(struct device *dev)
{
	// Before entering suspend mode, we check whether the apu is still working?
	// If apu is working now, retrun EBUSY to stop suspend flow
	uint32_t status = apu_readl(apupw.regs[apu_rpc]
			+ APU_RPC_INTF_PWR_RDY);
	if (status & 1) {
		pr_info("%s apu is still working, not allow to enter suspend mode\n",
			__func__);
		return -EBUSY;
	} else {
		return 0;
	}
}

static int mt8171_apu_top_suspend(struct device *dev)
{
	return 0;
}

static int mt8171_apu_top_resume(struct device *dev)
{
	return 0;
}

static int mt8171_apu_top_func(struct platform_device *pdev,
		enum aputop_func_id func_id, struct aputop_func_param *aputop)
{
	pr_info("%s func_id : %d\n", __func__, aputop->func_id);

	switch (aputop->func_id) {
#if APU_POWER_BRING_UP
	case APUTOP_FUNC_PWR_OFF:
		pm_runtime_put_sync(&pdev->dev);
		break;
	case APUTOP_FUNC_PWR_ON:
		pm_runtime_get_sync(&pdev->dev);
		break;
#endif
	case APUTOP_FUNC_OPP_LIMIT_HAL:
		mt8171_aputop_opp_limit(aputop, OPP_LIMIT_HAL);
		break;
	case APUTOP_FUNC_OPP_LIMIT_DBG:
		mt8171_aputop_opp_limit(aputop, OPP_LIMIT_DEBUG);
		break;
	case APUTOP_FUNC_DUMP_REG:
		aputop_dump_pwr_reg(&pdev->dev);
		break;
	case APUTOP_FUNC_DRV_CFG:
		mt8171_drv_cfg_remote_sync(aputop);
		break;
#if APU_POWER_BRING_UP
	case APUTOP_FUNC_IPI_TEST:
		test_ipi_wakeup_apu();
		break;
#endif
	case APUTOP_FUNC_ARE_DUMP1:
	case APUTOP_FUNC_ARE_DUMP2:
#if APUPW_DUMP_FROM_APMCU
		aputop_dump_reg(apu_are, 0x0, 0x4000);
		aputop_dump_reg(apu_are, 0x10000, 0x4);
#endif
		break;
	case APUTOP_FUNC_BOOT_HOST:
		return plat_apu_boot_host();
	default:
		pr_info("%s invalid func_id : %d\n", __func__, aputop->func_id);
		return -EINVAL;
	}

	return 0;
}

/* call by mt8171_pwr_func.c */
void mt8171_apu_dump_rpc_status(enum t_acx_id id, struct rpc_status_dump *dump)
{
	uint32_t status1 = 0x0;
	uint32_t status2 = 0x0;
	uint32_t status3 = 0x0;

	if (id == D_ACX) { //[Fix me] This is RCX_DLA status
		status1 = apu_readl(apupw.regs[apu_rpctop_mdla]
				+ APU_RPC_INTF_PWR_RDY);
		status2 = apu_readl(apupw.regs[apu_rcx_dla]
				+ APU_RCX_MDLA0_CG_CON);
		pr_info("%s D_ACX RPC_PWR_RDY:0x%08x APU_RCX_MDLA0_CG_CON:0x%08x\n",
			__func__, status1, status2);
	} else {
		status1 = apu_readl(apupw.regs[apu_rpc]
				+ APU_RPC_INTF_PWR_RDY);
		status2 = apu_readl(apupw.regs[apu_vcore]
				+ APUSYS_VCORE_CG_CON);
		status3 = apu_readl(apupw.regs[apu_rcx]
				+ APU_RCX_CG_CON);
		pr_info("%s RCX RPC_PWR_RDY:0x%08x VCORE_CG_CON:0x%08x RCX_CG_CON:0x%08x\n",
			__func__, status1, status2, status3);
		/*
		 * print_hex_dump(KERN_ERR, "rpc: ", DUMP_PREFIX_OFFSET,
		 *              16, 4, apupw.regs[apu_rpc], 0x100, 1);
		 */
	}

	if (!IS_ERR_OR_NULL(dump)) {
		dump->rpc_reg_status = status1;
		dump->conn_reg_status = status2;
		if (id == RCX)
			dump->vcore_reg_status = status3;
	}
}

static int mt8171_apu_top_late_init(void)
{
	int ret = mt8171_opp_table_sync();

	if (ret == 0)
		late_init_done = true;

	return ret;
}

bool mt8171_apu_top_late_init_done(void)
{
	return late_init_done;
}

const struct apupwr_plat_data mt8171_plat_data = {
	.plat_name = "mt8171_apupwr",
	.plat_aputop_on = mt8171_apu_top_on,
	.plat_aputop_off = mt8171_apu_top_off,
	.plat_aputop_pb = mt8171_apu_top_pb,
	.plat_aputop_rm = mt8171_apu_top_rm,
	.plat_aputop_prepare   = mt8171_apu_top_prepare,
	.plat_aputop_suspend = mt8171_apu_top_suspend,
	.plat_aputop_resume = mt8171_apu_top_resume,
	.plat_aputop_func = mt8171_apu_top_func,
#if IS_ENABLED(CONFIG_DEBUG_FS)
	.plat_aputop_dbg_open = mt8171_apu_top_dbg_open,
	.plat_aputop_dbg_write = mt8171_apu_top_dbg_write,
#endif
	.plat_rpmsg_callback = mt8171_apu_top_rpmsg_cb,
	.plat_late_init = mt8171_apu_top_late_init,
	.plat_apu_devfreq_cooling_register      =
				mt8171_apu_devfreq_cooling_register,
	.plat_apu_devfreq_cooling_unregister    =
				mt8171_apu_devfreq_cooling_unregister,
	.plat_apu_devfreq_cooling_start_monitor =
				mt8171_apu_devfreq_cooling_start_monitor,
	.plat_apu_devfreq_cooling_stop_monitor  =
				mt8171_apu_devfreq_cooling_stop_monitor,
#if THERMAL_TEMP_UPDATE
	.plat_apu_thermal_timer_func            =
				mt8171_apu_thermal_timer_func,
#endif
	.bypass_pwr_on = 0,
	.bypass_pwr_off = 0,
	.enhanced_pwr_flow = 1,
};
