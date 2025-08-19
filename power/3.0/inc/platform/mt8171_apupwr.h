/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef __MT8171_APUPWR_H__
#define __MT8171_APUPWR_H__

#include <linux/io.h>
#include <linux/clk.h>

#define APU_POWER_INIT		(1)	// 1: init in kernel ; 0: init in lk2
#define APU_POWER_BRING_UP	(0)
#define APU_PWR_SOC_PATH	(0)	// 1: do not run apu pll/acc init
#define ENABLE_SW_BUCK_CTL	(1)	// 1: enable regulator in rpm resume
#define ENABLE_SOC_CLK_MUX	(0)	// 1: enable soc clk in rpm resume
#define DEBUG_DUMP_REG		(0)	// dump overall apu registers for debug
#define APMCU_REQ_RPC_SLEEP	(0)	// rpm suspend trigger sleep req to rpc
#define APUPW_DUMP_FROM_APMCU	(0)	// 1: dump reg from APMCU, 0: from ATF
#define APU_HW_SEMA_CTRL	(0)
#define APU_ARE_NOT_ENABLE	(1)	// 1: uP power drv is not en yet
#define THERMAL_TEMP_UPDATE	(1)	/* update apu temperature periodically */

#define VAPU_DEF_VOLT		(650000)
#define VAPU_SRAM_DEF_VOLT	(750000)
#define VAPU_SRAM_RETENTION_VOL	(550000)

#define OPP_OFS                 (0) // final opp = opp + opp offset
#define USER_MAX_OPP_VAL	(0) // fastest speed user can specify
#define USER_MIN_OPP_VAL	(7 + OPP_OFS) // slowest speed user can specify
#define TURBO_BOOST_OPP		USER_MAX_OPP_VAL
#define TURBO_BOOST_VAL		(100)
#define MTK_POLL_DELAY_US	(10)
#define MTK_POLL_TIMEOUT	USEC_PER_SEC
#define HW_SEMA_TIMEOUT_CNT	(7) // 7 * 10 = 70 us

/* MHZ */
#define KHZ			(1000)
#define MHZ			(KHZ * KHZ)
#define MDLA_DEFAULT_FREQ	630
#define APUTOP_DEFAULT_FREQ	440

#define TEMP_UPDATE_TIME	(3000) /* update apu temperature time */

enum smc_rcx_pwr_op {
	SMC_RCX_PWR_AFC_EN = 0,
	SMC_RCX_PWR_WAKEUP_RPC,
	SMC_RCX_PWR_CG_EN,
	SMC_RCX_PWR_HW_SEMA,
	SMC_HW_SEMA_PWR_CTL_LOCK,
	SMC_HW_SEMA_PWR_CTL_UNLOCK,
};

enum smc_pwr_dump {
	SMC_PWR_DUMP_RPC = 0,
	SMC_PWR_DUMP_PCU,
	SMC_PWR_DUMP_ARE,
	SMC_PWR_DUMP_ALL,
};

enum t_acx_id {
	D_ACX = 0,
	CLUSTER_NUM,
	RCX,
};

enum t_dev_id {
	DLA0,
	DEVICE_NUM,
};

enum apu_clksrc_id {
	PLL_CONN = 0, // MNOC
	PLL_DLA,
	PLL_NUM,
};

enum apu_buck_id {
	BUCK_VAPU = 0,
	BUCK_VSRAM,
	BUCK_VCORE,
	BUCK_NUM,
};

enum apupw_reg {
	sys_vlp,
	sys_spm,
	sys_apmixedsys,
	apu_rcx,
	apu_rcx_dla,
	apu_are, /* 5 */
	apu_vcore,
	apu_md32_mbox,
	apu_rpc,
	apu_pcu,
	apu_ao_ctl, /* 0xa */
	apu_acc,
	apu_rpctop_mdla,
	apu_toppmu,
	APUPW_MAX_REGS,
};

enum mode {
	FPGA,
	AO,
	MP,
};

enum pwr_on {
	RPC_HW,
	CE_FW,
};

struct apu_power {
	void __iomem *regs[APUPW_MAX_REGS];
	unsigned int phy_addr[APUPW_MAX_REGS];
	enum mode env;
	enum pwr_on rcx;
};

struct rpc_status_dump {
	uint32_t rpc_reg_status;
	uint32_t conn_reg_status;
	uint32_t vcore_reg_status;	// rpc_lite bypss this
};

/*
 * Only for Apusys 6.0/7.0 PLL/ACC initialize
 * and need to sync with LK2 setting
 */
enum rcx_ao_range {
RCX_AO_BEGIN = 0,
	PLL_ENTRY_BEGIN = 0, //2(pll)*6(steps) = 12
	PLL_ENTRY_END = 11,
	ACC_ENTRY_BEGIN = 12, //10 ARE entries, ARDCM(4*1+1=5) + ACC(2*1+3*1=5)
	ACC_ENTRY_END = 21,
RCX_AO_END = 21,
};

