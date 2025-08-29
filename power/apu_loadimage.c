// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#include <asm/cacheflush.h>
#include <linux/dma-mapping.h>
#include "apusys_secure.h"
#include "apu_loadimage.h"

static uint64_t sg_apusys_sec_mem_pa;
static uint64_t sg_apusys_sec_mem_va;
static uint64_t sg_apusys_sec_mem_size;
static uint64_t sg_apusys_sec_info_va;
static uint64_t sg_apusys_aee_coredump_mem_pa;
static uint64_t sg_apusys_aee_coredump_mem_va;
static uint64_t sg_apusys_aee_coredump_mem_size;

static int apusys_rv_smc_call(uint32_t smc_id,
			uint64_t a2, uint64_t a3)
{
	struct arm_smccc_res res;
	int    ret = 0;

	pr_info("%s: smc call %d\n", __func__, smc_id);


	arm_smccc_smc(MTK_SIP_APUSYS_CONTROL, smc_id,
				a2, a3, 0, 0, 0, 0, &res);

	ret = (int) res.a0;
	if (ret < 0) {
		pr_info("%s: smc call %d return error(%d)\n",
			__func__, smc_id, ret);
	}

	return ret;
}

/* get reserved memory */
static int apusys_rv_get_reserved_mem(struct device_node *np,
			uint64_t *reserved_pa, uint64_t *reserved_size)
{
	int ret = 0;
	struct device_node *mem_np = NULL;
	struct resource rsr;

	mem_np = of_parse_phandle(np, "memory-region", 0);
	if (mem_np == NULL) {
		pr_info("No apusys memory reserved");
		return -ENOMEM;
	}

	ret = of_address_to_resource(mem_np, 0, &rsr);
	if (ret) {
		pr_info("No memory address assigned to the region with error %d\n", ret);
		return -ENOMEM;
	}

	*reserved_pa   = rsr.start;
	*reserved_size = resource_size(&rsr);

	return 0;
}


static int apusys_rv_parse_dts_node(struct device_node *np,
				uint64_t apusys_part_size,
				struct apusys_secure_info_t *secure_info_tmp,
				uint32_t *are_sram_size,
				uint32_t *regdump_buf_sz)
{
	int out_value = 0;
	int ret = -EINVAL;

	secure_info_tmp->up_code_buf_ofs = 0;
	if (of_property_read_u32(np, "up-code-buf-sz", &out_value) < 0)
		return ret;

#if defined(KASAN_SUPPORT) && ENABLE_APUSYS_ASAN
	if (ENABLE_APUSYS_ASAN && ENABLE_APUSYS_SECURE_BOOT)
		secure_info_tmp->up_code_buf_sz = out_value * 2;
	else
		secure_info_tmp->up_code_buf_sz = out_value;
#else
	secure_info_tmp->up_code_buf_sz = out_value;
#endif
	pr_info("up_code_buf_ofs:0x%x, up_code_buf_sz: 0x%x\n",
					secure_info_tmp->up_code_buf_ofs, secure_info_tmp->up_code_buf_sz);

	/*Maybe not use*/
	secure_info_tmp->up_coredump_ofs = secure_info_tmp->up_code_buf_ofs +
										secure_info_tmp->up_code_buf_sz
										+ apusys_part_size;
	if (of_property_read_u32(np, "up-coredump-buf-sz", &out_value) < 0)
		return ret;

	secure_info_tmp->up_coredump_sz = out_value;
	pr_info("up_coredump_ofs:0x%x, up_coredump_sz:0x%x\n",
				secure_info_tmp->up_coredump_ofs, secure_info_tmp->up_coredump_sz);

	secure_info_tmp->mdla_coredump_ofs = secure_info_tmp->up_coredump_ofs + secure_info_tmp->up_coredump_sz;
	if (of_property_read_u32(np, "mdla-coredump-buf-sz", &out_value) < 0)
		return ret;

	secure_info_tmp->mdla_coredump_sz = out_value;
	pr_info("mdla_coredump_ofs:0x%x, mdla_coredump_sz:0x%x\n",
				secure_info_tmp->mdla_coredump_ofs, secure_info_tmp->mdla_coredump_sz);


	secure_info_tmp->mvpu_coredump_ofs = secure_info_tmp->mdla_coredump_ofs + secure_info_tmp->mdla_coredump_sz;
	if (of_property_read_u32(np, "mvpu-coredump-buf-sz", &out_value) < 0)
		return ret;

	secure_info_tmp->mvpu_coredump_sz = out_value;
	pr_info("mvpu_coredump_ofs:0x%x, mvpu_coredump_sz: 0x%x\n",
				secure_info_tmp->mvpu_coredump_ofs, secure_info_tmp->mvpu_coredump_sz);

	secure_info_tmp->mvpu_sec_coredump_ofs = secure_info_tmp->mvpu_coredump_ofs + secure_info_tmp->mvpu_coredump_sz;
	if (of_property_read_u32(np, "mvpu-sec-coredump-buf-sz", &out_value) < 0)
		return ret;

	secure_info_tmp->mvpu_sec_coredump_sz = out_value;
	pr_info("mvpu_sec_coredump_ofs is 0x%x, mvpu_sec_coredump_sz is 0x%x\n",
				secure_info_tmp->mvpu_sec_coredump_ofs, secure_info_tmp->mvpu_sec_coredump_sz);

	if (of_property_read_u32(np, "ce-coredump-buf-sz", &out_value) < 0)
		return ret;

	*are_sram_size = out_value;
	pr_info("ce-coredump-buf-sz is 0x%x\n", *are_sram_size);

	if (of_property_read_u32(np, "regdump-buf-sz", &out_value) < 0)
		return ret;

	*regdump_buf_sz = out_value;
	pr_info("regdump-buf-sz is 0x%x\n", *regdump_buf_sz);

	return 0;
}

