
// format ‘%d’ expects argument of type ‘int’, but argument 6 has type ‘long long int’ [-Werror=format=]
// but also this is debug code
#undef MBEDTLS_DEBUG_C

// no server support
#undef MBEDTLS_SSL_SRV_C