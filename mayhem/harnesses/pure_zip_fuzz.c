// libFuzzer harness for the vendored `pure` zip validator (src/PureLib/pure/pure.h).
// winget calls pure_zip() from AppInstaller::Archive::ScanZipFile (src/AppInstallerCommonCore/Archive.cpp)
// on every downloaded zip installer before extracting it, with flags 0 — mirrored here.
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "pure.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  // Exact-size heap copy so ASan sees any read past the end of the archive buffer.
  uint8_t *buf = malloc(size ? size : 1);
  if (!buf) return 0;
  if (size) memcpy(buf, data, size);
  pure_zip(buf, (uint64_t)size, 0);
  free(buf);
  return 0;
}
