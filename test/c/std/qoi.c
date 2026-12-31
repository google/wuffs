// Copyright 2024 The Wuffs Authors.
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
  $CC -std=c99 -Wall -Werror qoi.c && ./a.out
  rm -f a.out
done

Each edition should print "PASS", amongst other information, and exit(0).

Add the "wuffs mimic cflags" (everything after the colon below) to the C
compiler flags (after the .c file) to run the mimic tests.

To manually run the benchmarks, replace "-Wall -Werror" with "-O3" and replace
the first "./a.out" with "./a.out -bench". Combine these changes with the
"wuffs mimic cflags" to run the mimic benchmarks.
*/

// ¿ wuffs mimic cflags: -DWUFFS_MIMIC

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
#define WUFFS_CONFIG__MODULE__QOI

// If building this program in an environment that doesn't easily accommodate
// relative includes, you can use the script/inline-c-relative-includes.go
// program to generate a stand-alone C file.
#include "../../../release/c/wuffs-unsupported-snapshot.c"
#include "../testlib/testlib.c"
#ifdef WUFFS_MIMIC
// No mimic library.
#endif

// ---------------- QOI Tests

const char*  //
test_wuffs_qoi_decode_interface(void) {
  CHECK_FOCUS(__func__);
  wuffs_qoi__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_qoi__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));
  return do_test__wuffs_base__image_decoder(
      wuffs_qoi__decoder__upcast_as__wuffs_base__image_decoder(&dec),
      "test/data/bricks-color.qoi", 160, 120, 0xFF022460, NULL);
}

// test_wuffs_qoi_decode_index_array checks that a pixel produced by a
// QOI_OP_INDEX or QOI_OP_RUN chunk also lands in the 64 entry running index
// array, which is what the reference decoder does for every chunk it reads.
const char*  //
test_wuffs_qoi_decode_index_array(void) {
  CHECK_FOCUS(__func__);

  struct {
    const char* src;
    size_t src_len;
    uint32_t width;
    wuffs_base__color_u32_argb_premul wants[3];
  } test_cases[] = {
      {
          // QOI_OP_RGBA's (25, 0, 0, 255) hashes to index 0. QOI_OP_INDEX 1
          // reads the array's still-initial all-zero pixel, which hashes to
          // index 0, so the closing QOI_OP_INDEX 0 is transparent black.
          .src = "qoif\x00\x00\x00\x03\x00\x00\x00\x01\x04\x00"
                 "\xFF\x19\x00\x00\xFF\x01\x00"
                 "\x00\x00\x00\x00\x00\x00\x00\x01",
          .src_len = 29,
          .width = 3,
          .wants = {0xFF190000u, 0x00000000u, 0x00000000u},
      },
      {
          // QOI_OP_RUN emits the initial (0, 0, 0, 255) pixel, which hashes to
          // index 53, so QOI_OP_INDEX 53 repeats it.
          .src = "qoif\x00\x00\x00\x02\x00\x00\x00\x01\x04\x00"
                 "\xC0\x35"
                 "\x00\x00\x00\x00\x00\x00\x00\x01",
          .src_len = 24,
          .width = 2,
          .wants = {0xFF000000u, 0xFF000000u, 0x00000000u},
      },
  };

  for (size_t tc = 0; tc < WUFFS_TESTLIB_ARRAY_SIZE(test_cases); tc++) {
    wuffs_base__io_buffer src = wuffs_base__slice_u8__reader(
        wuffs_base__make_slice_u8((uint8_t*)(void*)(test_cases[tc].src),
                                  test_cases[tc].src_len),
        true);

    wuffs_qoi__decoder dec;
    CHECK_STATUS("initialize",
                 wuffs_qoi__decoder__initialize(
                     &dec, sizeof dec, WUFFS_VERSION,
                     WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));

    wuffs_base__image_config ic = ((wuffs_base__image_config){});
    CHECK_STATUS("decode_image_config",
                 wuffs_qoi__decoder__decode_image_config(&dec, &ic, &src));
    wuffs_base__pixel_buffer pb = ((wuffs_base__pixel_buffer){});
    CHECK_STATUS("set_from_slice", wuffs_base__pixel_buffer__set_from_slice(
                                       &pb, &ic.pixcfg, g_pixel_slice_u8));
    CHECK_STATUS("decode_frame",
                 wuffs_qoi__decoder__decode_frame(
                     &dec, &pb, &src, WUFFS_BASE__PIXEL_BLEND__SRC,
                     wuffs_base__empty_slice_u8(), NULL));

    if (src.meta.ri != test_cases[tc].src_len) {
      RETURN_FAIL("tc=%zu: num_src: have %zu, want %zu", tc, src.meta.ri,
                  test_cases[tc].src_len);
    }

    for (uint32_t x = 0; x < test_cases[tc].width; x++) {
      wuffs_base__color_u32_argb_premul have =
          wuffs_base__pixel_buffer__color_u32_at(&pb, x, 0);
      wuffs_base__color_u32_argb_premul want = test_cases[tc].wants[x];
      if (have != want) {
        RETURN_FAIL("tc=%zu: x=%" PRIu32 ": color: have 0x%08" PRIX32
                    ", want 0x%08" PRIX32,
                    tc, x, have, want);
      }
    }
  }
  return NULL;
}