int apu_load_apusys_rv_img(char *rv_compat)
{
	int ret = 0;
	const struct firmware *fw = NULL;
	struct device_node *np;
	uint64_t resr_mem_pa = 0, resr_mem_va = 0, resr_mem_size = 0;
	uint64_t sec_info_mem_pa = 0, sec_info_mem_va = 0, sec_info_size = 0;
	uint64_t sec_mem_addr_pa = 0, sec_mem_addr_va = 0;
	uint64_t aee_coredump_mem_pa = 0, aee_coredump_mem_va = 0, aee_coredump_size = 0;
	uint64_t img_align_size = 0, sec_mem_size = 0, sec_mem_total_size = 0;
	static const char* fw_name = "apusys.sig.img";
	struct apusys_secure_info_t *sec_info_tmp = NULL;
	uint32_t regdump_buf_sz  = 0, are_sram_size = 0;
	uint32_t coredump_buf_sz = 0, xfile_buf_sz  = 0;

	np = of_find_compatible_node(NULL, NULL,
				rv_compat);
	if (np == NULL) {
		pr_info("%s: query %s node fail\n", __func__, rv_compat);
		return -EINVAL;
	}

	sec_info_size = ROUNDUP(sizeof(struct apusys_secure_info_t), APUSYS_MEM_ALIGN);
	sec_info_tmp  = kzalloc(sec_info_size, GFP_KERNEL);
	if (sec_info_tmp == NULL) {
		pr_info("%s: Alloc secure_info struct fail\n", __func__);
		return -ENOMEM;
	}

	ret = apusys_rv_get_reserved_mem(np, &resr_mem_pa, &resr_mem_size);
	if (ret < 0) {
		pr_info("%s: Get reserved memory fail(%d)\n", __func__, ret);
		goto ERROR_FREE_MEM;
	}

	resr_mem_va = (uint64_t)memremap(resr_mem_pa, resr_mem_size, MEMREMAP_WT);
	pr_info("%s:Get reserved memory, vaddr: 0x%llx, paddr: 0x%llx, size:0x%llx\n",
				__func__, resr_mem_va, resr_mem_pa, resr_mem_size);
	//memset((void *)resr_mem_va, 0, resr_mem_size);
	// parse apusys firmware name from 'firmware-name' in dts
	ret = of_property_read_string_index(np, "firmware-name", 0, &fw_name);

	ret = request_firmware(&fw, fw_name, NULL);
	if (ret < 0) {
		pr_info("%s:request_firmware: %s fail: %d\n", __func__, fw_name, ret);
		goto ERROR_FREE_MEM;
	}
	pr_info("%s: request_firmware %s success, fw_size:%lx\n",
			__func__, fw_name, fw->size);

	/* fill in sec_info whith dts property */
	ret = apusys_rv_parse_dts_node(np, fw->size, sec_info_tmp,
				&are_sram_size, &regdump_buf_sz);
	if (ret < 0) {
		pr_info("%s: parse_dts_node Fail\n", __func__);
		goto ERROR_RELEASE_FW;
	}

	coredump_buf_sz = sec_info_tmp->up_coredump_sz +
					sec_info_tmp->mdla_coredump_sz +
					sec_info_tmp->mvpu_coredump_sz +
					sec_info_tmp->mvpu_sec_coredump_sz +
					are_sram_size;

	if (USE_APUSYS_IMG_SZ) {
		sec_mem_size = ROUNDUP((APUSYS_IMG_SIZE + sec_info_tmp->up_code_buf_sz + coredump_buf_sz),
							APUSYS_SEC_MEM_ALIGN);
	} else {
		sec_mem_size = ROUNDUP((fw->size + sec_info_tmp->up_code_buf_sz + coredump_buf_sz),
							APUSYS_SEC_MEM_ALIGN);
	}

	sec_info_tmp->total_sz = sec_mem_size;/*up_code_buffer + sec_info + fw + coredump_buf*/
	pr_info("%s: sec_mem_size = 0x%llx\n", __func__, sec_mem_size);

	memcpy((void *)resr_mem_va, ((void *)fw->data), fw->size);

	pr_info("%s: img addr: dst:0x%llx, src:0x%llx, size:0x%lx\n",
			__func__, resr_mem_va, (uint64_t)fw->data, fw->size);
	/*The address below need sync to ATF*/
	img_align_size  = ROUNDUP(fw->size, APUSYS_MEM_ALIGN);
	sec_info_mem_pa = resr_mem_pa + img_align_size;
	sec_info_mem_va = resr_mem_va + img_align_size;

	memcpy((void *)sec_info_mem_va, (void *)sec_info_tmp, sec_info_size);

	pr_info("%s:secure_info addr_pa:0x%llx, addr_va:dst:0x%llx, src:0x%llx, size:0x%llx\n",
			__func__, sec_info_mem_pa, sec_info_mem_va, (uint64_t)sec_info_tmp, sec_info_size);

	ret = apusys_rv_smc_call(MTK_APUSYS_KERNEL_OP_APUSYS_RV_LOAD_IMAGE,
				resr_mem_size, fw->size);
	if (ret > 0)
		goto ERROR_RELEASE_FW;

	sec_mem_addr_pa = resr_mem_pa + ROUNDUP((img_align_size + sec_info_size) ,
										APUSYS_MEM_IOVA_ALIGN);
	sec_mem_addr_va = resr_mem_va + ROUNDUP((img_align_size + sec_info_size) ,
										APUSYS_MEM_IOVA_ALIGN);

	/*align for iommu_linear_map using*/
	sec_mem_addr_pa = ROUNDUP(sec_mem_addr_pa, APUSYS_MEM_IOVA_ALIGN);
	sec_mem_addr_va = ROUNDUP(sec_mem_addr_va, APUSYS_MEM_IOVA_ALIGN);

	pr_info("%s:secure mem buffer addr:pa:0x%llx, va:0x%llx, size:0x%llx\n",
			__func__, sec_mem_addr_pa, sec_mem_addr_va, sec_mem_size);

	memcpy((void *)sec_info_tmp, (void *)sec_info_mem_va, sec_info_size);
	xfile_buf_sz = sec_info_tmp->up_xfile_sz + sec_info_tmp->mdla_xfile_sz +
					sec_info_tmp->mvpu_xfile_sz + sec_info_tmp->mvpu_sec_xfile_sz;
	pr_info("%s: xfile_buf_sz = 0x%x, apusys_aee_coredump_info_t size = 0x%lx, coredump_buf_sz = 0x%x\n",
		__func__, xfile_buf_sz, sizeof(struct apusys_aee_coredump_info_t), coredump_buf_sz);

#if IS_ENABLED(CONFIG_MTK_APUSYS_APPEND_IOMMU_PAGE_TBL)
	pr_info("%s: ENABLE_APPEND_IOMMU_PAGE_TBL\n",__func__);
	sec_mem_total_size = ROUNDUP((sec_mem_size + APUSYS_IOVA_PAGE), APUSYS_MEM_ALIGN);
#else
	pr_info("%s: NOT-ENABLE_APPEND_IOMMU_PAGE_TBL\n",__func__);
	sec_mem_total_size = ROUNDUP(sec_mem_size, APUSYS_MEM_ALIGN);
#endif

	aee_coredump_mem_pa = ROUNDUP((sec_mem_addr_pa + sec_mem_total_size), APUSYS_MEM_ALIGN);
	aee_coredump_mem_va = ROUNDUP((sec_mem_addr_va + sec_mem_total_size), APUSYS_MEM_ALIGN);
	aee_coredump_size = sizeof(struct apusys_aee_coredump_info_t) + coredump_buf_sz +
		xfile_buf_sz + regdump_buf_sz + sec_info_tmp->ce_bin_sz;
	aee_coredump_size = ROUNDUP(aee_coredump_size, APUSYS_AEE_COREDUMP_MEM_ALIGN);

	pr_info("%s:aee_coredump buffer addr:pa:0x%llx, va:0x%llx, size:0x%llx\n",
			__func__, aee_coredump_mem_pa, aee_coredump_mem_va, aee_coredump_size);


	/* set memory addr,size to mtk_apu */
	sg_apusys_sec_mem_pa   = sec_mem_addr_pa;
	sg_apusys_sec_mem_size = sec_mem_size;
	sg_apusys_sec_mem_va   = sec_mem_addr_va;
	sg_apusys_sec_info_va  = sec_info_mem_va;

	sg_apusys_aee_coredump_mem_pa    = aee_coredump_mem_pa;
	sg_apusys_aee_coredump_mem_size  = aee_coredump_size;
	sg_apusys_aee_coredump_mem_va    = aee_coredump_mem_va;

ERROR_RELEASE_FW:
	if (fw != NULL)
		release_firmware(fw);

ERROR_FREE_MEM:
	if (sec_info_tmp != NULL)
		kfree((void *)sec_info_tmp);

	return ret;
}
EXPORT_SYMBOL(apu_load_apusys_rv_img);

