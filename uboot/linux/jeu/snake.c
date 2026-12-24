/*
 * Snake pour le diting, dessiné sur /dev/fb0 : essai du démarrage par clé USB.
 * Glisser le doigt pour tourner. Volume haut/bas : à gauche, à droite.
 * Power : pause.
 *   snake police.psf              sur le téléphone ; se termine pour redémarrer
 *   snake police.psf image.ppm N  joue seul N coups, écrit l'image (essai sur PC)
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
#include <time.h>
#include <unistd.h>

#define COLS 20
#define MAXL 40
#define FOND 0x101418
#define DAMIER 0x171d23
#define VERT 0x43a047
#define TETE 0xa5d6a7
#define ROUGE 0xe53935
#define ORANGE 0xff8c00
#define BLANC 0xffffff
#define GRIS 0x9aa7b4

struct pt { int x, y; };

static uint32_t *image;
static int fb = -1, larg, haut, pas; /* pas : pixels par ligne du tampon */
static int sale0, sale1;             /* lignes à renvoyer à l'écran */
static unsigned char police[1 << 17];
static int gl, gh, gtaille, gdebut, gnb;

static int lignes, cote, px, py, barre_y, barre_h;
static struct pt corps[COLS * MAXL], pomme, dir, file[2];
static int longueur, nfile, score, record;
static enum { JEU, PAUSE, PERDU } etat;

static int charger_police(const char *f)
{
	FILE *p = fopen(f, "rb");
	size_t n;

	if (!p)
		return -1;
	n = fread(police, 1, sizeof(police), p);
	fclose(p);
	if (n > 32 && !memcmp(police, "\x72\xb5\x4a\x86", 4)) {
		uint32_t h[8];

		memcpy(h, police, sizeof(h));
		gdebut = h[2], gnb = h[4], gtaille = h[5], gh = h[6], gl = h[7];
	} else if (n > 4 && police[0] == 0x36 && police[1] == 0x04) {
		gdebut = 4, gnb = 256, gtaille = gh = police[3], gl = 8;
	} else {
		return -1;
	}
	return gl > 0 && gh > 0 && (size_t)gdebut + (size_t)gnb * gtaille <= n ? 0 : -1;
}

static void rect(int x, int y, int l, int h, uint32_t c)
{
	int x1 = x + l > larg ? larg : x + l, y1 = y + h > haut ? haut : y + h;

	x = x < 0 ? 0 : x, y = y < 0 ? 0 : y;
	for (int j = y; j < y1; j++)
		for (int i = x; i < x1; i++)
			image[j * pas + i] = c;
	if (y < sale0)
		sale0 = y;
	if (y1 > sale1)
		sale1 = y1;
}

static void disque(int cx, int cy, int r, uint32_t c)
{
	for (int j = -r; j <= r; j++) {
		int i = 0;

		while ((i + 1) * (i + 1) + j * j <= r * r)
			i++;
		rect(cx - i, cy + j, 2 * i + 1, 1, c);
	}
}

static void texte(int x, int y, const char *s, int k, uint32_t c)
{
	for (; *s; s++, x += gl * k) {
		unsigned char car = *s;
		const unsigned char *g = police + gdebut + (car < gnb ? car : '?') * gtaille;

		for (int j = 0; j < gh; j++)
			for (int i = 0; i < gl; i++)
				if (g[j * ((gl + 7) / 8) + i / 8] & (0x80 >> i % 8))
					rect(x + i * k, y + j * k, k, k, c);
	}
}

static void centre(int y, const char *s, int k, uint32_t c)
{
	texte((larg - (int)strlen(s) * gl * k) / 2, y, s, k, c);
}

/* write() et non mmap() : seul moyen de prévenir le pilote msm (dalle en mode commande) */
static void montrer(void)
{
	size_t p = (size_t)sale0 * pas * 4, fin = (size_t)sale1 * pas * 4;

	while (fb >= 0 && p < fin) {
		ssize_t r = pwrite(fb, (char *)image + p, fin - p, p);

		if (r <= 0) {
			perror("snake : ecran");
			exit(1);
		}
		p += r;
	}
	sale0 = haut, sale1 = 0;
}

