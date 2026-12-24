/*
 * Écran de la recovery : gros boutons sur /dev/fb0, au doigt ou avec
 * volume haut/bas (choisir) et power (valider).
 *   ui police.psf            sur le téléphone
 *   ui police.psf image.ppm  dessine une image d'essai (1220x2712) et quitte
 */
#include <dirent.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static const struct { const char *nom, *cmd; int confirmer; } btn[] = {
	{ "Verifier le disque", "e2fsck -f -p /dev/disk/by-partlabel/userdata", 0 },
	{ "Monter le systeme", "monter", 0 },
	{ "Demonter", "demonter", 0 },
	{ "Derniers paquets", "grep -E ' (upgraded|installed|removed) ' /mnt/var/log/pacman.log | tail -n 14 | cut -d' ' -f3-", 0 },
	{ "Redemarrer", "demonter && reboot -f", 1 },
	{ "Fastboot", "demonter && vers-fastboot", 1 },
	{ "Eteindre", "demonter && poweroff -f", 1 },
};
#define NB ((int)(sizeof(btn) / sizeof(*btn)))
#define LIGNES 16

static uint32_t *image;
static int fb = -1, larg, haut; /* larg : pixels par ligne, marge comprise */
static unsigned char police[1 << 17];
static int gl, gh, gtaille, gdebut, gnb;
static char sortie[LIGNES][128];

static int charger_police(const char *f)
{
	FILE *p = fopen(f, "rb");
	size_t n;

	if (!p)
		return -1;
	n = fread(police, 1, sizeof(police), p);
	fclose(p);
	if (n > 32 && !memcmp(police, "\x72\xb5\x4a\x86", 4)) { /* PSF2 */
		uint32_t h[8];

		memcpy(h, police, sizeof(h));
		gdebut = h[2], gnb = h[4], gtaille = h[5], gh = h[6], gl = h[7];
	} else if (n > 4 && police[0] == 0x36 && police[1] == 0x04) { /* PSF1 */
		gdebut = 4, gnb = 256, gtaille = gh = police[3], gl = 8;
	} else {
		return -1;
	}
	return gl > 0 && gh > 0 && (size_t)gdebut + (size_t)gnb * gtaille <= n ? 0 : -1;
}

static void rect(int x, int y, int l, int h, uint32_t c)
{
	for (int j = y; j < y + h && j < haut; j++)
		for (int i = x; i < x + l && i < larg; i++)
			image[j * larg + i] = c;
}

static void texte(int x, int y, const char *s, int k, uint32_t c)
{
	for (; *s && x + gl * k <= larg; s++, x += gl * k) {
		unsigned char car = *s;
		const unsigned char *g = police + gdebut + (car < gnb ? car : '?') * gtaille;

		for (int j = 0; j < gh; j++)
			for (int i = 0; i < gl; i++)
				if (g[j * ((gl + 7) / 8) + i / 8] & (0x80 >> i % 8))
					rect(x + i * k, y + j * k, k, k, c);
	}
}

/* Position des boutons : sert au dessin et au toucher */
static int bouton_y(int i) { return haut / 10 + i * (haut * 8 / 100); }
static int bouton_h(void) { return haut * 7 / 100; }

static void dessiner(int choix, int confirmer)
{
	int k = larg / (gl * 24), kp = larg / (gl * 70);

	if (k < 1)
		k = 1;
	if (kp < 1)
		kp = 1;
	rect(0, 0, larg, haut, 0x101418);
	texte(larg / 20, haut / 30, "Recovery diting", k + 1, 0xff8c00);
	for (int i = 0; i < NB; i++) {
		int y = bouton_y(i);

		rect(larg / 20, y, larg * 9 / 10, bouton_h(),
		     i != choix ? 0x26303a : confirmer ? 0xb03030 : 0xff8c00);
		texte(larg / 10, y + (bouton_h() - gh * k) / 2,
		      i == choix && confirmer ? "Encore pour confirmer" : btn[i].nom,
		      k, i == choix ? 0x000000 : 0xffffff);
	}
	for (int i = 0; i < LIGNES; i++)
		texte(larg / 40, bouton_y(NB) + haut / 100 + i * (gh * kp + 4),
		      sortie[i], kp, 0xc0c8d0);
	/*
	 * write() et non mmap() : la dalle (mode commande) n'est rafraichie que si
	 * le pilote est prevenu, et le mmap de msm ne le previent pas.
	 */
	if (fb >= 0) {
		size_t fait = 0, total = (size_t)larg * haut * 4;

		while (fait < total) {
			ssize_t r = pwrite(fb, (char *)image + fait, total - fait, fait);

			if (r <= 0) {
				perror("ui : ecriture de l'ecran");
				exit(1); /* le hook relance */
			}
			fait += r;
		}
	}
}

static void ligne(const char *s)
{
	memmove(sortie[0], sortie[1], sizeof(sortie) - sizeof(sortie[0]));
	snprintf(sortie[LIGNES - 1], sizeof(sortie[0]), "%.*s",
		 (int)strcspn(s, "\r\n"), s);
}

