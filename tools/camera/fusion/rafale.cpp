// aperçu -> photo -> aperçu, comme plasma-camera ; affiche par image la moyenne Y/U/V, l'exposition et le gain
#include <libcamera/libcamera.h>
#include <sys/mman.h>
#include <cmath>
#include <string>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <vector>
#include "fusion.h"
#include <chrono>
using namespace libcamera;
static std::vector<Fusion::Frame> raf; static double tcopie; static float prec=-1; static bool stable;
static std::shared_ptr<Camera> cam; static std::mutex mu; static std::condition_variable cv;
static int seen, want; static bool still, fin; static const char *phase; static StreamConfiguration *sc;
static std::map<const FrameBuffer *, uint8_t *> maps; static bool rgb; static int skip = 1;
struct S { double y = 0, u = 0, v = 0; };
static S mes(const FrameBuffer *b) {
	const uint8_t *p = maps[b]; S s; long n = 0; const int w = sc->size.width, h = sc->size.height, st = sc->stride;
	for (int j = h / 8; j < h * 7 / 8; j += 16) for (int i = w / 8 & ~1; i < w * 7 / 8; i += 16, n++) {
		if (rgb) { const uint8_t *q = p + j * st + 4 * i; double r = q[0], g = q[1], bl = q[2];
			s.y += .299 * r + .587 * g + .114 * bl; s.u += 128 - .169 * r - .331 * g + .5 * bl; s.v += 128 + .5 * r - .419 * g - .081 * bl; }
		else { s.y += p[j * st + i]; const uint8_t *q = p + st * h + (j / 2) * st + (i & ~1); s.u += q[0]; s.v += q[1]; } }
	s.y /= n; s.u /= n; s.v /= n; return s; }
static void af(Request *r) { const char *l = getenv("LENTILLE"), *f = getenv("FENETRE"); auto &c = r->controls();
	if (l) { c.set(controls::AfMode, controls::AfModeManual); c.set(controls::LensPosition, (float)atof(l)); } else if (f) { int x, y; sscanf(f, "%d,%d", &x, &y); Rectangle w(x - 900, y - 900, 1800, 1800); c.set(controls::AfMetering, controls::AfMeteringWindows); c.set(controls::AfWindows, Span<const Rectangle>(&w, 1)); } }
static bool zoom; static int N, sombres, attente; static bool sombre; static float base, precs = -1; constexpr int S = 3;
static void fini(Request *r) {
	if (r->status() == Request::RequestCancelled) return;
	for (auto &[s, b] : r->buffers()) { const uint8_t *p = maps[b]; const int w = sc->size.width, h = sc->size.height, st = sc->stride;
		float m = rgb ? Fusion::meanLuma(p + 1, st, (w - 1) * 4, h, 32) : Fusion::meanLuma(p, st, w, h, 32);
		if (still) { if (!stable && seen > 3 && std::abs(m - prec) <= .5f + .02f * m) stable = true; if (seen > 14) stable = true; }
		if (sombre) { attente++; if (attente <= 18) printf("sombre %d: %.1f (base %.1f)\n", attente, m, base);
			if (sombres || (m < .85f * base && precs >= 0 && std::abs(m - precs) <= .5f + .03f * m)) { raf.push_back(Fusion::fromNV12(p, st, p + (size_t)st * h, st, w, h)); sombres++; } precs = m; }
		prec = m;
		if (still && stable && !sombre && (int)raf.size() < N) { auto t = std::chrono::steady_clock::now();
			raf.push_back(rgb ? Fusion::fromRGB32(p, st, w, h, 0, 2) : Fusion::fromNV12(p, st, p + (size_t)st * h, st, w, h));
			tcopie += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); if (raf.size() == 1) printf("depart image %d moyenne %.1f\n", seen, m); } }
	if (still && !sombre && (int)raf.size() == N && !rgb && cam->controls().count(&controls::ExposureValue)) { sombre = true; base = prec; const auto &f = raf.back(); printf("part brulee %.2f %%\n", 100 * Fusion::clippedShare(f.y.data(), f.width, f.width, f.height, 16)); }
	r->reuse(Request::ReuseBuffers); af(r);
	if (sombre) { r->controls().set(controls::AeEnable, false); r->controls().set(controls::ExposureValue, -3.0f); }
	bool go; { std::lock_guard l(mu); ++seen; go = still ? (int)raf.size() < N || (sombre && sombres < S && attente < 18) : seen < want; if (!go) { fin = true; cv.notify_all(); } }
	if (go) cam->queueRequest(r); }
