// Copyright 2023 The Wuffs Authors.
//
// Licensed under the Apache License, Version 2.0 <LICENSE-APACHE or
// https://www.apache.org/licenses/LICENSE-2.0> or the MIT license
// <LICENSE-MIT or https://opensource.org/licenses/MIT>, at your
// option. This file may not be copied, modified, or distributed
// except according to those terms.
//
// SPDX-License-Identifier: Apache-2.0 OR MIT

// ----------------

/*
This test program is typically run indirectly, by the "wuffs test" or "wuffs
bench" commands. These commands take an optional "-mimic" flag to check that
Wuffs' output mimics (i.e. exactly matches) other libraries' output, such as
giflib for GIF, libpng for PNG, etc.

To manually run this test:

for CC in clang gcc; do
  $CC -std=c99 -Wall -Werror xz.c && ./a.out
  rm -f a.out
done

Each edition should print "PASS", amongst other information, and exit(0).

Add the "wuffs mimic cflags" (everything after the colon below) to the C
compiler flags (after the .c file) to run the mimic tests.

To manually run the benchmarks, replace "-Wall -Werror" with "-O3" and replace
the first "./a.out" with "./a.out -bench". Combine these changes with the
"wuffs mimic cflags" to run the mimic benchmarks.
*/

// ¿ wuffs mimic cflags: -DWUFFS_MIMIC -llzma

// Wuffs ships as a "single file C library" or "header file library" as per
// https://github.com/nothings/stb/blob/master/docs/stb_howto.txt
//
// To use that single file as a "foo.c"-like implementation, instead of a
// "foo.h"-like header, #define WUFFS_IMPLEMENTATION before #include'ing or
// compiling it.
#define WUFFS_IMPLEMENTATION

// Defining the WUFFS_CONFIG__MODULE* macros are optional, but it lets users of
// release/c/etc.c choose which parts of Wuffs to build. That file contains the
// entire Wuffs standard library, implementing a variety of codecs and file
// formats. Without this macro definition, an optimizing compiler or linker may
// very well discard Wuffs code for unused codecs, but listing the Wuffs
// modules we use makes that process explicit. Preprocessing means that such
// code simply isn't compiled.
#define WUFFS_CONFIG__MODULES
#define WUFFS_CONFIG__MODULE__BASE
#define WUFFS_CONFIG__MODULE__CRC32
#define WUFFS_CONFIG__MODULE__CRC64
#define WUFFS_CONFIG__MODULE__LZMA
#define WUFFS_CONFIG__MODULE__SHA256
#define WUFFS_CONFIG__MODULE__XZ

// If building this program in an environment that doesn't easily accommodate
// relative includes, you can use the script/inline-c-relative-includes.go
// program to generate a stand-alone C file.
#include "../../../release/c/wuffs-unsupported-snapshot.c"
#include "../testlib/testlib.c"
#ifdef WUFFS_MIMIC
#include "../mimiclib/lzma.c"
#endif

// ---------------- Golden Tests

golden_test g_xz_enwik5_gt = {
    .want_filename = "test/data/enwik5",
    .src_filename = "test/data/enwik5.xz",
};

golden_test g_xz_romeo_delta1_gt = {
    .want_filename = "test/data/romeo.txt",
    .src_filename = "test/data/romeo.txt.delta1.xz",
};

golden_test g_xz_romeo_gt = {
    .want_filename = "test/data/romeo.txt",
    .src_filename = "test/data/romeo.txt.xz",
};

// ---------------- LZMA Tests

const char*  //
test_wuffs_xz_decode_interface() {
  CHECK_FOCUS(__func__);
  wuffs_xz__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_xz__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));
  return do_test__wuffs_base__io_transformer(
      wuffs_xz__decoder__upcast_as__wuffs_base__io_transformer(&dec),
      "test/data/romeo.txt.delta1.xz", 0, SIZE_MAX, 942, 0x0A);
}

