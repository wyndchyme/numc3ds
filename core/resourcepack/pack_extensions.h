#ifndef NUMC3DS_PACK_EXTENSIONS_H
#define NUMC3DS_PACK_EXTENSIONS_H
const void *pack_extensions_service();
int pack_extensions_prepare(void *game);
int pack_extensions_active();
int pack_extensions_ready();
void *pack_extensions_manager();
unsigned pack_extensions_layers(void *const **packs);
void *pack_extensions_priority(void *stack);
#endif
