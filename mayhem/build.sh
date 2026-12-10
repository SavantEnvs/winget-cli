#!/usr/bin/env bash
# mayhem/build.sh — build winget-cli's Linux-buildable fuzz targets.
#
# winget-cli itself is MSBuild/vcpkg/WIL/C++-WinRT only (no Linux build). The parsers fuzzed here are
# compiled directly from the upstream tree, in place, with the image's clang:
#   pure_zip — the vendored `pure` zip validator (src/PureLib/pure/pure.h, header-only C, needs zlib),
#              which winget runs on every downloaded zip installer (Archive.cpp ScanZipFile).
#   yaml_load — AppInstaller::YAML::Load, winget's libyaml wrapper for manifests (Yaml.cpp, YamlWrapper.cpp).
#   msiexec_args — AppInstaller::Msi::ParseMSIArguments, manifest msiexec switch parsing (MsiExecArguments.cpp).
#   versions — AppInstaller::Utility version parsing/ordering (src/AppInstallerSharedLib/Versions.cpp).
# Outputs: $SRC/mayhem/out/<target> (libFuzzer), <target>-standalone, pure_selftest, versions_selftest, yaml_selftest, msi_selftest.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
OUT="$SRC/mayhem/out"   # gitignored by mayhem/.gitignore; recreated on every run
OBJ="$OUT/obj"
mkdir -p "$OUT" "$OBJ"

PURE_INC="-I$SRC/src/PureLib/pure"
# Versions.cpp is compiled IN PLACE with its real pch.h; mayhem/shim supplies empty Windows SDK / WIL /
# C++-WinRT headers and the few Win32/WIL definitions it needs (no upstream file is copied or edited).
WINGET_CXXFLAGS="-std=c++17 -DWINGET_DISABLE_FOR_FUZZING -I$SRC/src/AppInstallerSharedLib -I$SRC/src/AppInstallerSharedLib/Public -I$SRC/mayhem/shim -I/usr/include/jsoncpp"
SHARED="$SRC/src/AppInstallerSharedLib"

# SanCov edge instrumentation for every fuzzed object (the libFuzzer link alone instruments nothing).
# Sanitized but uncovered copies go into the -standalone reproducers, which link no libFuzzer runtime.
FUZZ_CFLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
STANDALONE_CFLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS"

# obj <compiler> <source> <name> <extra flags...>: builds $OBJ/fuzz/<name>.o and $OBJ/sa/<name>.o
obj() {
  local cc="$1" src="$2" name="$3"; shift 3
  mkdir -p "$OBJ/fuzz" "$OBJ/sa"
  $cc $FUZZ_CFLAGS "$@" -c "$src" -o "$OBJ/fuzz/$name.o"
  $cc $STANDALONE_CFLAGS "$@" -c "$src" -o "$OBJ/sa/$name.o"
}

# Shared objects: leak detection off (SPEC §6.2 item 15) and the run-once standalone driver.
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OBJ/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OBJ/standalone_main.o"

# link <target> <libs> <objnames...>
link() {
  local target="$1" libs="$2"; shift 2
  local f=() a=()
  for n in "$@"; do f+=("$OBJ/fuzz/$n.o"); a+=("$OBJ/sa/$n.o"); done
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "${f[@]}" "$OBJ/lsan_off.o" $libs -o "$OUT/$target"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OBJ/standalone_main.o" "${a[@]}" "$OBJ/lsan_off.o" $libs -o "$OUT/$target-standalone"
}

# --- pure_zip: pure.h is header-only, so the harness TU compiles the whole validator with the fuzz
#     flags (the fuzzed code is instrumented). zlib is the system library (uninstrumented dependency).
#     UBSan shift-base is relaxed for this TU only: pure_u32() (pure_routines.h:116) computes
#     `d << 24` on a byte promoted to int, which is signed-overflow UB for any byte >= 0x80 — i.e. on
#     nearly every real zip (CRCs, sizes), so it would mask everything else. ASan and the rest of UBSan
#     stay on and halting.
obj "$CC" "$SRC/mayhem/harnesses/pure_zip_fuzz.c" pure_zip_fuzz $PURE_INC -fno-sanitize=shift-base
link pure_zip "-lz" pure_zip_fuzz

