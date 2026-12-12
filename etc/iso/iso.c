// iso [linux initrd output.iso [loader-dir]]
// One ISO 9660 directory. One BIOS El Torito boot entry. No host tools.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { sector = 2048, pvd = 16, little = 19, big, root, catalog, loader };
typedef unsigned char byte;
static byte image[loader][sector], boot[65536], buf[65536];
static const char cfg[] =
  "serial 0 115200\ndefault ix\nlabel ix\n"
  " linux /linux.bin\n initrd /initrd.zst\n"
  " append console=ttyS0 quiet mac80211_hwsim.radios=0\n";
static const char *partial;
static FILE *out;

static void cleanup(void) { if (partial) remove(partial); }
static void fail(const char *s) { fprintf(stderr, "iso: %s\n", s); exit(1); }
static void writeout(const void *p, size_t n)
{
  if (fwrite(p, 1, n, out) != n) fail("write failed");
}

// Volume and directory fields are written in both byte orders.
static void le(byte *p, uint32_t v) {
  p[0] = v; p[1] = v>>8; p[2] = v>>16; p[3] = v>>24;
}
static void be(byte *p, uint32_t v) {
  p[0] = v>>24; p[1] = v>>16; p[2] = v>>8; p[3] = v;
}
static void both(byte *p, uint32_t v) { le(p, v); be(p+4, v); }
static void pair(byte *p, unsigned v) {
  p[0] = p[3] = v; p[1] = p[2] = v>>8;
}
static unsigned blocks(unsigned n) { return (n+sector-1)/sector; }

// A single fixed recording date makes equal inputs produce equal CDs.
static byte *record(byte *p, const char *name, unsigned lba, unsigned n)
{
  unsigned len = lba == root ? 1 : strlen(name);
  p[0] = 33 + (len | 1);
  both(p+2, lba); both(p+10, n);
  p[18] = 100; p[19] = p[20] = 1;  // 2000-01-01 UTC
  if (lba == root) p[25] = 2;
  pair(p+28, 1);
  p[32] = len; memcpy(p+33, name, len);
  return p+p[0];
}

static FILE *input(const char *dir, const char *name, unsigned *n)
{
  char path[4096];
  if (snprintf(path, sizeof path, "%s%s%s", dir, *dir ? "/" : "", name)
      >= (int)sizeof path) fail("path too long");
  FILE *f = fopen(path, "rb");
  if (!f || fseek(f, 0, SEEK_END)) fail(path);
  long size = ftell(f);
  if (size <= 0 || size > 0x7fffffff) fail("invalid input size");
  *n = size;
  rewind(f);
  return f;
}

static void append(FILE *f, unsigned n)
{
  unsigned pad = blocks(n)*sector-n;
  while (n) {
    unsigned count = n < sizeof buf ? n : sizeof buf;
    if (fread(buf, 1, count, f) != count) fail("short read");
    writeout(buf, count);
    n -= count;
  }
  writeout(image[0], pad);
  fclose(f);
}

int main(int argc, char **argv)
{
  if (argc != 1 && argc != 4 && argc != 5)
    fail("usage: iso [linux initrd output.iso [loader-dir]]");
  const char *dir = argc == 5 ? argv[4] : "/usr/lib/iso";
  const char *dest = argc == 1 ? "ix.iso" : argv[3];
  unsigned nb, nd, nk, nr;
  FILE *b = input(dir, "isolinux.bin", &nb);
  FILE *d = input(dir, "ldlinux.c32", &nd);
  FILE *k = input("", argc == 1 ? "/boot/linux" : argv[1], &nk);
  FILE *r = input("", argc == 1 ? "/boot/initrd" : argv[2], &nr);
  unsigned config = loader+blocks(nb), ld = config+1;
  unsigned kernel = ld+blocks(nd), ram = kernel+blocks(nk);
  unsigned total = ram+blocks(nr);

  // Sectors 16 through 18 hold the primary, boot and end descriptors.
  byte *p = image[pvd];
  for (int i=pvd; i<pvd+3; i++) memcpy(image[i]+1, "CD001\1", 6);
  p[0] = 1;
  memset(p+8, ' ', 64); memcpy(p+8, "LINUX", 5); memcpy(p+40, "IX", 2);
  both(p+80, total); pair(p+120, 1); pair(p+124, 1); pair(p+128, sector);
  both(p+132, 10); le(p+140, little); be(p+148, big);
  record(p+156, "", root, sector);
  memset(p+190, ' ', 623);
  for (int i=813; i<881; i+=17) memset(p+i, '0', 16);
  p[881] = 1;
  memcpy(image[17]+7, "EL TORITO SPECIFICATION", 23);
  le(image[17]+71, catalog); image[18][0] = 255;

  // Two path tables, followed by the sole directory in name order.
  image[little][0] = image[big][0] = 1;
  le(image[little]+2, root); be(image[big]+2, root);
  image[little][6] = image[big][7] = 1;
  p = record(image[root], "", root, sector);
  p = record(p, "\1", root, sector);
  p = record(p, "BOOT.CAT;1", catalog, sector);
  p = record(p, "INITRD.ZST;1", ram, nr);
  p = record(p, "ISOLINUX.BIN;1", loader, nb);
  p = record(p, "ISOLINUX.CFG;1", config, sizeof cfg-1);
  p = record(p, "LDLINUX.C32;1", ld, nd);
  record(p, "LINUX.BIN;1", kernel, nk);

  // Validation entry (16-bit sum zero) and initial entry, no emulation.
  p = image[catalog];
  p[0] = 1; p[28] = 0xaa; p[29] = 0x55; p[30] = 0x55; p[31] = 0xaa;
  p[32] = 0x88; p[38] = 4; le(p+40, loader);

  // ISOLINUX asks for its LBA, size and a checksum of bytes 64 onward.
  if (nb < 64 || nb > sizeof boot || fread(boot, 1, nb, b) != nb)
    fail("invalid isolinux.bin");
  fclose(b);
  uint32_t sum = 0;
  for (unsigned i=64; i<nb; i++) sum += (uint32_t)boot[i] << (8*(i%4));
  memset(boot+8, 0, 56);
  le(boot+8, pvd); le(boot+12, loader); le(boot+16, nb); le(boot+20, sum);

  atexit(cleanup);
  out = fopen(dest, "wbx");
  if (!out) fail("cannot create output (already exists?)");
  partial = dest;
  writeout(image, sizeof image);
  writeout(boot, blocks(nb)*sector);
  writeout(cfg, sizeof cfg-1);
  writeout(image[0], sector-(sizeof cfg-1));
  append(d, nd); append(k, nk); append(r, nr);
  if (fclose(out)) fail("write failed");
  partial = NULL;
  printf("%s  %u KiB\n", dest, total*2);
  return 0;
}
