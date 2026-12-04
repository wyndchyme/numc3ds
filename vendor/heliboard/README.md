# HeliBoard typing decoder

Source: [HeliBoard 44ddb1ae06203857c490da75f9fa281a4e8b89cd](https://github.com/HeliBorg/HeliBoard/tree/44ddb1ae06203857c490da75f9fa281a4e8b89cd/app/src/main/jni/src).
The source files retain their upstream license notices. `sources.txt` lists the
typing decoder, version 202 dictionary reader and version 403 history model used by the build.

The port replaces JNI array transfers with native arrays and returns suggestions
through a C interface in `native/shared/keyboard/heliboard/`. Dictionary buffers
are allocated while the keyboard is open; the Android file mapping and Java
metadata logging paths are omitted. Version 403 history uses the upstream learning,
probability decay and dictionary collection code. The C storage adapter reads and
writes its header and body files on SD. Suggestions merge by their decoder scores.
Offensive-word blocking is disabled.

The proximity buffer uses RAII for allocation failure cleanup. The ARM clock
adapter reads the 3DS clock.

The decoder runs on the prediction worker. The ARM build uses GCC's single-thread
exception state and a small emergency exception pool so allocation failures can
unwind to the C boundary without installing pthreads or changing the game's TLS.
The adapter rejects calls from another thread.
