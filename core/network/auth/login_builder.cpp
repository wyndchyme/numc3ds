#include "../../../diagnostics/network/auth_trace.h"
#include "login_builder.h"
#include "../../settings/gui_layout.h"
#include "../protocol/byte_order.h"
#include "connection_request.h"
#include "identity.h"
#include "jwt.h"
#include "../../../diagnostics/network_debug.h"
#include "../session/transport_selector.h"
#include "../../skin/skin_wire.h"
#include "../../localization/current_language.h"
#include "../../state.h"
#include "../../seams.h"

using GstdAllocateFn = u32 *(*)(u32, u32, u32);
using GstdDtorFn = void (*)(void *);

struct LoginText {
    char *bytes;
    u32 capacity;
    u32 length;
    int valid;
};

static int gstd_allocate(NativeGstdString *value, u32 capacity, u32 length) {
    if (!value || capacity < length || capacity > 0x00fffff0u) {
        return 0;
    }
    value->handle = 0;
    u32 *base = reinterpret_cast<GstdAllocateFn>(SEAM_gstd_string_allocate)(0, capacity, length);
    if (!base) {
        return 0;
    }
    value->handle = reinterpret_cast<u32>(base + 3);
    return 1;
}

static void gstd_destroy(NativeGstdString *value) {
    if (!value || !value->handle) {
        return;
    }
    reinterpret_cast<GstdDtorFn>(SEAM_StrDtor)(value);
    value->handle = 0;
}

static int login_text_allocate(LoginText *text, u32 capacity) {
    if (!text || !s || !s->host.heap_alloc || !capacity) {
        return 0;
    }
    text->bytes = static_cast<char *>(s->host.heap_alloc(capacity));
    if (!text->bytes) {
        return 0;
    }
    text->capacity = capacity;
    text->length = 0;
    text->valid = 1;
    text->bytes[0] = 0;
    return 1;
}

static void login_text_destroy(LoginText *text) {
    if (!text) {
        return;
    }
    if (text->bytes && s && s->host.heap_free) {
        s->host.heap_free(text->bytes);
    }
    zero(text, sizeof(*text));
}

static int login_text_append_bytes(LoginText *text, const char *value, u32 length) {
    if (!text || !text->valid || (length && !value) || text->length > text->capacity ||
        length >= text->capacity - text->length) {
        return 0;
    }
    for (u32 index = 0; index < length; index++) {
        text->bytes[text->length + index] = value[index];
    }
    text->length += length;
    text->bytes[text->length] = 0;
    return 1;
}

static int login_text_append_literal(LoginText *text, const char *value) {
    u32 length = 0;
    if (!value) {
        return 0;
    }
    while (value[length]) {
        ++length;
    }
    return login_text_append_bytes(text, value, length);
}

static int login_text_append_byte(LoginText *text, char value) {
    return login_text_append_bytes(text, &value, 1u);
}

static int login_text_append_json_string(LoginText *text, const char *value) {
    u32 index = 0;
    if (!text || !value || !login_text_append_byte(text, '"')) {
        return 0;
    }
    while (value[index]) {
        u8 character = static_cast<u8>(value[index++]);
        if (character == '"' || character == '\\') {
            if (!login_text_append_byte(text, '\\') || !login_text_append_byte(text, static_cast<char>(character))) {
                return 0;
            }
        } else if (character == '\n') {
            if (!login_text_append_literal(text, "\\n")) {
                return 0;
            }
        } else if (character == '\r') {
            if (!login_text_append_literal(text, "\\r")) {
                return 0;
            }
        } else if (character == '\t') {
            if (!login_text_append_literal(text, "\\t")) {
                return 0;
            }
        } else if (character < 0x20u) {
            static const char hex[] = "0123456789abcdef";
            if (!login_text_append_literal(text, "\\u00") || !login_text_append_byte(text, hex[character >> 4]) ||
                !login_text_append_byte(text, hex[character & 15u])) {
                return 0;
            }
        } else if (!login_text_append_byte(text, static_cast<char>(character))) {
            return 0;
        }
    }
    return login_text_append_byte(text, '"');
}

static u64 identity_random_id(const Identity *identity) {
    return load_le64(identity->client_random_id);
}

static int login_text_append_u64(LoginText *text, u64 value) {
    char digits[20];
    u32 count = 0;
    do {
        digits[count++] = static_cast<char>('0' + value % 10u);
        value /= 10u;
    } while (value && count < sizeof(digits));
    while (count) {
        if (!login_text_append_byte(text, digits[--count])) {
            return 0;
        }
    }
    return 1;
}