const char*  //
wuffs_xz_decode(wuffs_base__io_buffer* dst,
                wuffs_base__io_buffer* src,
                uint32_t wuffs_initialize_flags,
                uint64_t wlimit,
                uint64_t rlimit) {
  wuffs_xz__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_xz__decoder__initialize(&dec, sizeof dec, WUFFS_VERSION,
                                             wuffs_initialize_flags));

  while (true) {
    wuffs_base__io_buffer limited_dst = make_limited_writer(*dst, wlimit);
    wuffs_base__io_buffer limited_src = make_limited_reader(*src, rlimit);

    wuffs_base__status status = wuffs_xz__decoder__transform_io(
        &dec, &limited_dst, &limited_src, g_work_slice_u8);

    dst->meta.wi += limited_dst.meta.wi;
    src->meta.ri += limited_src.meta.ri;

    if (((wlimit < UINT64_MAX) &&
         (status.repr == wuffs_base__suspension__short_write)) ||
        ((rlimit < UINT64_MAX) &&
         (status.repr == wuffs_base__suspension__short_read))) {
      continue;
    }
    return status.repr;
  }
}

const char*  //
wuffs_xz_decode_with_history(wuffs_base__io_buffer* dst,
                             wuffs_base__io_buffer* src,
                             uint32_t wuffs_initialize_flags,
                             uint64_t wlimit,
                             uint64_t rlimit) {
  if (wlimit != UINT64_MAX) {
    return "wuffs_xz_decode_with_history assumes wlimit == UINT64_MAX";
  }

  wuffs_xz__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_xz__decoder__initialize(&dec, sizeof dec, WUFFS_VERSION,
                                             wuffs_initialize_flags));

  while (true) {
    wuffs_base__io_buffer limited_src = make_limited_reader(*src, rlimit);

    // Compared to wuffs_xz_decode, wuffs_xz_decode_with_history passes dst
    // directly, not limited_dst (which has no history).
    wuffs_base__status status = wuffs_xz__decoder__transform_io(
        &dec, dst, &limited_src, g_work_slice_u8);

    src->meta.ri += limited_src.meta.ri;

    if (((rlimit < UINT64_MAX) &&
         (status.repr == wuffs_base__suspension__short_read))) {
      continue;
    }
    return status.repr;
  }
}

const char*  //
test_wuffs_xz_decode_bcj_multiple_blocks() {
  CHECK_FOCUS(__func__);

  // Two blocks, each using the x86 BCJ (Branch, Call, Jump) filter. The bytes
  // that the filter holds back in one block must not carry over to the next.
  // It was made by xz 5.8.3:
  //
  // xz --check=crc32 --x86 --lzma2=preset=0 --block-size=20
  uint8_t src_bytes[124] = {
      0xFD, 0x37, 0x7A, 0x58, 0x5A, 0x00, 0x00, 0x01, 0x69, 0x22, 0xDE, 0x36,
      0x03, 0xC1, 0x18, 0x14, 0x04, 0x00, 0x21, 0x01, 0x0C, 0x00, 0x00, 0x00,
      0x2F, 0x7B, 0x35, 0x96, 0x01, 0x00, 0x13, 0x48, 0x65, 0x6C, 0x6C, 0x6F,
      0x2C, 0x20, 0x66, 0x69, 0x72, 0x73, 0x74, 0x20, 0x62, 0x6C, 0x6F, 0x63,
      0x6B, 0x2E, 0x0A, 0x00, 0xE6, 0xE9, 0x9A, 0x52, 0x03, 0xC1, 0x18, 0x14,
      0x04, 0x00, 0x21, 0x01, 0x0C, 0x00, 0x00, 0x00, 0x2F, 0x7B, 0x35, 0x96,
      0x01, 0x00, 0x13, 0x48, 0x65, 0x6C, 0x6C, 0x6F, 0x2C, 0x20, 0x6F, 0x74,
      0x68, 0x65, 0x72, 0x20, 0x62, 0x6C, 0x6F, 0x63, 0x6B, 0x2E, 0x0A, 0x00,
      0x76, 0x1B, 0x4B, 0x52, 0x00, 0x02, 0x2C, 0x14, 0x2C, 0x14, 0x00, 0x00,
      0x65, 0x21, 0x78, 0xE6, 0x3E, 0x30, 0x0D, 0x8B, 0x02, 0x00, 0x00, 0x00,
      0x00, 0x01, 0x59, 0x5A,
  };
  const char* want_ptr = "Hello, first block.\nHello, other block.\n";

  wuffs_base__io_buffer have = ((wuffs_base__io_buffer){
      .data = g_have_slice_u8,
  });
  wuffs_base__io_buffer want =
      wuffs_base__ptr_u8__reader((uint8_t*)want_ptr, strlen(want_ptr), true);
  wuffs_base__io_buffer src =
      wuffs_base__ptr_u8__reader(src_bytes, sizeof src_bytes, true);
  CHECK_STRING(wuffs_xz_decode(&have, &src, WUFFS_INITIALIZE__DEFAULT_OPTIONS,
                               UINT64_MAX, UINT64_MAX));
  return check_io_buffers_equal("", &have, &want);
}