static void case_vide(struct pt p)
{
	rect(px + p.x * cote, py + p.y * cote, cote, cote,
	     (p.x + p.y) % 2 ? FOND : DAMIER);
}

static void case_corps(struct pt p, uint32_t c)
{
	int m = cote / 16 + 1;

	case_vide(p);
	rect(px + p.x * cote + m, py + p.y * cote + m, cote - 2 * m, cote - 2 * m, c);
}

static void case_tete(void)
{
	struct pt p = corps[0];
	int cx = px + p.x * cote + cote / 2, cy = py + p.y * cote + cote / 2;
	int a = cote / 6, b = cote / 5, r = cote / 10 + 1;

	case_corps(p, TETE);
	/* les yeux, vers l'avant */
	disque(cx + dir.x * a + dir.y * b, cy + dir.y * a + dir.x * b, r, FOND);
	disque(cx + dir.x * a - dir.y * b, cy + dir.y * a - dir.x * b, r, FOND);
}

static void case_pomme(void)
{
	int cx = px + pomme.x * cote + cote / 2, cy = py + pomme.y * cote + cote / 2;

	case_vide(pomme);
	disque(cx, cy + cote / 16, cote * 3 / 8, ROUGE);
	rect(cx - cote / 24, cy - cote / 2 + 2, cote / 12 + 1, cote / 5, VERT);
}

static int occupe(struct pt p, int n)
{
	for (int i = 0; i < n; i++)
		if (corps[i].x == p.x && corps[i].y == p.y)
			return 1;
	return 0;
}

static void placer_pomme(void)
{
	int libres = COLS * lignes - longueur, n;
	struct pt p;

	if (libres <= 0)
		return;
	n = rand() % libres;
	for (p.y = 0; p.y < lignes; p.y++)
		for (p.x = 0; p.x < COLS; p.x++)
			if (!occupe(p, longueur) && n-- == 0) {
				pomme = p;
				return;
			}
}

static void entete(void)
{
	char s[40];

	rect(0, 0, larg, py - 6, FOND);
	texte(px, haut / 30, "Snake", 4, ORANGE);
	snprintf(s, sizeof(s), "%d", score);
	texte(larg - px - (int)strlen(s) * gl * 4, haut / 30, s, 4, BLANC);
	snprintf(s, sizeof(s), "Record %d", record);
	texte(larg - px - (int)strlen(s) * gl * 2, haut / 30 + gh * 4 + 6, s, 2, GRIS);
}

static void bouton(int i, const char *s, uint32_t c)
{
	int l = (larg - 3 * px) / 2, x = px + i * (l + px);

	rect(x, barre_y, l, barre_h, c);
	texte(x + (l - (int)strlen(s) * gl * 3) / 2, barre_y + (barre_h - gh * 3) / 2,
	      s, 3, BLANC);
}

static void barre(void)
{
	bouton(0, etat == JEU ? "Pause" : etat == PAUSE ? "Reprendre" : "Rejouer", 0x1976d2);
	bouton(1, "Redemarrer", 0x37474f);
}

/* Dit si Linux voit lui aussi un disque USB */
static void pied(int force)
{
	static int avant = -1;
	char chemin[64], lien[512];
	int vu = 0;

	for (char c = 'a'; c <= 'z'; c++) {
		ssize_t n;

		snprintf(chemin, sizeof(chemin), "/sys/block/sd%c", c);
		n = readlink(chemin, lien, sizeof(lien) - 1);
		if (n > 0) {
			lien[n] = 0;
			vu |= strstr(lien, "/usb") != NULL;
		}
	}
	if (vu == avant && !force)
		return;
	avant = vu;
	rect(0, barre_y + barre_h, larg, haut, FOND);
	centre(barre_y + barre_h + haut / 100,
	       vu ? "Cle USB vue par Linux : oui" : "Cle USB vue par Linux : non", 2, GRIS);
}