static int login_text_append_uuid(LoginText *text, const u8 uuid[16]) {
    static const char hex[] = "0123456789abcdef";
    if (!text || !uuid || !login_text_append_byte(text, '"')) {
        return 0;
    }
    for (u32 index = 0; index < 16; index++) {
        if ((index == 4u || index == 6u || index == 8u || index == 10u) && !login_text_append_byte(text, '-')) {
            return 0;
        }
        if (!login_text_append_byte(text, hex[uuid[index] >> 4]) ||
            !login_text_append_byte(text, hex[uuid[index] & 15u])) {
            return 0;
        }
    }
    return login_text_append_byte(text, '"');
}

static int login_base64_encode(const u8 *input, u32 input_length, LoginText *output) {
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    u32 index = 0;
    if ((!input && input_length) || !output) {
        return 0;
    }
    while (index < input_length) {
        u32 remaining = input_length - index;
        u32 a = input[index++];
        u32 b = remaining > 1u ? input[index++] : 0u;
        u32 c = remaining > 2u ? input[index++] : 0u;
        if (!login_text_append_byte(output, alphabet[a >> 2]) ||
            !login_text_append_byte(output, alphabet[((a & 3u) << 4) | (b >> 4)]) ||
            !login_text_append_byte(output, remaining > 1u ? alphabet[((b & 15u) << 2) | (c >> 6)] : '=') ||
            !login_text_append_byte(output, remaining > 2u ? alphabet[c & 63u] : '=')) {
            return 0;
        }
    }
    return 1;
}

static int build_certificate_payload(LoginText *output, const Identity *identity, const char *username) {
    const char *display_name = (username && username[0]) ? username : "NuMC3DS";
    if (!login_text_append_literal(output, "{\"identityPublicKey\":") ||
        !login_text_append_json_string(output, identity->public_key_pem) ||
        !login_text_append_literal(output, ",\"certificateAuthority\":true,\"extraData\":{\"displayName\":") ||
        !login_text_append_json_string(output, display_name) || !login_text_append_literal(output, ",\"identity\":")) {
        return 0;
    }
    if (!login_text_append_uuid(output, identity->uuid) ||
        !login_text_append_literal(output, ",\"XUID\":\"\"},\"nbf\":1,\"exp\":4102444800}")) {
        return 0;
    }
    return 1;
}

static int build_client_payload(LoginText *output, const Identity *identity, const SkinWireAsset *skin) {
    const char *server_address = transport_selector_server_address();
    char language[32];
    if (!current_language_code(language, sizeof(language))) {
        return 0;
    }
    if (!server_address) {
        server_address = "";
    }
    if (!login_text_append_literal(output, "{\"ServerAddress\":") ||
        !login_text_append_json_string(output, server_address) ||
        !login_text_append_literal(output, ",\"ClientRandomId\":") ||
        !login_text_append_u64(output, identity_random_id(identity)) ||
        !login_text_append_literal(output, ",\"SkinId\":") || !login_text_append_json_string(output, skin->skin_id) ||
        !login_text_append_literal(output, ",\"SkinData\":\"") ||
        !login_base64_encode(skin->bytes, skin->length, output) || !login_text_append_byte(output, '"')) {
        return 0;
    }
    if (skin->geometry_name && skin->geometry_name[0]) {
        if (!login_text_append_literal(output, ",\"SkinGeometryName\":") ||
            !login_text_append_json_string(output, skin->geometry_name)) {
            return 0;
        }
    }
    if (skin->geometry_data && skin->geometry_data_len > 0) {
        if (!login_text_append_literal(output, ",\"SkinGeometry\":\"") ||
            !login_base64_encode(skin->geometry_data, skin->geometry_data_len, output) ||
            !login_text_append_byte(output, '"')) {
            return 0;
        }
    }
    if (!login_text_append_literal(
            output,
            ",\"TenantId\":\"\",\"ADRole\":0,\"GameVersion\":\"1.1.5\",\"DeviceModel\":\"New Nintendo "
            "3DS\",\"DeviceOS\":-1,\"DefaultInputMode\":2,\"CurrentInputMode\":2,\"UIProfile\":0,\"GuiScale\":0,"
            "\"LanguageCode\":") ||
        !login_text_append_json_string(output, language) ||
        
        !login_text_append_literal(output, ",\"NuMC3DSHostPause\":true,\"NuMC3DSNativePacks\":true," "\"NuMC3DSCapes\":true,\"NuMC3DSInventoryReopen\":true,\"NuMC3DSInventoryClose\":true,\"NuMC3DSGuiLayout\":true,\"NuMC3DSSessionKey\":") ||
        !login_text_append_json_string(output, gui_layout_session_key()) || !login_text_append_literal(output, "}")) {
      
        return 0;
    }
    return 1;
}