static void lancer(int i)
{
	char cmd[256], buf[128];
	FILE *p;
	int rc;

	ligne("");
	snprintf(buf, sizeof(buf), "> %s", btn[i].nom);
	ligne(buf);
	dessiner(i, 0);
	snprintf(cmd, sizeof(cmd), "(%s) 2>&1", btn[i].cmd);
	if (!(p = popen(cmd, "r"))) {
		ligne("impossible");
		return;
	}
	while (fgets(buf, sizeof(buf), p)) {
		ligne(buf);
		dessiner(i, 0);
	}
	rc = pclose(p);
	ligne(rc ? "Echec ou avertissement." : "Fait.");
}

int main(int argc, char **argv)
{
	struct pollfd fds[32];
	struct input_absinfo ax[32] = { 0 }, ay[32] = { 0 };
	int n = 0, choix = 0, confirmer = 0, tx = -1, ty = -1, touche = 0, dernier = 0;

	if (argc < 2 || charger_police(argv[1])) {
		fprintf(stderr, "ui : police illisible\n");
		return 1;
	}
	if (argc > 2) {
		larg = 1220, haut = 2712;
		image = calloc(larg * haut, 4);
		ligne("> Verifier le disque");
		ligne("Exemple de sortie.");
		dessiner(0, 0);
		FILE *f = fopen(argv[2], "wb");
		fprintf(f, "P6 %d %d 255\n", larg, haut);
		for (int i = 0; i < larg * haut; i++) {
			unsigned char c[3] = { image[i] >> 16, image[i] >> 8, image[i] };
			fwrite(c, 1, 3, f);
		}
		return fclose(f) != 0;
	}

	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo fix;

	fb = open("/dev/fb0", O_RDWR);
	if (fb < 0 || ioctl(fb, FBIOGET_VSCREENINFO, &v) ||
	    ioctl(fb, FBIOGET_FSCREENINFO, &fix) || v.bits_per_pixel != 32) {
		fprintf(stderr, "ui : pas d'ecran 32 bits sur /dev/fb0\n");
		return 1;
	}
	/* allume la dalle meme si la console du noyau ne l'a pas fait */
	v.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
	ioctl(fb, FBIOPUT_VSCREENINFO, &v);
	ioctl(fb, FBIOBLANK, FB_BLANK_UNBLANK);
	larg = fix.line_length / 4, haut = v.yres;
	image = calloc((size_t)larg * haut, 4);
	if (!image)
		return 1;

	DIR *d = opendir("/dev/input");
	for (struct dirent *e; d && n < 32 && (e = readdir(d));) {
		char chemin[280];

		if (strncmp(e->d_name, "event", 5))
			continue;
		snprintf(chemin, sizeof(chemin), "/dev/input/%s", e->d_name);
		fds[n].fd = open(chemin, O_RDONLY | O_NONBLOCK);
		fds[n].events = POLLIN;
		if (fds[n].fd < 0)
			continue;
		ioctl(fds[n].fd, EVIOCGABS(ABS_MT_POSITION_X), &ax[n]);
		ioctl(fds[n].fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay[n]);
		n++;
	}

	for (;;) {
		struct input_event e;
		int valider = -1;

		dessiner(choix, confirmer);
		if (poll(fds, n, -1) < 0)
			continue;
		for (int i = 0; i < n; i++) {
			while (read(fds[i].fd, &e, sizeof(e)) == sizeof(e)) {
				if (e.type == EV_KEY && e.value == 1) {
					if (e.code == KEY_VOLUMEUP)
						choix = (choix + NB - 1) % NB, confirmer = 0;
					else if (e.code == KEY_VOLUMEDOWN)
						choix = (choix + 1) % NB, confirmer = 0;
					else if (e.code == KEY_POWER)
						valider = choix;
					else if (e.code == BTN_TOUCH)
						touche = 1;
				} else if (e.type == EV_KEY && e.code == BTN_TOUCH && !e.value) {
					touche = 0;
					dernier = 1; /* doigt leve */
				} else if (e.type == EV_ABS && e.code == ABS_MT_POSITION_X && ax[i].maximum) {
					tx = (long)e.value * larg / (ax[i].maximum + 1);
				} else if (e.type == EV_ABS && e.code == ABS_MT_POSITION_Y && ay[i].maximum) {
					ty = (long)e.value * haut / (ay[i].maximum + 1);
				} else if (e.type == EV_SYN && dernier && !touche) {
					dernier = 0;
					for (int b = 0; b < NB; b++)
						if (tx >= larg / 20 && tx < larg * 19 / 20 &&
						    ty >= bouton_y(b) && ty < bouton_y(b) + bouton_h()) {
							if (b != choix)
								confirmer = 0;
							choix = valider = b;
						}
				}
			}
		}
		if (valider < 0)
			continue;
		if (btn[valider].confirmer && !confirmer) {
			confirmer = 1;
			continue;
		}
		confirmer = 0;
		lancer(valider);
		/* les appuis faits pendant la commande sont oublies */
		for (int i = 0; i < n; i++)
			while (read(fds[i].fd, &e, sizeof(e)) == sizeof(e))
				;
	}
}