int apu_load_get_mem_info(struct mtk_apu *apu)
{
	if ((apu == NULL) || (sg_apusys_sec_mem_pa == 0))
		return -EINVAL;

	apu->apusys_sec_mem_start = sg_apusys_sec_mem_pa;
	apu->apusys_sec_mem_size  = sg_apusys_sec_mem_size;
	apu->apu_sec_mem_base     = (void *)sg_apusys_sec_mem_va;
	apu->apusys_sec_info      = (struct apusys_secure_info_t *)sg_apusys_sec_info_va;

	apu->apusys_aee_coredump_mem_start = sg_apusys_aee_coredump_mem_pa;
	apu->apusys_aee_coredump_mem_size  = sg_apusys_aee_coredump_mem_size;
	apu->apu_aee_coredump_mem_base     = (void *)sg_apusys_aee_coredump_mem_va;
	apu->apusys_aee_coredump_info      = (struct apusys_aee_coredump_info_t *)sg_apusys_aee_coredump_mem_va;

	return 0;
}
EXPORT_SYMBOL(apu_load_get_mem_info);

int apu_load_check_sapu_datamem_size(void)
{
	struct device_node *np = NULL;
	uint32_t datamem_size_of_trusty = 0;
	uint32_t datamem_size_of_ssmr = 0;

	np = of_find_compatible_node(NULL, NULL,
				"mediatek,trusty-sapu");
	if (np == NULL) {
		pr_info("%s: query mediatek,trusty-sapu node fail\n", __func__);
		return -EINVAL;
	}

	if (of_property_read_u32_index(np, "datamem-size", 1, &datamem_size_of_trusty) < 0) {
		pr_info("%s: read datamem-size in 'mediatek,trusty-sapu' fail\n", __func__);
		return -EINVAL;
	}

	np = of_find_compatible_node(NULL, NULL,
				"mediatek,memory-ssmr-features");
	if (np == NULL) {
		pr_info("%s: query mediatek,memory-ssmr-features node fail\n", __func__);
		return -EINVAL;
	}

	if (of_property_read_u32_index(np, "sapu-data-shm-size", 1, &datamem_size_of_ssmr) < 0) {
		pr_info("%s: read sapu-data-shm-size in 'mediatek,memory-ssmr-features' fail\n", __func__);
		return -EINVAL;
	}

	pr_info("%s: Get sapu datamem size[trusty-sapu:0x%x, ssmr-features:0x%x]\n",
		__func__, datamem_size_of_trusty, datamem_size_of_ssmr);

	if (datamem_size_of_trusty != datamem_size_of_ssmr) {
		pr_info("%s: sapu datamem size mismatch", __func__);
		return -EINVAL;
	}

	return 0;
}
EXPORT_SYMBOL(apu_load_check_sapu_datamem_size);
