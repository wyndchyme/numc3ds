#include "native_login.h"
#include "login_builder.h"

int native_login_build_payload(NativeGstdString *payload, const char *username) {
    return login_builder_build(payload, username);
}