static void tout_dessiner(void)
{
	struct pt p;

	rect(0, 0, larg, haut, FOND);
	rect(px - 6, py - 6, COLS * cote + 12, lignes * cote + 12, 0x455a64);
	for (p.y = 0; p.y < lignes; p.y++)
		for (p.x = 0; p.x < COLS; p.x++)
			case_vide(p);
	for (int i = longueur - 1; i > 0; i--)
		case_corps(corps[i], VERT);
	case_tete();
	case_pomme();
	entete();
	barre();
	pied(1);
	if (etat != JEU) {
		int y = py + lignes * cote / 3;

		rect(px + cote, y, (COLS - 2) * cote, 6 * cote, 0x26303a);
		centre(y + cote, etat == PAUSE ? "Pause" : "Perdu !", 5, ORANGE);
		centre(y + 4 * cote, etat == PAUSE ? "Toucher Reprendre" : "Toucher Rejouer", 2, BLANC);
	}
}

static void nouvelle_partie(void)
{
	longueur = 4, score = 0, nfile = 0, etat = JEU;
	dir = (struct pt){ 1, 0 };
	for (int i = 0; i < longueur; i++)
		corps[i] = (struct pt){ COLS / 2 - i, lignes / 2 };
	placer_pomme();
}

static void tourner(struct pt d)
{
	struct pt avant = nfile ? file[nfile - 1] : dir;

	/* ni demi-tour, ni répétition */
	if (etat == JEU && nfile < 2 && d.x * avant.x + d.y * avant.y == 0)
		file[nfile++] = d;
}

static void avancer(void)
{
	struct pt t;
	int mange;

	if (nfile) {
		dir = file[0];
		file[0] = file[1];
		nfile--;
	}
	t = (struct pt){ corps[0].x + dir.x, corps[0].y + dir.y };
	mange = t.x == pomme.x && t.y == pomme.y;
	/* la queue s'en va, sauf si on mange : sa case est libre */
	if (t.x < 0 || t.y < 0 || t.x >= COLS || t.y >= lignes ||
	    occupe(t, longueur - !mange)) {
		etat = PERDU;
		tout_dessiner();
		return;
	}
	if (!mange)
		case_vide(corps[longueur - 1]);
	else
		longueur++;
	memmove(corps + 1, corps, (longueur - 1) * sizeof(*corps));
	corps[0] = t;
	case_corps(corps[1], VERT);
	case_tete();
	if (mange) {
		score++;
		if (score > record)
			record = score;
		if (longueur == COLS * lignes) {
			etat = PERDU;
			tout_dessiner();
			return;
		}
		placer_pomme();
		case_pomme();
		entete();
	}
}

static void preparer(void)
{
	image = calloc((size_t)pas * haut, 4);
	if (!image)
		exit(1);
	cote = larg * 94 / 100 / COLS;
	px = (larg - COLS * cote) / 2;
	py = haut * 12 / 100;
	barre_h = haut * 6 / 100;
	lignes = (haut * 87 / 100 - py) / cote;
	if (lignes > MAXL)
		lignes = MAXL;
	barre_y = py + lignes * cote + haut / 100;
	srand(time(NULL));
	nouvelle_partie();
}

/* Joue seul, pour vérifier les règles et le dessin */
static int essai(const char *f, int n)
{
	static const struct pt d4[] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
	FILE *p;

	larg = 1220, haut = 2712, pas = 1248;
	preparer();
	tout_dessiner();
	while (n-- && etat == JEU) {
		int meilleur = 1 << 30;
		struct pt choix = dir;

		for (int i = 0; i < 4; i++) {
			struct pt t = { corps[0].x + d4[i].x, corps[0].y + d4[i].y };
			int dist = abs(t.x - pomme.x) + abs(t.y - pomme.y);

			if (t.x < 0 || t.y < 0 || t.x >= COLS || t.y >= lignes ||
			    occupe(t, longueur - 1) || dist >= meilleur)
				continue;
			meilleur = dist, choix = d4[i];
		}
		tourner(choix);
		avancer();
	}
	printf("score %d, longueur %d, %s\n", score, longueur, etat == JEU ? "en jeu" : "perdu");
	/* le dessin par morceaux doit donner la même image que le dessin complet */
	uint32_t *avant = malloc((size_t)pas * haut * 4);
	memcpy(avant, image, (size_t)pas * haut * 4);
	tout_dessiner();
	printf("dessin %s\n", memcmp(avant, image, (size_t)pas * haut * 4) ? "DIFFERENT" : "identique");
	free(avant);
	if (!(p = fopen(f, "wb")))
		return 1;
	fprintf(p, "P6 %d %d 255\n", larg, haut);
	for (int j = 0; j < haut; j++)
		for (int i = 0; i < larg; i++) {
			uint32_t v = image[j * pas + i];
			unsigned char c[3] = { v >> 16, v >> 8, v };

			fwrite(c, 1, 3, p);
		}
	free(image);
	return fclose(p) != 0;
}

