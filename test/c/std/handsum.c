// Copyright 2025 The Wuffs Authors.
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
  $CC -std=c99 -Wall -Werror handsum.c && ./a.out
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
#define WUFFS_CONFIG__MODULE__HANDSUM

// If building this program in an environment that doesn't easily accommodate
// relative includes, you can use the script/inline-c-relative-includes.go
// program to generate a stand-alone C file.
#include "../../../release/c/wuffs-unsupported-snapshot.c"
#include "../testlib/testlib.c"
#ifdef WUFFS_MIMIC
// No mimic library.
#endif

// ---------------- Handsum Tests

const char*  //
test_wuffs_handsum_decode_interface_c1q1() {
  CHECK_FOCUS(__func__);
  wuffs_handsum__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_handsum__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));
  return do_test__wuffs_base__image_decoder(
      wuffs_handsum__decoder__upcast_as__wuffs_base__image_decoder(&dec),
      "test/data/bricks-gray.c1q1.handsum", 16, 12, 0xFF040404, NULL);
}

const char*  //
test_wuffs_handsum_decode_interface_c1q3() {
  CHECK_FOCUS(__func__);
  wuffs_handsum__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_handsum__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));
  return do_test__wuffs_base__image_decoder(
      wuffs_handsum__decoder__upcast_as__wuffs_base__image_decoder(&dec),
      "test/data/bricks-gray.c1q3.handsum", 16, 12, 0xFF101010, NULL);
}

const char*  //
test_wuffs_handsum_decode_interface_c3q2() {
  CHECK_FOCUS(__func__);
  wuffs_handsum__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_handsum__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));
  return do_test__wuffs_base__image_decoder(
      wuffs_handsum__decoder__upcast_as__wuffs_base__image_decoder(&dec),
      "test/data/bricks-color.c3q2.handsum", 16, 12, 0xFF313D58, NULL);
}

const char*  //
test_wuffs_handsum_decode_interface_c3q4() {
  CHECK_FOCUS(__func__);
  wuffs_handsum__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_handsum__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));
  return do_test__wuffs_base__image_decoder(
      wuffs_handsum__decoder__upcast_as__wuffs_base__image_decoder(&dec),
      "test/data/bricks-color.c3q4.handsum", 16, 12, 0xFF0B337D, NULL);
}

const char*  //
test_wuffs_handsum_decode_truncated_input() {
  CHECK_FOCUS(__func__);

  wuffs_base__io_buffer src =
      wuffs_base__ptr_u8__reader(g_src_array_u8, 0, false);
  wuffs_handsum__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_handsum__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));

  wuffs_base__status status =
      wuffs_handsum__decoder__decode_image_config(&dec, NULL, &src);
  if (status.repr != wuffs_base__suspension__short_read) {
    RETURN_FAIL("closed=false: have \"%s\", want \"%s\"", status.repr,
                wuffs_base__suspension__short_read);
  }

  src.meta.closed = true;
  status = wuffs_handsum__decoder__decode_image_config(&dec, NULL, &src);
  if (status.repr != wuffs_handsum__error__truncated_input) {
    RETURN_FAIL("closed=true: have \"%s\", want \"%s\"", status.repr,
                wuffs_handsum__error__truncated_input);
  }
  return NULL;
}

const char*  //
test_wuffs_handsum_decode_frame_config() {
  CHECK_FOCUS(__func__);
  wuffs_handsum__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_handsum__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));

  wuffs_base__frame_config fc = ((wuffs_base__frame_config){});
  wuffs_base__io_buffer src = ((wuffs_base__io_buffer){
      .data = g_src_slice_u8,
  });
  CHECK_STRING(read_file(&src, "test/data/mona-lisa.21x32.c3q4.handsum"));

  CHECK_STATUS("decode_frame_config #0",
               wuffs_handsum__decoder__decode_frame_config(&dec, &fc, &src));

  uint32_t have = wuffs_base__frame_config__width(&fc);
  uint32_t want = 11;
  if (have != want) {
    RETURN_FAIL("width: have %u, want %u", have, want);
  }

  wuffs_base__status status =
      wuffs_handsum__decoder__decode_frame_config(&dec, &fc, &src);
  if (status.repr != wuffs_base__note__end_of_data) {
    RETURN_FAIL("decode_frame_config #1: have \"%s\", want \"%s\"", status.repr,
                wuffs_base__note__end_of_data);
  }
  return NULL;
}

