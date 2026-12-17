# Vendored Zstandard (zstd) v1.5.7

This directory contains a vendored, pinned subset of Zstandard v1.5.7
(upstream: https://github.com/facebook/zstd, tag `v1.5.7`) compiled directly
into QArchiver as a static library.

Included: `lib/common`, `lib/compress`, `lib/decompress`, `lib/zstd.h`,
`lib/zstd_errors.h`, `LICENSE` (BSD-3-Clause) and `COPYING` (GPLv2, used as
the alternative license). The CLI, tests, dictionaries and assembly routines
are intentionally not vendored; `ZSTD_DISABLE_ASM` is defined at build time
so the library builds portably on all supported toolchains.

To update, replace the files above from the same paths in the new upstream
release and update the version above and the attribution in README.md /
packaging metadata.
