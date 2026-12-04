#include <cerrno>
#include <malloc.h>
#include <cstddef>
#include <cstdint>
#include <sys/reent.h>
#include "../seams.h"

/* Injected modules have no homebrew-loader service handle list */
void *__service_ptr;

/* the C math library reports domain errors through errno */
int *__errno() {
    return &__getreent()->_errno;
}