const char*  //
test_wuffs_xz_decode_enwik5() {
  CHECK_FOCUS(__func__);
  return do_test_io_buffers(wuffs_xz_decode, &g_xz_enwik5_gt, UINT64_MAX,
                            UINT64_MAX);
}

const char*  //
test_wuffs_xz_decode_one_byte_reads_sans_history() {
  CHECK_FOCUS(__func__);
  return do_test_io_buffers(wuffs_xz_decode, &g_xz_romeo_delta1_gt, UINT64_MAX,
                            1);
}

const char*  //
test_wuffs_xz_decode_one_byte_reads_with_history() {
  CHECK_FOCUS(__func__);
  return do_test_io_buffers(wuffs_xz_decode_with_history, &g_xz_romeo_delta1_gt,
                            UINT64_MAX, 1);
}

const char*  //
test_wuffs_xz_decode_romeo() {
  CHECK_FOCUS(__func__);
  return do_test_io_buffers(wuffs_xz_decode, &g_xz_romeo_gt, UINT64_MAX,
                            UINT64_MAX);
}

const char*  //
do_test_wuffs_xz_decode_unsupported_filter_combination(const char* label,
                                                       uint8_t* src_ptr,
                                                       size_t src_len) {
  wuffs_base__io_buffer have = ((wuffs_base__io_buffer){
      .data = g_have_slice_u8,
  });
  wuffs_base__io_buffer src =
      wuffs_base__ptr_u8__reader(src_ptr, src_len, true);
  const char* status = wuffs_xz_decode(&have, &src,
                                       WUFFS_INITIALIZE__DEFAULT_OPTIONS,
                                       UINT64_MAX, UINT64_MAX);
  if (status != wuffs_xz__error__unsupported_filter_combination) {
    RETURN_FAIL("%s: have \"%s\", want \"%s\"", label, status,
                wuffs_xz__error__unsupported_filter_combination);
  }
  return NULL;
}

