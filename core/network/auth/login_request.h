#ifndef NUMC3DS_LOGIN_REQUEST_H
#define NUMC3DS_LOGIN_REQUEST_H

#include "token_reader.h"

struct LoginIdentity {
    u8 uuid[16];
    NativeGstdString player_name;
    NativeGstdString skin_id;
    u8 public_key[P384_PUBLIC_BYTES];
    u32 capabilities;
};

int login_request_read(const void *bytes, u32 length, LoginIdentity *identity);
void login_identity_release(LoginIdentity *identity);
int login_reader_install();

#endif
