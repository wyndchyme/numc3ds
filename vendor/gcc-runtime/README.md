# Keyboard exception runtime

`eh_alloc.cc`, `eh_globals.cc`, and `unwind-cxx.h` come from GCC's
[`releases/gcc-16` libsupc++ sources](https://github.com/gcc-mirror/gcc/tree/releases/gcc-16/libstdc%2B%2B-v3/libsupc%2B%2B).
Their notices include the GCC Runtime Library Exception. They match the GCC 16
runtime ABI used by devkitARM.

`keyboard_single_thread.h` selects the upstream single-thread implementation and
a static pool for four emergency exceptions. Calls into the decoder are confined
to the prediction worker. The rest of libsupc++ and libstdc++ comes from devkitARM.