const char*  //
test_wuffs_xz_decode_unsupported_filter_combination() {
  CHECK_FOCUS(__func__);

  // std/xz supports a BCJ (Branch, Call, Jump) filter only if it's the only
  // filter other than LZMA2. Both src_bytes arrays hold "Hello, BCJ then
  // Delta.\n" with no check, so a skipped filter can't be caught by the
  // checksum. They were made by xz 5.8.4:
  //
  // xz --check=none --x86 --delta=dist=1 --lzma2=preset=0
  uint8_t src_bytes_bcj_delta[80] = {
      0xFD, 0x37, 0x7A, 0x58, 0x5A, 0x00, 0x00, 0x00, 0xFF, 0x12, 0xD9, 0x41,
      0x04, 0xC2, 0x1B, 0x17, 0x04, 0x00, 0x03, 0x01, 0x00, 0x21, 0x01, 0x0C,
      0x00, 0x00, 0x00, 0x00, 0x35, 0x02, 0xA2, 0x6C, 0x01, 0x00, 0x16, 0x48,
      0x1D, 0x07, 0x00, 0x03, 0xBD, 0xF4, 0x22, 0x01, 0x07, 0xD6, 0x54, 0xF4,
      0xFD, 0x09, 0xB2, 0x24, 0x21, 0x07, 0x08, 0xED, 0xCD, 0xDC, 0x00, 0x00,
      0x00, 0x01, 0x2F, 0x17, 0x81, 0x08, 0x49, 0xB1, 0x06, 0x72, 0x9E, 0x7A,
      0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x59, 0x5A,
  };
  CHECK_STRING(do_test_wuffs_xz_decode_unsupported_filter_combination(
      "BCJ then Delta", src_bytes_bcj_delta, sizeof src_bytes_bcj_delta));

  // xz --check=none --delta=dist=1 --x86 --lzma2=preset=0
  uint8_t src_bytes_delta_bcj[80] = {
      0xFD, 0x37, 0x7A, 0x58, 0x5A, 0x00, 0x00, 0x00, 0xFF, 0x12, 0xD9, 0x41,
      0x04, 0xC2, 0x1B, 0x17, 0x03, 0x01, 0x00, 0x04, 0x00, 0x21, 0x01, 0x0C,
      0x00, 0x00, 0x00, 0x00, 0x36, 0xCA, 0x14, 0x78, 0x01, 0x00, 0x16, 0x48,
      0x1D, 0x07, 0x00, 0x03, 0xBD, 0xF4, 0x22, 0x01, 0x07, 0xD6, 0x54, 0xF4,
      0xFD, 0x09, 0xB2, 0x24, 0x21, 0x07, 0x08, 0xED, 0xCD, 0xDC, 0x00, 0x00,
      0x00, 0x01, 0x2F, 0x17, 0x81, 0x08, 0x49, 0xB1, 0x06, 0x72, 0x9E, 0x7A,
      0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x59, 0x5A,
  };
  CHECK_STRING(do_test_wuffs_xz_decode_unsupported_filter_combination(
      "Delta then BCJ", src_bytes_delta_bcj, sizeof src_bytes_delta_bcj));

  return NULL;
}

// ---------------- Mimic Tests

#ifdef WUFFS_MIMIC

const char*  //
test_mimic_xz_decode_enwik5() {
  CHECK_FOCUS(__func__);
  return do_test_io_buffers(mimic_lzma_decode, &g_xz_enwik5_gt, UINT64_MAX,
                            UINT64_MAX);
}

const char*  //
test_mimic_xz_decode_romeo() {
  CHECK_FOCUS(__func__);
  return do_test_io_buffers(mimic_lzma_decode, &g_xz_romeo_gt, UINT64_MAX,
                            UINT64_MAX);
}

#endif  // WUFFS_MIMIC

// ---------------- LZMA Benches

const char*  //
bench_wuffs_xz_decode_100k() {
  CHECK_FOCUS(__func__);
  return do_bench_io_buffers(
      wuffs_xz_decode, WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED,
      tcounter_dst, &g_xz_enwik5_gt, UINT64_MAX, UINT64_MAX, 5);
}

// ---------------- Mimic Benches

#ifdef WUFFS_MIMIC

const char*  //
bench_mimic_xz_decode_100k() {
  CHECK_FOCUS(__func__);
  return do_bench_io_buffers(
      mimic_lzma_decode, WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED,
      tcounter_dst, &g_xz_enwik5_gt, UINT64_MAX, UINT64_MAX, 5);
}

#endif  // WUFFS_MIMIC

// ---------------- Manifest

proc g_tests[] = {

    test_wuffs_xz_decode_bcj_multiple_blocks,
    test_wuffs_xz_decode_enwik5,
    test_wuffs_xz_decode_interface,
    test_wuffs_xz_decode_one_byte_reads_sans_history,
    test_wuffs_xz_decode_one_byte_reads_with_history,
    test_wuffs_xz_decode_romeo,
    test_wuffs_xz_decode_unsupported_filter_combination,

#ifdef WUFFS_MIMIC

    test_mimic_xz_decode_enwik5,
    test_mimic_xz_decode_romeo,

#endif  // WUFFS_MIMIC

    NULL,
};

proc g_benches[] = {

    bench_wuffs_xz_decode_100k,

#ifdef WUFFS_MIMIC

    bench_mimic_xz_decode_100k,

#endif  // WUFFS_MIMIC

    NULL,
};

int  //
main(int argc, char** argv) {
  g_proc_package_name = "std/xz";
  return test_main(argc, argv, g_tests, g_benches);
}
