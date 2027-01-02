// SPDX-License-Identifier: GPL-2.0
/* Essai : pourquoi la liaison PCIe ne se coupe pas en veille ; force=1 l'autorise */
#include <linux/kprobes.h>
#include <linux/module.h>
#include <linux/pci.h>

static bool force;
module_param(force, bool, 0644);

struct garde { bool *pme; };

static void voir(struct pci_bus *bus)
{
	struct pci_dev *p;

	list_for_each_entry(p, &bus->devices, bus_list) {
		pr_info("pcieveille: %s pilote=%s etat=%d active=%d reveil=%d pme=0x%x pm_cap=%d bridge_d3=%d skip=%d\n",
			pci_name(p), p->dev.driver ? p->dev.driver->name : "-", p->current_state,
			pci_is_enabled(p), device_may_wakeup(&p->dev), p->pme_support, p->pm_cap,
			p->bridge_d3, p->skip_bus_pm);
		if (p->subordinate)
			voir(p->subordinate);
	}
}

static int entree(struct kretprobe_instance *ri, struct pt_regs *regs)
{
	struct pci_host_bridge *b = (void *)regs->regs[0];

	((struct garde *)ri->data)->pme = (void *)regs->regs[1];
	voir(b->bus);
	return 0;
}

static int sortie(struct kretprobe_instance *ri, struct pt_regs *regs)
{
	struct garde *g = (void *)ri->data;

	pr_info("pcieveille: reponse=%lu pme_d3cold=%d force=%d\n", regs->regs[0] & 1, *g->pme, force);
	if (force) {
		*g->pme = true;		/* la puce Wi-Fi garde son alimentation */
		regs->regs[0] = 1;
	}
	return 0;
}

static struct kretprobe sonde = {
	.kp.symbol_name = "pci_host_common_d3cold_possible",
	.entry_handler = entree,
	.handler = sortie,
	.data_size = sizeof(struct garde),
	.maxactive = 4,
};

static int apres(struct kretprobe_instance *ri, struct pt_regs *regs)
{
	pr_info("pcieveille: %s rend %ld\n", get_kretprobe(ri)->kp.symbol_name, (long)(int)regs->regs[0]);
	return 0;
}

static struct kretprobe s2 = { .kp.symbol_name = "dw_pcie_suspend_noirq", .handler = apres, .maxactive = 4 };
static struct kretprobe s3 = { .kp.symbol_name = "dw_pcie_resume_noirq", .handler = apres, .maxactive = 4 };
static struct kretprobe *toutes[] = { &sonde, &s2, &s3 };

static int __init debut(void) { return register_kretprobes(toutes, ARRAY_SIZE(toutes)); }
static void __exit fin(void) { unregister_kretprobes(toutes, ARRAY_SIZE(toutes)); }
module_init(debut);
module_exit(fin);
MODULE_DESCRIPTION("Essai de veille PCIe");
MODULE_LICENSE("GPL");