static long maintenant(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void basculer(void)
{
	if (etat == PERDU)
		nouvelle_partie();
	else
		etat = etat == JEU ? PAUSE : JEU;
	tout_dessiner();
}

int main(int argc, char **argv)
{
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo fix;
	struct pollfd fds[32];
	struct input_absinfo ax[32] = { 0 }, ay[32] = { 0 };
	int n = 0, tx = 0, ty = 0, ox = -1, oy = -1, glisse = 0;
	long prochain;

	if (argc < 2 || charger_police(argv[1])) {
		fprintf(stderr, "snake : police illisible\n");
		return 1;
	}
	if (argc > 3)
		return essai(argv[2], atoi(argv[3]));

	fb = open("/dev/fb0", O_RDWR);
	if (fb < 0 || ioctl(fb, FBIOGET_VSCREENINFO, &v) ||
	    ioctl(fb, FBIOGET_FSCREENINFO, &fix) || v.bits_per_pixel != 32) {
		fprintf(stderr, "snake : pas d'ecran 32 bits sur /dev/fb0\n");
		return 1;
	}
	v.activate = FB_ACTIVATE_NOW | FB_ACTIVATE_FORCE;
	ioctl(fb, FBIOPUT_VSCREENINFO, &v);
	ioctl(fb, FBIOBLANK, FB_BLANK_UNBLANK);
	larg = v.xres, haut = v.yres, pas = fix.line_length / 4;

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

	preparer();
	tout_dessiner();
	montrer();
	prochain = maintenant() + 800;
	for (;;) {
		long reste = prochain - maintenant();
		struct input_event e;

		poll(fds, n, etat != JEU ? 1000 : reste > 0 ? (int)reste : 0);
		for (int i = 0; i < n; i++) {
			while (read(fds[i].fd, &e, sizeof(e)) == sizeof(e)) {
				if (e.type == EV_KEY && e.value == 1 && e.code == KEY_VOLUMEUP) {
					tourner((struct pt){ dir.y, -dir.x });
				} else if (e.type == EV_KEY && e.value == 1 && e.code == KEY_VOLUMEDOWN) {
					tourner((struct pt){ -dir.y, dir.x });
				} else if (e.type == EV_KEY && e.value == 1 && e.code == KEY_POWER) {
					basculer();
				} else if (e.type == EV_KEY && e.code == BTN_TOUCH) {
					if (e.value) {
						ox = -1, glisse = 0;
					} else if (!glisse && ty >= barre_y && ty < barre_y + barre_h) {
						if (tx >= larg / 2) {
							close(fb);
							return 0; /* le hook redémarre */
						}
						basculer();
					}
				} else if (e.type == EV_ABS && e.code == ABS_MT_POSITION_X && ax[i].maximum) {
					tx = (long)e.value * larg / (ax[i].maximum + 1);
				} else if (e.type == EV_ABS && e.code == ABS_MT_POSITION_Y && ay[i].maximum) {
					ty = (long)e.value * haut / (ay[i].maximum + 1);
				} else if (e.type == EV_SYN && e.code == SYN_REPORT && ax[i].maximum) {
					int dx = tx - ox, dy = ty - oy;

					if (ox < 0) {
						ox = tx, oy = ty;
					} else if (abs(dx) > larg / 16 || abs(dy) > larg / 16) {
						tourner(abs(dx) > abs(dy) ?
							(struct pt){ dx > 0 ? 1 : -1, 0 } :
							(struct pt){ 0, dy > 0 ? 1 : -1 });
						ox = tx, oy = ty, glisse = 1;
					}
				}
			}
		}
		if (etat != JEU) {
			pied(0);
			prochain = maintenant() + 500;
		} else if (maintenant() >= prochain) {
			int vitesse = 190 - 4 * score;

			avancer();
			pied(0);
			prochain = maintenant() + (vitesse < 80 ? 80 : vitesse);
		}
		montrer();
	}
}
