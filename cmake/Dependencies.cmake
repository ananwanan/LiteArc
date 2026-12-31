include_guard(GLOBAL)

function(ananarchiver_find_bundled_library output)
    find_library(${output} NAMES ${ARGN}
        PATHS "${ANANARCHIVER_DEPENDENCY_PREFIX}/lib"
        NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH REQUIRED)
    set(${output} "${${output}}" PARENT_SCOPE)
endfunction()

if(ANANARCHIVER_USE_SYSTEM_LIBARCHIVE)
    find_package(LibArchive REQUIRED)
    add_library(AnAnArchiver::Archive ALIAS LibArchive::LibArchive)
else()
    if(NOT EXISTS "${ANANARCHIVER_DEPENDENCY_PREFIX}/include/archive.h")
        message(FATAL_ERROR "Bundled dependencies are missing. Configure with ANANARCHIVER_SUPERBUILD=ON first.")
    endif()
    ananarchiver_find_bundled_library(archive_library archive archive_static)
    ananarchiver_find_bundled_library(zlib_library zlibstatic z)
    ananarchiver_find_bundled_library(bzip2_library bz2)
    ananarchiver_find_bundled_library(lzma_library lzma liblzma)
    ananarchiver_find_bundled_library(zstd_library zstd libzstd_static zstd_static)
    ananarchiver_find_bundled_library(lz4_library lz4 liblz4)
    ananarchiver_find_bundled_library(expat_library expat expatd libexpat libexpatd libexpatMD libexpatdMD)
    find_package(MbedTLS CONFIG REQUIRED
        PATHS "${ANANARCHIVER_DEPENDENCY_PREFIX}"
        NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
    if(TARGET MbedTLS::tfpsacrypto)
        set(ananarchiver_crypto_library MbedTLS::tfpsacrypto)
    elseif(TARGET MbedTLS::mbedcrypto)
        # Restoring a previously resolved pre-4.x snapshot remains supported.
        set(ananarchiver_crypto_library MbedTLS::mbedcrypto)
    else()
        message(FATAL_ERROR "The selected Mbed TLS package exports no supported crypto target")
    endif()
    add_library(AnAnArchiver::Archive STATIC IMPORTED GLOBAL)
    set_target_properties(AnAnArchiver::Archive PROPERTIES
        IMPORTED_LOCATION "${archive_library}"
        INTERFACE_INCLUDE_DIRECTORIES "${ANANARCHIVER_DEPENDENCY_PREFIX}/include"
        INTERFACE_COMPILE_DEFINITIONS "LIBARCHIVE_STATIC"
        INTERFACE_LINK_LIBRARIES "${zlib_library};${bzip2_library};${lzma_library};${zstd_library};${lz4_library};${expat_library};${ananarchiver_crypto_library};Threads::Threads")
    if(WIN32)
        set_property(TARGET AnAnArchiver::Archive APPEND PROPERTY INTERFACE_LINK_LIBRARIES bcrypt)
    endif()
endif()
