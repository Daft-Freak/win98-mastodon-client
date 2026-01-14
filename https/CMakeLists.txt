
# mbedtls
# all this so I can set the config file...
include(ExternalProject)

set(MBEDTLS_DIR ${CMAKE_BINARY_DIR}/mbedtls)

ExternalProject_add(mbedtls-build
    SOURCE_DIR ${PROJECT_SOURCE_DIR}/mbedtls
    CMAKE_ARGS
        -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON
        -DCMAKE_INSTALL_PREFIX=${MBEDTLS_DIR}
        -DENABLE_PROGRAMS=OFF
        -DENABLE_TESTING=OFF
        -DMBEDTLS_USER_CONFIG_FILE=${PROJECT_SOURCE_DIR}/mbedtls_config/config.h
        -DTF_PSA_CRYPTO_USER_CONFIG_FILE=${PROJECT_SOURCE_DIR}/mbedtls_config/crypto_config.h
    BUILD_BYPRODUCTS
        ${MBEDTLS_DIR}/lib/libtfpsacrypto.a
        ${MBEDTLS_DIR}/lib/libmbedcrypto.a
        ${MBEDTLS_DIR}/lib/libmbedtls.a
        ${MBEDTLS_DIR}/lib/libmbedx509.a
)

add_library(mbedtls INTERFACE)
target_include_directories(mbedtls INTERFACE "${MBEDTLS_DIR}/include/")
target_link_libraries(mbedtls INTERFACE
    
    "${MBEDTLS_DIR}/lib/libmbedx509.a"
    "${MBEDTLS_DIR}/lib/libmbedtls.a"
    "${MBEDTLS_DIR}/lib/libtfpsacrypto.a"
    ws2_32
)
add_dependencies(mbedtls mbedtls-build)

# https helper library
add_library(https SHARED https.cpp)

target_compile_definitions(https PRIVATE BUILDING_LIB)
target_include_directories(https PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(https PRIVATE mbedtls)

# test program
add_executable(https_test https_test.c)
target_link_libraries(https_test PRIVATE https)