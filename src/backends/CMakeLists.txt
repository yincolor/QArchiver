# Vendored Zstandard v1.5.7, compiled statically into QArchiver.
# 以静态库方式集成的 Zstandard v1.5.7 内置源码。
set(QARCHIVER_ZSTD_DIR "${PROJECT_SOURCE_DIR}/third_party/zstd")
add_library(qarchiver_zstd STATIC
    ${QARCHIVER_ZSTD_DIR}/lib/common/debug.c
    ${QARCHIVER_ZSTD_DIR}/lib/common/entropy_common.c
    ${QARCHIVER_ZSTD_DIR}/lib/common/error_private.c
    ${QARCHIVER_ZSTD_DIR}/lib/common/fse_decompress.c
    ${QARCHIVER_ZSTD_DIR}/lib/common/pool.c
    ${QARCHIVER_ZSTD_DIR}/lib/common/threading.c
    ${QARCHIVER_ZSTD_DIR}/lib/common/xxhash.c
    ${QARCHIVER_ZSTD_DIR}/lib/common/zstd_common.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/fse_compress.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/hist.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/huf_compress.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/zstd_compress.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/zstd_compress_literals.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/zstd_compress_sequences.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/zstd_compress_superblock.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/zstd_double_fast.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/zstd_fast.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/zstd_lazy.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/zstd_ldm.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/zstdmt_compress.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/zstd_opt.c
    ${QARCHIVER_ZSTD_DIR}/lib/compress/zstd_preSplit.c
    ${QARCHIVER_ZSTD_DIR}/lib/decompress/huf_decompress.c
    ${QARCHIVER_ZSTD_DIR}/lib/decompress/zstd_ddict.c
    ${QARCHIVER_ZSTD_DIR}/lib/decompress/zstd_decompress.c
    ${QARCHIVER_ZSTD_DIR}/lib/decompress/zstd_decompress_block.c
)
target_include_directories(qarchiver_zstd PUBLIC
    ${QARCHIVER_ZSTD_DIR}/lib
)
target_compile_definitions(qarchiver_zstd PRIVATE ZSTD_DISABLE_ASM)
set_target_properties(qarchiver_zstd PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)
if(MSVC)
    target_compile_options(qarchiver_zstd PRIVATE /w)
else()
    target_compile_options(qarchiver_zstd PRIVATE -w)
endif()

# Backend layer: archive backends used by the application and the CLI fallback.
# 后端层：应用与命令行回退共用的压缩包后端。
add_library(qarchiver_backends STATIC
    ArchiveBackend.h
    ExtractionUtils.cpp
    ExtractionUtils.h

    tar/TarBackend.cpp
    tar/TarBackend.h

    sevenzip/SevenZipBackend.cpp
    sevenzip/SevenZipBackend.h
    sevenzip/SevenZipListParser.cpp
    sevenzip/SevenZipListParser.h
    sevenzip/SevenZipUtils.cpp
    sevenzip/SevenZipUtils.h
    sevenzip/ZipBackend.h

    rar/RarBackend.cpp
    rar/RarBackend.h

    package/PackageBackend.cpp
    package/PackageBackend.h

    iso/IsoBackend.cpp
    iso/IsoBackend.h

    stream/StreamBackend.cpp
    stream/StreamBackend.h

    zstd/ZstdCodec.cpp
    zstd/ZstdCodec.h
)

target_include_directories(qarchiver_backends PUBLIC
    ${PROJECT_SOURCE_DIR}/src
)

target_link_libraries(qarchiver_backends PUBLIC
    qarchiver_utils
    Qt6::Core
)
target_link_libraries(qarchiver_backends PRIVATE qarchiver_zstd)

set_target_properties(qarchiver_backends PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)

# Add the in-process libarchive backend only when the library was found.
# 仅当找到 libarchive 时才加入进程内后端。
if(QARCHIVER_HAS_LIBARCHIVE)
    target_sources(qarchiver_backends PRIVATE
        libarchive/LibArchiveBackend.cpp
        libarchive/LibArchiveBackend.h
    )
    target_link_libraries(qarchiver_backends PRIVATE
        ${QARCHIVER_LIBARCHIVE_TARGET}
    )
    # Public: every consumer (core, ui, tests) compiles the same dispatch code.
    # 公开：所有使用方（core、ui、测试）编译同一份后端调度代码。
    target_compile_definitions(qarchiver_backends PUBLIC
        QARCHIVER_HAS_LIBARCHIVE
    )
endif()

qarchiver_set_warnings(qarchiver_backends)
