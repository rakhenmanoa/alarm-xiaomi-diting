# Compile le seul module qcom-camss-icp contre les en-têtes du noyau en cours.
# Usage : make extraire && make
KDIR ?= /usr/lib/modules/$(shell uname -r)/build
# version portée sur 7.4, plus ses corrections (fixups.patch)
PORT ?= $(CURDIR)/../../pkgbuilds/linux-diting/ports/7.4
PATCH ?= $(PORT)/0934-media-qcom-camss-Add-the-ICP-driver-and-its-HFI-layer.patch
FIXUPS ?= $(PORT)/fixups.patch
# nœud V4L2 de l'IPE (camss-ipe.c) et autotest
IPE ?= $(CURDIR)/../../pkgbuilds/linux-diting/0943-media-qcom-camss-Add-the-IPE-mem2mem-node.patch

obj-m += qcom-camss-icp.o
qcom-camss-icp-objs := camss-icp.o camss-icp-hfi.o camss-bps.o camss-ipe.o

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules

# Les fichiers neufs du patch 0934 ; les hunks sur camss.c, Kconfig et
# Makefile échouent ici (fichiers absents), c'est normal.
extraire:
	rm -rf .tmp && mkdir .tmp
	-patch -f -Np1 -d .tmp --no-backup-if-mismatch < $(PATCH) >/dev/null
	-patch -f -Np1 -d .tmp --no-backup-if-mismatch < $(FIXUPS) >/dev/null
	-patch -f -Np1 -d .tmp --no-backup-if-mismatch < $(IPE) >/dev/null
	test -f .tmp/drivers/media/platform/qcom/camss/camss-ipe.c
	cp .tmp/drivers/media/platform/qcom/camss/camss-icp*.[ch] .tmp/drivers/media/platform/qcom/camss/camss-bps.c .tmp/drivers/media/platform/qcom/camss/camss-ipe.c .
	rm -rf .tmp

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
