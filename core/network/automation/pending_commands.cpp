#include "pending_commands.h"
#include "response.h"
#include "../../commands/command_origin_vtable.h"

namespace automation {
namespace {

void copy_request_id(NativeGstdString &out, void *origin) {
    const auto *vtable = *static_cast<void ***>(origin);
    const auto get_request_id = reinterpret_cast<const NativeGstdString *(*)(void *)>(
        vtable[COMMAND_ORIGIN_VTBL_REQUEST_ID]);
    const NativeGstdString *request_id = get_request_id(origin);
    reinterpret_cast<void *(*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(&out, request_id);
}

void send_request_error(CommandResponseSink sink, const NativeGstdString &request_id, u32 result,
                        const NativeGstdString &error) {
    const char *id;
    u32 id_length;
    if (!native_string_view(&request_id, &id, &id_length)) {
        return;
    }
    NativeGstdString response;
    Response::request_error(response, id, result, error);
    const char *bytes;
    u32 length;
    if (native_string_view(&response, &bytes, &length)) {
        sink(request_id, {bytes, length});
    }
    native_string_release(&response);
}

}

PendingCommands::~PendingCommands() {
    clear();
}

bool PendingCommands::enqueue(NativeOwnedCommandOrigin origin, const NativeJsonValue &body) {
    if (!origin || count_ == queue_.size()) {
        return false;
    }
    Request &request = queue_[(head_ + count_) % queue_.size()];
    reinterpret_cast<void (*)(NativeJsonValue *, const NativeJsonValue *)>(
        SEAM_Tag_copyByType)(&request.body, &body);
    request.origin = std::move(origin);
    count_++;
    return true;
}

void PendingCommands::tick(void *commands, bool require_encryption, CommandResponseSink send_error) {
    while (count_) {
        Request &request = queue_[head_];
        NativeGstdString request_id;
        copy_request_id(request_id, request.origin.get());
        NativeGstdString error;
        native_string_construct(&error, "");
        const u32 result = request_command_execution(commands, std::move(request.origin), request.body,
                                                     require_encryption, error);
        if (static_cast<u8>(result) == 0) {
            send_request_error(send_error, request_id, result, error);
        }
        native_string_release(&error);
        native_string_release(&request_id);
        native_json_release(&request.body);
        head_ = (head_ + 1) % queue_.size();
        count_--;
    }
}

void PendingCommands::clear() {
    while (count_) {
        Request &request = queue_[head_];
        request.origin.reset();
        native_json_release(&request.body);
        head_ = (head_ + 1) % queue_.size();
        count_--;
    }
}

}