/* SW ARE entry i = (HW are entry i) + (HW are entry i+1) */
#define ARE_ENTRIES(x, y) ((((y) - (x)) + 1) * 2)
#define ARE_ENTRY(x) (((x) * 2) + 36)
#define ARE_RCX_AO_CONFIG    0x0014

void mt8171_apu_dump_rpc_status(enum t_acx_id id, struct rpc_status_dump *dump);

/* RPC offset define */
#define APU_RPC_TOP_CON           0x0000
#define APU_RPC_TOP_SEL           0x0004
#define APU_RPC_SW_FIFO_WE        0x0008
#define APU_RPC_IO_DEBUG          0x000C
#define APU_RPC_STATUS            0x0014
#define APU_RPC_TOP_SEL_1         0x0018
#define APU_RPC_HW_CON            0x001C
#define APU_RPC_LITE_CON          0x0020
#define APU_RPC_HW_CON1           0x0030
#define APU_RPC_STATUS_1            0x0034
#define APU_RPC_INTF_PWR_RDY_REG  0x0040
#define APU_RPC_INTF_PWR_RDY      0x0044
#define APU_RPC_PWR_ACK           0x0048
#define APU_RPC_MTCMOS_SW_CTRL0   0x0140

#define RPC_TOP_SEL_HW_DEF	(0x012b0000) // cfg in hw default
#define RPC_TOP_SEL_SW_CFG1	(0x1800531e) // cfg in cold boot
#define RPC_TOP_SEL_SW_CFG2	(0x192b531e) // cfg in warm boot

/* APU GRP offset define */
#define APU_GRP_0_BASE         0x000  // mdla:0x190F3000, 0x190F6000
#define APU_GRP_2_BASE         0x800  // mnoc:0x190F3800, 0x190F6800

#define MDLA_ACC_BASE       APU_GRP_0_BASE
#define MNOC_ACC_BASE       APU_GRP_2_BASE

/* APU_ACC_CONFG_SET0 */
#define APU_ACC_CGEN_SOC	BIT(2)
#define APU_ACC_CGEN_APU	BIT(3)
#define APU_ACC_SEL_APU		BIT(11)
#define APU_ACC_HW_CTRL_EN	BIT(15)
/* APU_ACC_AUTO_CTRL_SET0 */
#define APU_ACC_CLK_REQ_SW_EN	BIT(8)

// ACC offset
#define APU_ACC_CONFG_SET0        0x000
#define APU_ACC_CONFG_CLR0        0x010
#define APU_ACC_FM_CONFG_SET      0x020
#define APU_ACC_FM_CONFG_CLR      0x024
#define APU_ACC_FM_SEL            0x028
#define APU_ACC_FM_CNT            0x02C
#define APU_ACC_AUTO_CONFG0       0x080
#define APU_ACC_AUTO_CTRL_SET0    0x084
#define APU_ACC_AUTO_CTRL_CLR0    0x088
#define APU_ACC_AUTO_STATUS0      0x08C
#define APU_ARDCM_CTRL0           0x100
#define APU_ARDCM_CTRL1           0x104

/* APUPLL in APMIXEDSYS */
#define APUPLL_CON1					0x408
#define APUPLL2_CON1				0x418
#define APUPLL2_CON0				0x414

/* FHCTL in APMIXEDSYS */
#define APMIXEDSYS_FHCTL_HP_EN					0xE00
#define APMIXEDSYS_FHCTL_CLK_CON				0xE08
#define APMIXEDSYS_FHCTL_RST_CON				0xE0C
#define APMIXEDSYS_FHCTL9_CFG					0xEF0
#define APMIXEDSYS_FHCTL9_DDS					0xEF8
#define APMIXEDSYS_FHCTL10_CFG					0xF04
#define APMIXEDSYS_FHCTL10_DDS					0xF0C

/* ARE offset define */
#define APU_ACE_HW_FLAG_DIS	0x05D4

/* vcore offset define */
#define APUSYS_VCORE_CG_CON     0x0000
#define APUSYS_VCORE_CG_SET     0x0004
#define APUSYS_VCORE_CG_CLR     0x0008
#define APUSYS_VCORE_SW_RST     0x000C

/* APU_ARE_REG */
#define APU_ARE_GCONFIG         0x10000
#define APU_ARE_STATUS          0x10004
#define APU_CE_IF_PC            0x10620

/* rcx offset define */
#define APU_RCX_CG_CON          0x0000
#define APU_RCX_CG_SET          0x0004
#define APU_RCX_CG_CLR          0x0008
#define APU_RCX_SW_RST          0x000C
#define APU_TCM_HASH_TRUNCATE_CTRL0_ADDR          0x007C

/* rcx dla offset define */
#define APU_RCX_MDLA0_CG_CON    0x0000
#define APU_RCX_MDLA0_CG_CLR    0x0008

// vlp offset define
#define APUSYS_AO_CTRL_ADDR   (0x200)
#define APUSYS_AO_SRAM_CONFIG (0x70)
#define APUSYS_AO_SRAM_SET    (0x74)
#define APUSYS_AO_SRAM_CLR    (0x78)