# --- versions: upstream Versions.cpp (Version / UInt64Version / SemanticVersion / VersionRange) plus
#     mayhem/shim/strings_shim.cpp (string helpers copied from AppInstallerStrings.cpp, ICU fold case).
obj "$CXX" "$SHARED/Versions.cpp" Versions $WINGET_CXXFLAGS
obj "$CXX" "$SRC/mayhem/shim/strings_shim.cpp" strings_shim $WINGET_CXXFLAGS
obj "$CXX" "$SRC/mayhem/harnesses/versions_fuzz.cpp" versions_fuzz $WINGET_CXXFLAGS
link versions "-licuuc" versions_fuzz Versions strings_shim

# --- yaml_load: upstream Yaml.cpp + YamlWrapper.cpp (libyaml wrapper: BOM/encoding detection, alias and
#     nesting limits, Node tree) against Debian's libyaml. mayhem/shim/yaml_support.cpp emulates the Win32
#     text APIs they call and stubs logging (see its header).
obj "$CXX" "$SHARED/Yaml.cpp" Yaml $WINGET_CXXFLAGS
obj "$CXX" "$SHARED/YamlWrapper.cpp" YamlWrapper $WINGET_CXXFLAGS
obj "$CXX" "$SRC/mayhem/shim/yaml_support.cpp" yaml_support $WINGET_CXXFLAGS
obj "$CXX" "$SRC/mayhem/harnesses/yaml_load_fuzz.cpp" yaml_load_fuzz $WINGET_CXXFLAGS
link yaml_load "-lyaml -licuuc" yaml_load_fuzz Yaml YamlWrapper yaml_support strings_shim

# --- msiexec_args: AppInstaller::Msi::ParseMSIArguments (src/AppInstallerCommonCore/MsiExecArguments.cpp),
#     which parses the InstallerSwitches a manifest supplies for MSI installers. Compiled in place with
#     the CommonCore pch.h; mayhem/shim/msi.h carries the Windows SDK enum values it needs.
CORE_CXXFLAGS="-std=c++17 -DWINGET_DISABLE_FOR_FUZZING -I$SRC/src/AppInstallerCommonCore -I$SRC/src/AppInstallerCommonCore/Public $(echo "$WINGET_CXXFLAGS" | sed 's/^-std=c++17 -DWINGET_DISABLE_FOR_FUZZING //')"
obj "$CXX" "$SRC/src/AppInstallerCommonCore/MsiExecArguments.cpp" MsiExecArguments $CORE_CXXFLAGS
obj "$CXX" "$SRC/mayhem/shim/win32_support.cpp" win32_support $CORE_CXXFLAGS
obj "$CXX" "$SRC/mayhem/shim/commoncore_support.cpp" commoncore_support $CORE_CXXFLAGS
obj "$CXX" "$SRC/mayhem/harnesses/msiexec_args_fuzz.cpp" msiexec_args_fuzz $CORE_CXXFLAGS
link msiexec_args "-licuuc" msiexec_args_fuzz MsiExecArguments win32_support commoncore_support strings_shim yaml_support

# --- Functional oracles (NORMAL flags, no sanitizers): known-answer tests ported from upstream's
#     src/AppInstallerCLITests/Archive.cpp and Versions.cpp.
$CC -O1 $COVERAGE_FLAGS $PURE_INC "$SRC/mayhem/pure_selftest.c" -lz -o "$OUT/pure_selftest"
$CXX -O1 $COVERAGE_FLAGS $WINGET_CXXFLAGS "$SHARED/Versions.cpp" "$SRC/mayhem/shim/strings_shim.cpp" \
    "$SRC/mayhem/versions_selftest.cpp" -licuuc -o "$OUT/versions_selftest"
$CXX -O1 $COVERAGE_FLAGS $WINGET_CXXFLAGS "$SHARED/Yaml.cpp" "$SHARED/YamlWrapper.cpp" \
    "$SRC/mayhem/shim/yaml_support.cpp" "$SRC/mayhem/shim/strings_shim.cpp" \
    "$SRC/mayhem/yaml_selftest.cpp" -lyaml -licuuc -o "$OUT/yaml_selftest"
$CXX -O1 $COVERAGE_FLAGS $CORE_CXXFLAGS "$SRC/src/AppInstallerCommonCore/MsiExecArguments.cpp" \
    "$SRC/mayhem/shim/win32_support.cpp" "$SRC/mayhem/shim/commoncore_support.cpp" "$SRC/mayhem/shim/strings_shim.cpp" \
    "$SRC/mayhem/shim/yaml_support.cpp" "$SRC/mayhem/msi_selftest.cpp" -licuuc -o "$OUT/msi_selftest"

echo "build.sh: built $(ls "$OUT" | grep -v '^obj$' | tr '\n' ' ')"
