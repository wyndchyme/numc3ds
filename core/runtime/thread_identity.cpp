#include "thread_identity.h"
#include <3ds.h>

void *runtime_thread_identity() {
    return getThreadLocalStorage();
}
