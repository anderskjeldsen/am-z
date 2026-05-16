#include <libc/core.h>
#include <Am/Z/Zlib.h>
#include <Am/Lang/UByte.h>
#include <Am/Lang/UInt.h>
#include <Am/Lang/Int.h>
#include <Am/Lang/Array.h>
#include <Am/Lang/Exception.h>
#include <libc/core_inline_functions.h>

#include <zlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Lifecycle hooks — Zlib is stateless (only static methods), but every
// `native class` needs these symbols defined so the runtime's class
// table can dispatch them.

function_result Am_Z_Zlib__native_init_0(aobject * const this)
{
    function_result __result = { .has_return_value = false };
    if (this != NULL) { __increase_reference_count(this); }
__exit: ;
    if (this != NULL) { __decrease_reference_count(this); }
    return __result;
}

function_result Am_Z_Zlib__native_release_0(aobject * const this)
{
    function_result __result = { .has_return_value = false };
    return __result;
}

function_result Am_Z_Zlib__native_mark_children_0(aobject * const this)
{
    function_result __result = { .has_return_value = false };
    return __result;
}

function_result Am_Z_Zlib_inflate_0(aobject * var_input,
                                     int var_offset,
                                     int var_length,
                                     int var_expectedOutputSize,
                                     aobject * var_consumedOut)
{
    function_result __result = { .has_return_value = true };
    if (var_input != NULL) { __increase_reference_count(var_input); }
    if (var_consumedOut != NULL) { __increase_reference_count(var_consumedOut); }

    array_holder *in_holder = (array_holder *) &var_input[1];
    array_holder *out_arg_holder = (array_holder *) &var_consumedOut[1];

    if (var_offset < 0 || var_length < 0 ||
        (unsigned int)(var_offset + var_length) > in_holder->size) {
        __throw_simple_exception("Zlib.inflate: offset/length out of bounds",
                                  "in Am_Z_Zlib_inflate_0", &__result);
        goto __exit;
    }
    if (var_expectedOutputSize < 0) {
        __throw_simple_exception("Zlib.inflate: expectedOutputSize is negative",
                                  "in Am_Z_Zlib_inflate_0", &__result);
        goto __exit;
    }
    if (out_arg_holder->size < 1) {
        __throw_simple_exception("Zlib.inflate: consumedOut must be length >= 1",
                                  "in Am_Z_Zlib_inflate_0", &__result);
        goto __exit;
    }

    aobject *out_array = __create_array(var_expectedOutputSize, 1,
                                         &Am_Lang_Array_ta_Am_Lang_UByte,
                                         uchar_type);
    array_holder *out_holder = (array_holder *) &out_array[1];

    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    strm.next_in = (Bytef *)((unsigned char *)in_holder->array_data + var_offset);
    strm.avail_in = (uInt)var_length;
    strm.next_out = (Bytef *)out_holder->array_data;
    strm.avail_out = (uInt)var_expectedOutputSize;

    int rc = inflateInit(&strm);
    if (rc != Z_OK) {
        __decrease_reference_count(out_array);
        __throw_simple_exception("Zlib.inflate: inflateInit failed",
                                  "in Am_Z_Zlib_inflate_0", &__result);
        goto __exit;
    }

    rc = inflate(&strm, Z_FINISH);
    if (rc != Z_STREAM_END) {
        // The two paths we expect for non-success are a corrupt stream
        // (Z_DATA_ERROR) and an output buffer that was too small for
        // the actual decompressed size (Z_BUF_ERROR with avail_out=0,
        // i.e. the caller's expectedOutputSize was wrong). Both are
        // bugs at the call site, not transient.
        //
        // Use string-literal messages so the const-char-pointer
        // exception storage stays valid past this frame's unwind
        // (see __create_string_constant in core.c).
        inflateEnd(&strm);
        __decrease_reference_count(out_array);
        const char *msg;
        if      (rc == Z_DATA_ERROR)   msg = "Zlib.inflate: corrupt stream (Z_DATA_ERROR)";
        else if (rc == Z_BUF_ERROR)    msg = "Zlib.inflate: output buffer too small (Z_BUF_ERROR)";
        else if (rc == Z_MEM_ERROR)    msg = "Zlib.inflate: out of memory (Z_MEM_ERROR)";
        else if (rc == Z_NEED_DICT)    msg = "Zlib.inflate: dictionary required (Z_NEED_DICT)";
        else if (rc == Z_STREAM_ERROR) msg = "Zlib.inflate: invalid stream (Z_STREAM_ERROR)";
        else                           msg = "Zlib.inflate: failed";
        __throw_simple_exception(msg, "in Am_Z_Zlib_inflate_0", &__result);
        goto __exit;
    }

    int bytes_consumed = (int)strm.total_in;
    inflateEnd(&strm);

    // Write the consumed count back into consumedOut[0].
    int *consumed_data = (int *) out_arg_holder->array_data;
    consumed_data[0] = bytes_consumed;

    __result.return_value.flags = 0;
    __result.return_value.value.object_value = out_array;

__exit: ;
    if (var_input != NULL) { __decrease_reference_count(var_input); }
    if (var_consumedOut != NULL) { __decrease_reference_count(var_consumedOut); }
    return __result;
}

