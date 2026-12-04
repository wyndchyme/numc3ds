#ifndef NUMC3DS_PACK_STORE_H
#define NUMC3DS_PACK_STORE_H
#include "../../world_transfer/world_transfer_fs.h"
struct PackStore;
struct PackStoreOutput;
int pack_store_outputs_begin(const char *root, u32 bytes);
int pack_store_outputs_finish(const char *root);
void pack_store_outputs_abort(const char *root);
/* outputs belong to one conversion transaction, flushed before its index is published */
int pack_store_output_open(const char *path, u32 bytes, PackStoreOutput **out);
int pack_store_output_write(PackStoreOutput *output, u32 offset, const void *bytes, u32 count);
int pack_store_output_finish(PackStoreOutput *output);
void pack_store_output_close(PackStoreOutput *output);
int pack_store_available(const char *root);
int pack_store_applies(const char *path);
/* Indexable logical paths exclude the store's physical bookkeeping files */
int pack_store_entry_path(const char *path);
int pack_store_valid_entry(const char *path);
int pack_store_path(char *out, u32 capacity, const char *logical);
int pack_store_logical(char *out, u32 capacity, const char *path);
PackStore *pack_store_begin(const char *root, u32 bytes);
int pack_store_create_directory(const char *path);
int pack_store_record_file(const char *path, u32 bytes);
int pack_store_record_rename(const char *from, const char *to);
int pack_store_remove_directory(const char *path);
int pack_store_add(PackStore *store, const char *relative, u32 bytes);
int pack_store_write(PackStore *store, const void *bytes, u32 count);
int pack_store_finish(PackStore *store);
void pack_store_abort(PackStore *store);
int pack_store_seal(const char *root);
int pack_store_commit(const char *root);
int pack_store_rename(const char *from, const char *to);
int pack_store_delete(
    const char *path); /* -1: ordinary, 0: failure, 1: virtual removed, 2: physical deletion required */
int pack_store_remove_tree(const char *path);
int pack_store_forget(const char *root);
int pack_store_directory(const char *path, WtFsDirectory *out);
int pack_store_read_directory(WtFsDirectory *directory, WtFsDirectoryEntry *entries, int capacity, int *count);
void pack_store_close_directory(void *context);
#endif
