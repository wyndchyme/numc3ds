#include "chunk_compat.h"
#include "client_chunk_receiver.h"
#include "client_chunk_radius.h"
#include "../server/server_chunk_sender.h"
#include "../server/server_chunk_pacing.h"

int chunk_compat_install() {
    int result = server_chunk_sender_install();
    if (!result) {
        result = server_chunk_pacing_install();
    }
    if (!result) {
        result = client_chunk_radius_install();
    }
    return result ? result : client_chunk_receiver_install();
}
