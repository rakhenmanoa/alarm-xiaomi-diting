/* Remplace deux fonctions de libcutils pour batterysecret : une propriété Android (le vrai nom du
   téléphone) et le journal. Chargée par LD_PRELOAD ; aucun code de Xiaomi. */
typedef __builtin_va_list va_list; typedef unsigned long size_t;
size_t strlen(const char *); int strcmp(const char *, const char *); char *strcpy(char *, const char *);
long write(int, const void *, size_t); int vsnprintf(char *, size_t, const char *, va_list);
int property_get(const char *k, char *v, const char *d)
{
	const char *r = !strcmp(k, "ro.product.device") ? "diting" : d ? d : "";
	strcpy(v, r); return strlen(v);
}
void klog_write(int l, const char *f, ...)
{
	char b[512]; va_list a; int n;
	__builtin_va_start(a, f); n = vsnprintf(b, sizeof b, f, a); __builtin_va_end(a);
	if (n > 511) n = 511;
	write(2, b, n);
}
