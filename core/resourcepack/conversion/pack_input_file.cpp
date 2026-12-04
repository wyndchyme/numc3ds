#include "pack_input_file.h"
#include "../../state.h"

int pack_input_file_open(const char *path, PackInputFile *file) {
    zero(file, sizeof(*file));
    if (!path) {
        return 0;
    }
    u32 length = text_len(path);
    if ((length >= 6 && !__builtin_memcmp(path, "sdmc:/", 6)) ||
        (length >= 8 && !__builtin_memcmp(path, "extdata:/", 8))) {
        if (!wt_fs_open_file(path, 0, &file->sdk)) {
            return 0;
        }
        file->kind = PACK_INPUT_SDK;
        return 1;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_constructor)(&file->native);
    if (!reinterpret_cast<int (*)(void *, const char *)>(SEAM_ResourceFile_open)(&file->native, path)) {
        reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_destructor)(&file->native);
        return 0;
    }
    file->kind = PACK_INPUT_RESOURCE;
    return 1;
}
int pack_input_file_open_sized(const char *path, PackInputFile *file, u32 *bytes) {
    if (pack_input_file_open(path, file) && pack_input_file_size(file, bytes)) {
        return 1;
    }
    pack_input_file_close(file);
    return 0;
}
int pack_input_file_size(PackInputFile *file, u32 *bytes) {
    if (file->kind == PACK_INPUT_RESOURCE) {
        *bytes = reinterpret_cast<u32 (*)(void *)>(SEAM_ResourceFile_getSize)(&file->native);
        return 1;
    }
    long long size;
    if (file->kind != PACK_INPUT_SDK || !wt_fs_get_file_size(&file->sdk, &size) || size < 0 || size > 0xFFFFFFFFLL) {
        return 0;
    }
    *bytes = static_cast<u32>(size);
    return 1;
}
int pack_input_file_read(PackInputFile *file, u32 offset, void *bytes, u32 count, u32 *read) {
    if (file->kind == PACK_INPUT_SDK) {
        return wt_fs_read(&file->sdk, offset, bytes, count, read);
    }
    *read = 0;
    if (file->kind != PACK_INPUT_RESOURCE) {
        return 0;
    }
    /* ResourceFile resolves ROM/update aliases, its tagged SDK stream remains
       open until ResourceFile destruction, including reads at explicit offsets */
    WtFsFile stream = {reinterpret_cast<void *>(file->native.stream & ~1u)};
    return wt_fs_read(&stream, offset, bytes, count, read);
}
void pack_input_file_close(PackInputFile *file) {
    if (file->kind == PACK_INPUT_SDK) {
        wt_fs_close_file(&file->sdk);
    } else if (file->kind == PACK_INPUT_RESOURCE) {
        reinterpret_cast<void (*)(void *)>(SEAM_ResourceFile_destructor)(&file->native);
    }
    file->kind = PACK_INPUT_CLOSED;
}