int login_builder_build(NativeGstdString *payload, const char *username) {
    gui_layout_new_session();
    Identity *identity = nullptr;
    SkinWireAsset skin;
    LoginText certificate_payload;
    LoginText certificate_jwt;
    LoginText certificate_chain;
    LoginText client_payload;
    LoginText client_jwt;
    ConnectionRequestView request;
    u32 certificate_jwt_length;
    u32 client_jwt_length;
    u32 output_length;
    u32 client_payload_capacity;
    u32 client_jwt_capacity;
    int result = 0;
    zero(&skin, sizeof(skin));
    zero(&certificate_payload, sizeof(certificate_payload));
    zero(&certificate_jwt, sizeof(certificate_jwt));
    zero(&certificate_chain, sizeof(certificate_chain));
    zero(&client_payload, sizeof(client_payload));
    zero(&client_jwt, sizeof(client_jwt));
    zero(&request, sizeof(request));
    if (!payload || !s || !s->host.heap_alloc || !s->host.heap_free) {
        return 0;
    }
    zero(payload, sizeof(*payload));
    {
        if (!identity_get(&identity) || !skin_wire_build(&skin) || !login_text_allocate(&certificate_payload, 1024u) ||
            !login_text_allocate(&certificate_jwt, 2048u) || !login_text_allocate(&certificate_chain, 2080u)) {
            goto cleanup;
        }
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_login_builder_skin_upload(skin.skin_id, skin.length, skin.slim,
                                                                                 skin.is_custom_3d));
        if (!build_certificate_payload(&certificate_payload, identity, username) ||
            !jwt_es384(identity, certificate_payload.bytes, certificate_payload.length, certificate_jwt.bytes,
                       certificate_jwt.capacity, &certificate_jwt_length) ||
            !login_text_append_literal(&certificate_chain, "{\"chain\":[\"") ||
            !login_text_append_bytes(&certificate_chain, certificate_jwt.bytes, certificate_jwt_length) ||
            !login_text_append_literal(&certificate_chain, "\"]}")) {
            goto cleanup;
        }
        if (skin.length > 0x00010000u) {
            goto cleanup;
        }
        {
            u32 geom_b64 = skin.geometry_data_len ? (((skin.geometry_data_len + 2u) / 3u) * 4u) : 0u;
            client_payload_capacity = 4096u + ((skin.length + 2u) / 3u) * 4u + geom_b64;
            client_jwt_capacity = 1024u + ((client_payload_capacity + 2u) / 3u) * 4u;
        }
        if (!login_text_allocate(&client_payload, client_payload_capacity) ||
            !login_text_allocate(&client_jwt, client_jwt_capacity)) {
            goto cleanup;
        }
        if (!build_client_payload(&client_payload, identity, &skin) ||
            !jwt_es384(identity, client_payload.bytes, client_payload.length, client_jwt.bytes, client_jwt.capacity,
                       &client_jwt_length)) {
            goto cleanup;
        }
        request.certificate = reinterpret_cast<const u8 *>(certificate_chain.bytes);
        request.certificate_length = certificate_chain.length;
        request.web_token = reinterpret_cast<const u8 *>(client_jwt.bytes);
        request.web_token_length = client_jwt_length;
        if (certificate_chain.length > 0x00fffff0u - client_jwt_length - 8u) {
            goto cleanup;
        }
        u32 output_capacity = certificate_chain.length + client_jwt_length + 8u;
        if (!gstd_allocate(payload, output_capacity, output_capacity) ||
            connection_request_encode(&request, reinterpret_cast<void *>(payload->handle), output_capacity,
                                      &output_length) ||
            output_length != output_capacity) {
            goto cleanup;
        }
        result = 1;
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_login_builder_built_payload(output_length));
    }
cleanup:
    if (!result) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_login_builder_failed());
        gstd_destroy(payload);
    }
    login_text_destroy(&client_jwt);
    login_text_destroy(&client_payload);
    login_text_destroy(&certificate_chain);
    login_text_destroy(&certificate_jwt);
    login_text_destroy(&certificate_payload);
    skin_wire_release(&skin);
    return result;
}