/* Streaming inflate for unknown-size payloads — grows a heap buffer
 * by doubling each time zlib reports `avail_out == 0`. Starts at
 * 4 KB which fits a typical commit or small tree in one pass; for
 * larger blobs we double up to whatever's needed.
 *
 * Same input-side semantics as the fixed-size variant: pulls bytes
 * from `input[offset .. offset+length]` and reports compressed bytes
 * consumed via `consumedOut[0]`. Output is an AmLang UByte[] of
 * exactly the inflated length.
 */
function_result Am_Z_Zlib_inflateUnsized_0(aobject * var_input,
                                            int var_offset,
                                            int var_length,
                                            aobject * var_consumedOut)
{
    function_result __result = { .has_return_value = true };
    if (var_input != NULL) { __increase_reference_count(var_input); }
    if (var_consumedOut != NULL) { __increase_reference_count(var_consumedOut); }

    array_holder *in_holder = (array_holder *) &var_input[1];
    array_holder *out_arg_holder = (array_holder *) &var_consumedOut[1];

    if (var_offset < 0 || var_length < 0 ||
        (unsigned int)(var_offset + var_length) > in_holder->size) {
        __throw_simple_exception("Zlib.inflateUnsized: offset/length out of bounds",
                                  "in Am_Z_Zlib_inflateUnsized_0", &__result);
        goto __exit;
    }
    if (out_arg_holder->size < 1) {
        __throw_simple_exception("Zlib.inflateUnsized: consumedOut must be length >= 1",
                                  "in Am_Z_Zlib_inflateUnsized_0", &__result);
        goto __exit;
    }

    /* Grow-by-doubling buffer. 4 KB initial fits most small objects;
     * for bigger payloads we realloc up. Capped at 256 MB to surface
     * runaway inflations (a 1 KB input that wants to inflate to 4 GB
     * is the kind of thing a zip-bomb-style attack would do). */
    size_t cap = 4096;
    size_t out_len = 0;
    Bytef *buf = (Bytef *) malloc(cap);
    if (buf == NULL) {
        __throw_simple_exception("Zlib.inflateUnsized: out of memory",
                                  "in Am_Z_Zlib_inflateUnsized_0", &__result);
        goto __exit;
    }

    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    strm.next_in = (Bytef *) ((unsigned char *) in_holder->array_data + var_offset);
    strm.avail_in = (uInt) var_length;

    int rc = inflateInit(&strm);
    if (rc != Z_OK) {
        free(buf);
        __throw_simple_exception("Zlib.inflateUnsized: inflateInit failed",
                                  "in Am_Z_Zlib_inflateUnsized_0", &__result);
        goto __exit;
    }

    int done = 0;
    while (!done) {
        strm.next_out = buf + out_len;
        strm.avail_out = (uInt) (cap - out_len);
        rc = inflate(&strm, Z_NO_FLUSH);
        out_len = cap - strm.avail_out;

        if (rc == Z_STREAM_END) {
            done = 1;
        } else if (rc == Z_OK || rc == Z_BUF_ERROR) {
            /* Need more output room — double the buffer. Z_BUF_ERROR
             * here just means "I couldn't make progress because the
             * output buffer is full"; not an error if we keep going.
             */
            if (cap >= (size_t) 268435456UL) {
                inflateEnd(&strm);
                free(buf);
                __throw_simple_exception("Zlib.inflateUnsized: inflated size > 256 MB",
                                          "in Am_Z_Zlib_inflateUnsized_0", &__result);
                goto __exit;
            }
            size_t new_cap = cap * 2;
            Bytef *resized = (Bytef *) realloc(buf, new_cap);
            if (resized == NULL) {
                inflateEnd(&strm);
                free(buf);
                __throw_simple_exception("Zlib.inflateUnsized: realloc failed",
                                          "in Am_Z_Zlib_inflateUnsized_0", &__result);
                goto __exit;
            }
            buf = resized;
            cap = new_cap;
        } else {
            // Same dangling-pointer rule as above — message strings
            // must outlive this frame.
            inflateEnd(&strm);
            free(buf);
            const char *msg;
            if      (rc == Z_DATA_ERROR)   msg = "Zlib.inflateUnsized: corrupt stream (Z_DATA_ERROR)";
            else if (rc == Z_MEM_ERROR)    msg = "Zlib.inflateUnsized: out of memory (Z_MEM_ERROR)";
            else if (rc == Z_NEED_DICT)    msg = "Zlib.inflateUnsized: dictionary required (Z_NEED_DICT)";
            else if (rc == Z_STREAM_ERROR) msg = "Zlib.inflateUnsized: invalid stream (Z_STREAM_ERROR)";
            else                           msg = "Zlib.inflateUnsized: failed";
            __throw_simple_exception(msg, "in Am_Z_Zlib_inflateUnsized_0", &__result);
            goto __exit;
        }
    }

    int bytes_consumed = (int) strm.total_in;
    inflateEnd(&strm);

    /* Copy into a right-sized AmLang UByte[] so we don't carry the
     * doubling slack. */
    aobject *out_array = __create_array((unsigned int) out_len, 1,
                                         &Am_Lang_Array_ta_Am_Lang_UByte,
                                         uchar_type);
    array_holder *out_holder = (array_holder *) &out_array[1];
    memcpy(out_holder->array_data, buf, out_len);
    free(buf);

    int *consumed_data = (int *) out_arg_holder->array_data;
    consumed_data[0] = bytes_consumed;

    __result.return_value.flags = 0;
    __result.return_value.value.object_value = out_array;

__exit: ;
    if (var_input != NULL) { __decrease_reference_count(var_input); }
    if (var_consumedOut != NULL) { __decrease_reference_count(var_consumedOut); }
    return __result;
}