const char*  //
test_wuffs_qoi_decode_truncated_input(void) {
  CHECK_FOCUS(__func__);

  wuffs_base__io_buffer src =
      wuffs_base__ptr_u8__reader(g_src_array_u8, 0, false);
  wuffs_qoi__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_qoi__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));

  wuffs_base__status status =
      wuffs_qoi__decoder__decode_image_config(&dec, NULL, &src);
  if (status.repr != wuffs_base__suspension__short_read) {
    RETURN_FAIL("closed=false: have \"%s\", want \"%s\"", status.repr,
                wuffs_base__suspension__short_read);
  }

  src.meta.closed = true;
  status = wuffs_qoi__decoder__decode_image_config(&dec, NULL, &src);
  if (status.repr != wuffs_qoi__error__truncated_input) {
    RETURN_FAIL("closed=true: have \"%s\", want \"%s\"", status.repr,
                wuffs_qoi__error__truncated_input);
  }
  return NULL;
}

const char*  //
test_wuffs_qoi_decode_frame_config(void) {
  CHECK_FOCUS(__func__);
  wuffs_qoi__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_qoi__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));

  wuffs_base__frame_config fc = ((wuffs_base__frame_config){});
  wuffs_base__io_buffer src = ((wuffs_base__io_buffer){
      .data = g_src_slice_u8,
  });
  CHECK_STRING(read_file(&src, "test/data/bricks-color.qoi"));
  CHECK_STATUS("decode_frame_config #0",
               wuffs_qoi__decoder__decode_frame_config(&dec, &fc, &src));

  wuffs_base__status status =
      wuffs_qoi__decoder__decode_frame_config(&dec, &fc, &src);
  if (status.repr != wuffs_base__note__end_of_data) {
    RETURN_FAIL("decode_frame_config #1: have \"%s\", want \"%s\"", status.repr,
                wuffs_base__note__end_of_data);
  }
  return NULL;
}

const char*  //
test_wuffs_qoi_decode_initial_run(void) {
  CHECK_FOCUS(__func__);
  // Two opaque black pixels, one red pixel, then opaque black by index.
  uint8_t data[] = {
      'q',  'o',  'i',  'f', 0, 0,  0, 4, 0, 0, 0, 1, 4, 0,
      0xC1, 0xFE, 0xFF, 0,   0, 53, 0, 0, 0, 0, 0, 0, 0, 1,
  };
  wuffs_base__io_buffer src =
      wuffs_base__ptr_u8__reader(data, sizeof(data), true);
  wuffs_qoi__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_qoi__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));
  CHECK_STRING(do_run__wuffs_base__image_decoder(
      wuffs_qoi__decoder__upcast_as__wuffs_base__image_decoder(&dec), NULL,
      NULL,
      wuffs_base__make_pixel_format(WUFFS_BASE__PIXEL_FORMAT__BGRA_NONPREMUL),
      NULL, 0, &src));
  uint32_t wants[] = {0xFF000000, 0xFF000000, 0xFFFF0000, 0xFF000000};
  for (size_t i = 0; i < 4; i++) {
    uint32_t have =
        wuffs_base__peek_u32le__no_bounds_check(&g_pixel_array_u8[4 * i]);
    if (have != wants[i]) {
      RETURN_FAIL("pixel %zu: have 0x%08X, want 0x%08X", i, have, wants[i]);
    }
  }
  return NULL;
}

// ---------------- Mimic Tests

#ifdef WUFFS_MIMIC

// No mimic tests.

#endif  // WUFFS_MIMIC

// ---------------- QOI Benches

// No QOI benches.

// ---------------- Mimic Benches

#ifdef WUFFS_MIMIC

// No mimic benches.

#endif  // WUFFS_MIMIC

// ---------------- Manifest

proc g_tests[] = {

    test_wuffs_qoi_decode_frame_config,
    test_wuffs_qoi_decode_initial_run,
    test_wuffs_qoi_decode_interface,
    test_wuffs_qoi_decode_index_array,
    test_wuffs_qoi_decode_truncated_input,

#ifdef WUFFS_MIMIC

// No mimic tests.

#endif  // WUFFS_MIMIC

    NULL,
};

proc g_benches[] = {

// No QOI benches.

#ifdef WUFFS_MIMIC

// No mimic benches.

#endif  // WUFFS_MIMIC

    NULL,
};

int  //
main(int argc, char** argv) {
  g_proc_package_name = "std/qoi";
  return test_main(argc, argv, g_tests, g_benches);
}
