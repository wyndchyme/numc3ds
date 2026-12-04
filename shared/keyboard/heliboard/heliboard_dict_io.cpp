#include "heliboard_storage.h"
#include "dictionary/utils/dict_file_writing_utils.h"
#include "dictionary/utils/mmapped_buffer.h"
#include "dictionary/utils/buffer_with_extendable_buffer.h"
#include <string>

namespace latinime {
MmappedBuffer::MmappedBufferPtr MmappedBuffer::openBuffer(const char *path, bool updatable) {
    void *bytes = nullptr;
    unsigned size = 0;
    int result = heliboard_storage_read(path, &bytes, &size);
    if (result < 0) {
        throw HeliBoardStorageFailure{};
    }
    if (!result) {
        return nullptr;
    }
    std::unique_ptr<void, decltype(&std::free)> owned(bytes, &std::free);
    auto buffer = fromOwnedBytes(static_cast<uint8_t *>(bytes), size, updatable);
    owned.release();
    return buffer;
}
MmappedBuffer::MmappedBufferPtr MmappedBuffer::openBuffer(const char *directory, const char *suffix, bool updatable) {
    const std::string path(directory);
    const std::string basename = path.substr(path.find_last_of('/') + 1);
    return openBuffer((path + "/" + basename + suffix).c_str(), updatable);
}
bool DictFileWritingUtils::writeBufferToFileTail(HeliBoardWriteStream *stream,
                                                 const BufferWithExtendableBuffer *buffer) {
    const unsigned size = buffer->getTailPosition();
    const uint8_t bytes[] = {static_cast<uint8_t>(size >> 24), static_cast<uint8_t>(size >> 16),
                             static_cast<uint8_t>(size >> 8), static_cast<uint8_t>(size)};
    return heliboard_storage_write(stream, bytes, sizeof(bytes)) && writeBufferToFile(stream, buffer);
}
bool DictFileWritingUtils::writeBufferToFile(HeliBoardWriteStream *stream, const BufferWithExtendableBuffer *buffer) {
    return heliboard_storage_write(stream, buffer->getBuffer(false), buffer->getOriginalBufferSize()) &&
           heliboard_storage_write(stream, buffer->getBuffer(true), buffer->getUsedAdditionalBufferSize());
}
bool DictFileWritingUtils::flushBufferToFileWithSuffix(const char *base, const char *suffix,
                                                       const BufferWithExtendableBuffer *buffer) {
    HeliBoardWriteStream *stream = heliboard_storage_open((std::string(base) + suffix).c_str());
    if (!stream) {
        return false;
    }
    const bool written = writeBufferToFile(stream, buffer);
    const bool closed = heliboard_storage_close(stream);
    return written && closed;
}
}  // namespace latinime