function_result Am_Z_Zlib_deflate_0(aobject * var_input)
{
    function_result __result = { .has_return_value = true };
    if (var_input != NULL) { __increase_reference_count(var_input); }

    array_holder *in_holder = (array_holder *) &var_input[1];
    size_t in_size = (size_t) in_holder->size;

    // We force `Z_FIXED` strategy (fixed Huffman only — never stored,
    // never dynamic). The m68k AmigaOS zlib (verified via a pure-C
    // round-trip test, no AmLang involvement) produces a corrupt
    // block-header byte on stored and dynamic-Huffman blocks: e.g.
    // for 256 random bytes it writes BTYPE=10 (dynamic) but follows
    // it with stored-block payload, so inflate immediately reports
    // Z_DATA_ERROR. Fixed Huffman is the only path that round-trips
    // on m68k. The cost is a few percent of compression ratio on
    // compressible data, and a small constant overhead on
    // incompressible data — both negligible for our git-object use
    // case, where correctness wins.
    //
    // We also don't trust `compressBound()` on AmigaOS — historically
    // it under-promises — so we oversize the dest buffer well past
    // any plausible deflate expansion. zlib's worst case for fixed
    // Huffman is roughly `srcLen + 5*ceil(srcLen/16383) + 6`;
    // `srcLen * 2 + 1024` is many times the real ceiling at the cost
    // of a bit of transient memory.
    uLong bound = compressBound((uLong) in_size);
    size_t safe = in_size * 2 + 1024;
    if ((size_t) bound > safe) {
        safe = (size_t) bound;
    }

    Bytef *tmp = (Bytef *) malloc(safe);
    if (tmp == NULL) {
        __throw_simple_exception("Zlib.deflate: out of memory (malloc)",
                                  "in Am_Z_Zlib_deflate_0", &__result);
        goto __exit;
    }

    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    strm.next_in = (Bytef *) in_holder->array_data;
    strm.avail_in = (uInt) in_size;
    strm.next_out = tmp;
    strm.avail_out = (uInt) safe;

    int rc = deflateInit2(&strm,
                          Z_DEFAULT_COMPRESSION,
                          Z_DEFLATED,
                          15,            // windowBits — default 32 KB window, zlib wrapper
                          8,             // memLevel   — zlib default
                          Z_FIXED);      // strategy   — fixed Huffman only
    if (rc != Z_OK) {
        free(tmp);
        __throw_simple_exception("Zlib.deflate: deflateInit2 failed",
                                  "in Am_Z_Zlib_deflate_0", &__result);
        goto __exit;
    }

    rc = deflate(&strm, Z_FINISH);
    if (rc != Z_STREAM_END) {
        deflateEnd(&strm);
        free(tmp);
        const char *msg;
        if      (rc == Z_BUF_ERROR)    msg = "Zlib.deflate: output buffer too small (Z_BUF_ERROR)";
        else if (rc == Z_MEM_ERROR)    msg = "Zlib.deflate: out of memory (Z_MEM_ERROR)";
        else if (rc == Z_STREAM_ERROR) msg = "Zlib.deflate: invalid stream (Z_STREAM_ERROR)";
        else if (rc == Z_DATA_ERROR)   msg = "Zlib.deflate: corrupt data (Z_DATA_ERROR)";
        else                           msg = "Zlib.deflate: deflate() failed";
        __throw_simple_exception(msg, "in Am_Z_Zlib_deflate_0", &__result);
        goto __exit;
    }

    uLong out_len = strm.total_out;
    deflateEnd(&strm);

    aobject *out_array = __create_array((unsigned int) out_len, 1,
                                         &Am_Lang_Array_ta_Am_Lang_UByte,
                                         uchar_type);
    array_holder *out_holder = (array_holder *) &out_array[1];
    memcpy(out_holder->array_data, tmp, out_len);
    free(tmp);

    __result.return_value.flags = 0;
    __result.return_value.value.object_value = out_array;

__exit: ;
    if (var_input != NULL) { __decrease_reference_count(var_input); }
    return __result;
}

function_result Am_Z_Zlib_crc32_0(aobject * var_data)
{
    function_result __result = { .has_return_value = true };
    if (var_data != NULL) { __increase_reference_count(var_data); }

    array_holder *holder = (array_holder *) &var_data[1];
    uLong c = crc32(0L, Z_NULL, 0);
    c = crc32(c, (const Bytef *) holder->array_data, (uInt) holder->size);

    __result.return_value.flags = PRIMITIVE_UINT;
    __result.return_value.value.uint_value = (unsigned int) c;

__exit: ;
    if (var_data != NULL) { __decrease_reference_count(var_data); }
    return __result;
}

function_result Am_Z_Zlib_adler32_0(aobject * var_data)
{
    function_result __result = { .has_return_value = true };
    if (var_data != NULL) { __increase_reference_count(var_data); }

    array_holder *holder = (array_holder *) &var_data[1];
    uLong a = adler32(0L, Z_NULL, 0);
    a = adler32(a, (const Bytef *) holder->array_data, (uInt) holder->size);

    __result.return_value.flags = PRIMITIVE_UINT;
    __result.return_value.value.uint_value = (unsigned int) a;

__exit: ;
    if (var_data != NULL) { __decrease_reference_count(var_data); }
    return __result;
}