static int passe(const char *nom, bool st_, int n) {
	still = st_; fin = false;
	phase = nom; auto cfg = cam->generateConfiguration({ still ? StreamRole::StillCapture : StreamRole::Viewfinder }); sc = &cfg->at(0);
	if (!still && sc->size.width > 2048) { Size d = sc->size, best; for (const Size &z : sc->formats().sizes(sc->pixelFormat)) { double a = double(z.width) * d.height, b = double(z.height) * d.width;
			if (z.width > 2048 || z.width % 64 || std::abs(a - b) > .02 * a) continue; if (uint64_t(z.width) * z.height > uint64_t(best.width) * best.height) best = z; } if (!best.isNull()) sc->size = best; }
	if (zoom) { Size p = st_ ? Size(4096, 3072) : Size(1600, 1200); sc->size = p; SensorConfiguration z; z.bitDepth = 10; z.analogCrop = Rectangle(4096, 3072, 8192, 6144); z.binning = { 2, 2 }; z.outputSize = Size(4096, 3072); cfg->sensorConfig = z; }
	cfg->validate(); if (cam->configure(cfg.get())) return 1; rgb = sc->pixelFormat.toString() != "NV12";
	printf("-- %s %s\n", nom, sc->toString().c_str());
	FrameBufferAllocator al(cam); Stream *st = sc->stream(); if (al.allocate(st) < 0) return 1; std::vector<std::unique_ptr<Request>> rq; maps.clear(); std::vector<std::pair<void *, size_t>> mm;
	for (auto &b : al.buffers(st)) { size_t len = 0; for (auto &pl : b->planes()) len = std::max<size_t>(len, pl.offset + pl.length);
		void *p = mmap(nullptr, len, PROT_READ, MAP_SHARED, b->planes()[0].fd.get(), 0); maps[b.get()] = (uint8_t *)p; mm.push_back({ p, len }); auto r = cam->createRequest(); r->addBuffer(st, b.get()); af(r.get()); rq.push_back(std::move(r)); }
	seen = 0; want = n; cam->start(); for (auto &r : rq) cam->queueRequest(r.get());
	{ std::unique_lock l(mu); cv.wait_for(l, std::chrono::seconds(20), [] { return fin; }); }
	cam->stop(); for (auto &[p, l] : mm) munmap(p, l); return 0; }
static void ecrire(const char *f, const std::vector<uint8_t> &o) { FILE *p = fopen(f, "wb"); fwrite(o.data(), 1, o.size(), p); fclose(p); }
int main(int c, char **v) {
	setvbuf(stdout, nullptr, _IOLBF, 0); N = atoi(v[3]); zoom = c > 4; CameraManager cm; cm.start(); cam = cm.get(v[1]); if (!cam || cam->acquire()) return 1; cam->requestCompleted.connect(fini);
	passe("apercu", false, 90); auto t = std::chrono::steady_clock::now(); passe("photo", true, 0);
	printf("photo %.0f ms, %zu images, copie %.0f ms/image\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(), raf.size(), tcopie / std::max<size_t>(raf.size(), 1));
	cam->release(); cam.reset(); cm.stop(); if (raf.empty()) return 1;
	const int w = raf[0].width, h = raf[0].height; std::vector<uint8_t> o((size_t)w * h * 4); std::string n = v[2];
	Fusion::Options op; op.tone = false; op.sharpen = 0; std::vector<Fusion::Frame> une{ raf[0] }; Fusion::merge(une, o.data(), w * 4, op); ecrire((n + "-1.raw").c_str(), o);
	std::vector<Fusion::Frame> claires(raf.begin(), raf.begin() + N); Fusion::merge(claires, o.data(), w * 4); ecrire((n + "-s.raw").c_str(), o);
	Fusion::Options hdr; hdr.darkFrames = sombres; auto s = Fusion::merge(raf, o.data(), w * 4, hdr); printf("sombres %d blanc %.2f recupere %.2f %%\n", sombres, s.white, 100 * s.recovered); ecrire((n + "-n.raw").c_str(), o); printf("TAILLE %dx%d\n", w, h);
	printf("fusion: %d images ref %d moyenne %.1f bruit %.2f utilisees %.1f ombres x%.2f ; %d + %d + %d ms\n", s.frames, s.reference, s.mean, s.noise, s.used, s.lift, s.msAlign, s.msMerge, s.msTone); }
