// aperçu -> photo -> aperçu, comme plasma-camera ; affiche par image la moyenne Y/U/V, l'exposition et le gain
#include <libcamera/libcamera.h>
#include <sys/mman.h>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <vector>
using namespace libcamera;
static std::shared_ptr<Camera> cam; static std::mutex mu; static std::condition_variable cv;
static int seen, want; static const char *phase; static StreamConfiguration *sc;
static std::map<const FrameBuffer *, uint8_t *> maps; static bool rgb; static int skip = 1;
struct S { double y = 0, u = 0, v = 0; };
static S mes(const FrameBuffer *b) {
	const uint8_t *p = maps[b]; S s; long n = 0; const int w = sc->size.width, h = sc->size.height, st = sc->stride;
	for (int j = h / 8; j < h * 7 / 8; j += 16) for (int i = w / 8 & ~1; i < w * 7 / 8; i += 16, n++) {
		if (rgb) { const uint8_t *q = p + j * st + 4 * i; double r = q[0], g = q[1], bl = q[2];
			s.y += .299 * r + .587 * g + .114 * bl; s.u += 128 - .169 * r - .331 * g + .5 * bl; s.v += 128 + .5 * r - .419 * g - .081 * bl; }
		else { s.y += p[j * st + i]; const uint8_t *q = p + st * h + (j / 2) * st + (i & ~1); s.u += q[0]; s.v += q[1]; } }
	s.y /= n; s.u /= n; s.v /= n; return s; }
static float evs[] = { 0, -3, -6, -6 };
static void fini(Request *r) {
	if (r->status() == Request::RequestCancelled) return;
	for (auto &[st_, b] : r->buffers()) { if (seen % 12 != 11) continue; const uint8_t *p = maps[b]; const int w = sc->size.width, h = sc->size.height, st = sc->stride;
		long H[256] = {}, n = 0; double u[3] = {}, v[3] = {}; long c[3] = {};
		for (int j = 8; j < h - 8; j += 8) for (int i = 8; i < w - 8; i += 8, n++) { int y = p[j * st + i]; H[y]++; const uint8_t *q = p + (size_t)st * h + (j / 2) * st + i; int k = y < 40 ? 0 : y < 80 ? 1 : 2; u[k] += q[0]; v[k] += q[1]; c[k]++; }
		printf("%s EV %4.0f  Y", sc->size.toString().c_str(), evs[seen / 12]); long t = 0; int k = 0; double pc[] = { .001, .01, .1, .5, .9, .99 };
		for (int y = 0; y < 256 && k < 6; y++) { t += H[y]; while (k < 6 && t >= pc[k] * n) { printf(" p%g=%d", 100 * pc[k], y); k++; } }
		for (int k = 0; k < 3; k++) if (c[k]) printf(" | UV %.0f %.0f (%ld)", u[k] / c[k], v[k] / c[k], c[k]); printf("\n"); }
	r->reuse(Request::ReuseBuffers);
	bool go; int s_; { std::lock_guard l(mu); s_ = ++seen; go = seen < want; if (!go) cv.notify_all(); }
	if (go) { float e = evs[std::min(s_ / 12, 3)]; if (e < 0) { r->controls().set(controls::AeEnable, false); r->controls().set(controls::ExposureValue, e); } cam->queueRequest(r); } }
static int passe(const char *nom, bool still, int n) {
	phase = nom; auto cfg = cam->generateConfiguration({ still ? StreamRole::StillCapture : StreamRole::Viewfinder }); sc = &cfg->at(0);
	if (!still && sc->size.width > 2048) { Size d = sc->size, best; for (const Size &z : sc->formats().sizes(sc->pixelFormat)) { double a = double(z.width) * d.height, b = double(z.height) * d.width;
			if (z.width > 2048 || z.width % 64 || std::abs(a - b) > .02 * a) continue; if (uint64_t(z.width) * z.height > uint64_t(best.width) * best.height) best = z; } if (!best.isNull()) sc->size = best; }
	cfg->validate(); if (cam->configure(cfg.get())) return 1; rgb = sc->pixelFormat.toString() != "NV12";
	printf("-- %s %s\n", nom, sc->toString().c_str());
	FrameBufferAllocator al(cam); Stream *st = sc->stream(); if (al.allocate(st) < 0) return 1; std::vector<std::unique_ptr<Request>> rq; maps.clear(); std::vector<std::pair<void *, size_t>> mm;
	for (auto &b : al.buffers(st)) { size_t len = 0; for (auto &pl : b->planes()) len = std::max<size_t>(len, pl.offset + pl.length);
		void *p = mmap(nullptr, len, PROT_READ, MAP_SHARED, b->planes()[0].fd.get(), 0); maps[b.get()] = (uint8_t *)p; mm.push_back({ p, len }); auto r = cam->createRequest(); r->addBuffer(st, b.get()); rq.push_back(std::move(r)); }
	seen = 0; want = n; cam->start(); for (auto &r : rq) cam->queueRequest(r.get());
	{ std::unique_lock l(mu); cv.wait_for(l, std::chrono::seconds(20), [] { return seen >= want; }); }
	cam->stop(); for (auto &[p, l] : mm) munmap(p, l); return 0; }
int main(int, char **v) { setvbuf(stdout, nullptr, _IOLBF, 0); CameraManager cm; cm.start(); cam = cm.get(v[1]); if (!cam || cam->acquire()) return 1; cam->requestCompleted.connect(fini); passe("apercu", false, 48); passe("photo", true, 48); cam->release(); cam.reset(); cm.stop(); }
