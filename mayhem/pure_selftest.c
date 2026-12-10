// Known-answer tests for pure_zip(), ported from upstream's Catch2 cases in
// src/AppInstallerCLITests/Archive.cpp (Scan_ZipArchive, Scan_ZipArchive_Symlink,
// Scan_ZipArchive_SymlinkDataPastEnd) plus a few extra known verdicts.
// Prints one "PASS <name>" / "FAIL <name> ..." line per case; mayhem/test.sh counts them.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pure.h"

static uint8_t zip[4096];
static size_t n;
static void u16(uint16_t v) { zip[n++] = (uint8_t)v; zip[n++] = (uint8_t)(v >> 8); }
static void u32(uint32_t v) { u16((uint16_t)v); u16((uint16_t)(v >> 16)); }
static void str(const char *s) { size_t l = strlen(s); memcpy(zip + n, s, l); n += l; }

static const char *kName = "link", *kTarget = "target.txt";

static void entry_fields(uint32_t data_size) {
  u16(20); u16(0); u16(0); u16(0); u16(0x5C21);
  u32(0x00A4BA49);
  u32(data_size); u32(data_size);
  u16((uint16_t)strlen(kName)); u16(0);
}

static void symlink_zip(uint32_t data_size) {
  n = 0;
  u32(0x04034B50); entry_fields(data_size); str(kName); str(kTarget);
  uint32_t cdo = (uint32_t)n;
  u32(0x02014B50); u16(0x0314); entry_fields(data_size);
  u16(0); u16(0); u16(0); u32(0xA1FF0000); u32(0); str(kName);
  uint32_t cds = (uint32_t)n - cdo;
  u32(0x06054B50); u16(0); u16(0); u16(1); u16(1); u32(cds); u32(cdo); u16(0);
}

static int failed, passed;
static void expect(const char *name, const uint8_t *buf, size_t size, const char *want) {
  uint8_t *copy = malloc(size ? size : 1);
  if (size) memcpy(copy, buf, size);
  const char *got = pure_error_code(pure_zip(copy, size, 0));
  free(copy);
  if (got && strcmp(got, want) == 0) { printf("PASS %s\n", name); passed++; }
  else { printf("FAIL %s: want %s got %s\n", name, want, got ? got : "(null)"); failed++; }
}

static size_t slurp(const char *path, uint8_t *out, size_t cap) {
  FILE *f = fopen(path, "rb");
  if (!f) { printf("FAIL open %s\n", path); failed++; return 0; }
  size_t r = fread(out, 1, cap, f);
  fclose(f);
  return r;
}

int main(int argc, char **argv) {
  static uint8_t file[65536];
  size_t sz;
  // argv[1]: upstream TestZip.zip, argv[2]: a deflated two-file zip, argv[3]: stored zip with a dir entry
  if (argc < 4) { fprintf(stderr, "usage: %s TestZip.zip deflated.zip stored2.zip\n", argv[0]); return 2; }

  sz = slurp(argv[1], file, sizeof file);
  expect("Scan_ZipArchive", file, sz, "PURE_E_OK");
  expect("Scan_ZipArchive_Truncated", file, sz - 1, "PURE_E_ZIP_EOCDR_NOT_FOUND");

  sz = slurp(argv[2], file, sizeof file);
  expect("Scan_Deflated", file, sz, "PURE_E_OK");
  sz = slurp(argv[3], file, sizeof file);
  expect("Scan_StoredWithDirectory", file, sz, "PURE_E_OK");

  symlink_zip((uint32_t)strlen(kTarget));
  expect("Scan_ZipArchive_Symlink", zip, n, "PURE_E_OK");
  size_t over = n - 30 - strlen(kName) + 1;
  symlink_zip((uint32_t)over);
  expect("Scan_ZipArchive_SymlinkDataPastEnd", zip, n, "PURE_E_ZIP_LFH_DATA_OVERFLOW");

  expect("Scan_Empty", (const uint8_t *)"", 0, "PURE_E_ZIP_TOO_SMALL");

  printf("pure_selftest: %d passed, %d failed\n", passed, failed);
  return failed ? 1 : 0;
}
