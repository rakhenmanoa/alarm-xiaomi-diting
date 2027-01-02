// SPDX-License-Identifier: GPL-2.0
/*
 * Essai : prend la place du pilote du moteur de chiffrement, seul consommateur
 * encore attendu, pour que les interconnexions relachent les bandes passantes
 * du demarrage. Garde avant cela une reserve pour l'UFS.
 */
#include <linux/interconnect.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>

static uint ddr = 2915200, cfg = 819200;	/* HS-G4, 2 voies, serie B */
module_param(ddr, uint, 0444);
module_param(cfg, uint, 0444);

static struct device *ufs;
static struct icc_path *p_ddr, *p_cfg;

static int iccrelache_probe(struct platform_device *pdev)
{
	dev_info(&pdev->dev, "interconnexions relachees, reserve UFS %u et %u\n", ddr, cfg);
	return 0;
}

/* Endormi, l'UFS est arrete : sa reserve empecherait la memoire de dormir */
static int iccrelache_dort(struct device *dev)
{
	icc_set_bw(p_cfg, 0, 0);
	return icc_set_bw(p_ddr, 0, 0);
}

/* Avant la reprise de l'UFS, qui vient dans une phase suivante */
static int iccrelache_reveil(struct device *dev)
{
	icc_set_bw(p_ddr, ddr, ddr);
	return icc_set_bw(p_cfg, cfg, cfg);
}

static const struct dev_pm_ops pm = {
	NOIRQ_SYSTEM_SLEEP_PM_OPS(iccrelache_dort, iccrelache_reveil)
};

static const struct of_device_id ids[] = { { .compatible = "qcom,sm8450-qce" }, { } };
static struct platform_driver pilote = {
	.probe = iccrelache_probe,
	.driver = { .name = "iccrelache", .of_match_table = ids, .pm = &pm, .suppress_bind_attrs = true },
};

static int __init debut(void)
{
	int ret;

	ufs = bus_find_device_by_name(&platform_bus_type, NULL, "1d84000.ufshc");
	if (!ufs)
		return -ENODEV;
	p_ddr = of_icc_get(ufs, "ufs-ddr");
	p_cfg = of_icc_get(ufs, "cpu-ufs");
	if (IS_ERR_OR_NULL(p_ddr) || IS_ERR_OR_NULL(p_cfg)) {
		ret = -ENODEV;
		goto err;
	}
	ret = icc_set_bw(p_ddr, ddr, ddr);
	if (!ret)
		ret = icc_set_bw(p_cfg, cfg, cfg);
	if (!ret)
		ret = platform_driver_register(&pilote);
	if (!ret)
		return 0;
err:
	if (!IS_ERR_OR_NULL(p_ddr))
		icc_put(p_ddr);
	if (!IS_ERR_OR_NULL(p_cfg))
		icc_put(p_cfg);
	put_device(ufs);
	return ret;
}
module_init(debut);	/* pas de sortie : reste charge jusqu'au redemarrage */
MODULE_DESCRIPTION("Essai de relachement des interconnexions");
MODULE_LICENSE("GPL");