// spm offset define
#define APUSYS_BUCK_ISOLATION		(0x39C)
#define SPM_SEMA_M0			(0x69C)
#define SPM_HW_SEMA_MASTER		SPM_SEMA_M0
#define APU_LS_WRAP_SRAM_CON            (0x468)
#define SPM2APU_CON			(0x5B0)
#define SOC_BUCK_ISO_CON		(0x460)

// mt6368_vbuck2 (in mt6899 for vapu)
#define MT6368_SLAVE_ID                         (0x5)
#define MT6368_PMIC_RG_BUCK_VBUCK2_EN_ADDR      (0x240)
#define MT6368_PMIC_RG_BUCK_VBUCK2_EN_SET       (0x241) // for buck on
#define MT6368_PMIC_RG_BUCK_VBUCK2_EN_CLR       (0x242) // for buck off
#define MT6368_PMIC_RG_BUCK_VBUCK2_EN_SHIFT     (2)
#define MT6368_PMIC_RG_BUCK_VBUCK2_VOSEL_ADDR   (0x24E) // for voltage change

#define BUCK_VAPU_PMIC_ID               MT6368_SLAVE_ID
#define BUCK_VAPU_PMIC_REG_EN_ADDR      MT6368_PMIC_RG_BUCK_VBUCK2_EN_ADDR
#define BUCK_VAPU_PMIC_REG_EN_SET_ADDR  MT6368_PMIC_RG_BUCK_VBUCK2_EN_SET
#define BUCK_VAPU_PMIC_REG_EN_CLR_ADDR  MT6368_PMIC_RG_BUCK_VBUCK2_EN_CLR
#define BUCK_VAPU_PMIC_REG_EN_SHIFT     MT6368_PMIC_RG_BUCK_VBUCK2_EN_SHIFT
#define BUCK_VAPU_PMIC_REG_VOSEL_ADDR   MT6368_PMIC_RG_BUCK_VBUCK2_VOSEL_ADDR

// mt6363_vsram_apu (in mt6899 for vsram_apu)
#define MT6363_SLAVE_ID                         (0x4)
#define MT6363_PMIC_RG_LDO_VSRAM_APU_EN_ADDR    (0x1e9d)
#define MT6363_PMIC_RG_LDO_VSRAM_APU_EN_SHIFT   (0)

// LP mode depends on EN has already raised !
#define MT6363_PMIC_RG_LDO_VSRAM_APU_LP_SHIFT  (1)

#define LDO_VSRAM_PMIC_ID               MT6363_SLAVE_ID
#define LDO_VSRAM_PMIC_REG_EN_ADDR      MT6363_PMIC_RG_LDO_VSRAM_APU_EN_ADDR
#define LDO_VSRAM_PMIC_REG_EN_SHIFT     MT6363_PMIC_RG_LDO_VSRAM_APU_EN_SHIFT
#define LDO_VSRAM_PMIC_REG_LP_SHIFT     MT6363_PMIC_RG_LDO_VSRAM_APU_LP_SHIFT

// PCU initial data
#define APU_PCUTOP_CTRL_SET	0x0
#define APU_PCU_BUCK_STEP_SEL       0x0030
#define APU_PCU_BUCK_ON_DAT0_L      0x0080
#define APU_PCU_BUCK_ON_DAT0_H      0x0084
#define APU_PCU_BUCK_ON_DAT1_L      0x0088
#define APU_PCU_BUCK_ON_DAT1_H      0x008C
#define APU_PCU_BUCK_ON_DAT2_L      0x0090
#define APU_PCU_BUCK_ON_DAT2_H      0x0094
#define APU_PCU_BUCK_OFF_DAT0_L     0x00A0
#define APU_PCU_BUCK_OFF_DAT0_H     0x00A4
#define APU_PCU_BUCK_OFF_DAT1_L     0x00A8
#define APU_PCU_BUCK_OFF_DAT1_H     0x00AC
#define APU_PCU_BUCK_ON_SLE0        0x00C0
#define APU_PCU_BUCK_ON_SLE1        0x00C4
#define APU_PCU_BUCK_ON_SLE2        0x00C8
#define APU_PCU_BUCK_OFF_SLE0       0x00D0
#define APU_PCU_BUCK_OFF_SLE1       0x00D4
#define APU_PCU_BUCK_OFF_SLE2       0x00D8
#define VAPU_BUCK_ON_SETTLE_TIME    0x12C
#define VAPU_BUCK_OFF_SETTLE_TIME   0x12C
#define APU_PCU_PMIC_TAR_BUF1       0x0190
#define APU_PCU_PMIC_TAR_BUF2       0x0194
#define APU_PCU_PMIC_CMD            0x0184
#define APU_PCU_PMIC_IRQ            0x0180
#define APU_PCU_PMIC_RDATA          0x0188

// apu hw sema (in PCU)
#define APU_PCU_SEMA_CTRL0             0x0200
#define APU_HW_SEMA_PWR_CTL            APU_PCU_SEMA_CTRL0

// apu toppmu
#define APU_ARDCM_CFG			0x80

int mt8171_all_on(struct platform_device *pdev, struct apu_power *papw);
void mt8171_all_off(struct platform_device *pdev);
#endif // __mt8171_APUPWR_H__