const char*  //
test_wuffs_handsum_decode_image_config() {
  CHECK_FOCUS(__func__);

  struct {
    const char* filename;
    bool opaque;
  } test_cases[] = {
      {.filename = "test/data/bricks-gray.c1q4.handsum", .opaque = true},
      {.filename = "test/data/49.c3q4.handsum", .opaque = true},
      {.filename = "test/data/49.c4q2.handsum", .opaque = false},
      {.filename = "test/data/49.c4q4.handsum", .opaque = false},
  };

  for (size_t tc = 0; tc < WUFFS_TESTLIB_ARRAY_SIZE(test_cases); tc++) {
    wuffs_base__io_buffer src = ((wuffs_base__io_buffer){
        .data = g_src_slice_u8,
    });
    CHECK_STRING(read_file(&src, test_cases[tc].filename));

    wuffs_handsum__decoder dec;
    CHECK_STATUS("initialize",
                 wuffs_handsum__decoder__initialize(
                     &dec, sizeof dec, WUFFS_VERSION,
                     WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));

    wuffs_base__image_config ic = ((wuffs_base__image_config){});
    CHECK_STATUS("decode_image_config",
                 wuffs_handsum__decoder__decode_image_config(&dec, &ic, &src));
    bool have = wuffs_base__image_config__first_frame_is_opaque(&ic);
    if (have != test_cases[tc].opaque) {
      RETURN_FAIL("tc=%zu: first_frame_is_opaque: have %s, want %s", tc,
                  have ? "true" : "false",
                  test_cases[tc].opaque ? "true" : "false");
    }

    wuffs_base__frame_config fc = ((wuffs_base__frame_config){});
    CHECK_STATUS("decode_frame_config",
                 wuffs_handsum__decoder__decode_frame_config(&dec, &fc, &src));
    have = wuffs_base__frame_config__opaque_within_bounds(&fc);
    if (have != test_cases[tc].opaque) {
      RETURN_FAIL("tc=%zu: opaque_within_bounds: have %s, want %s", tc,
                  have ? "true" : "false",
                  test_cases[tc].opaque ? "true" : "false");
    }
  }
  return NULL;
}

// ---------------- Mimic Tests

#ifdef WUFFS_MIMIC

// No mimic tests.

#endif  // WUFFS_MIMIC

// ---------------- Handsum Benches

// No Handsum benches.

// ---------------- Mimic Benches

#ifdef WUFFS_MIMIC

// No mimic benches.

#endif  // WUFFS_MIMIC

// ---------------- Manifest

proc g_tests[] = {

    test_wuffs_handsum_decode_frame_config,
    test_wuffs_handsum_decode_image_config,
    test_wuffs_handsum_decode_interface_c1q1,
    test_wuffs_handsum_decode_interface_c1q3,
    test_wuffs_handsum_decode_interface_c3q2,
    test_wuffs_handsum_decode_interface_c3q4,
    test_wuffs_handsum_decode_truncated_input,

#ifdef WUFFS_MIMIC

// No mimic tests.

#endif  // WUFFS_MIMIC

    NULL,
};

proc g_benches[] = {

// No Handsum benches.

#ifdef WUFFS_MIMIC

// No mimic benches.

#endif  // WUFFS_MIMIC

    NULL,
};

int  //
main(int argc, char** argv) {
  g_proc_package_name = "std/handsum";
  return test_main(argc, argv, g_tests, g_benches);
}
