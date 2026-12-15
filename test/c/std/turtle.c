// Copyright 2026 The Wuffs Authors.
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
This test program is typically run indirectly, by the "wuffs test" command.

To manually run this test:

for CC in clang gcc; do
  $CC -std=c99 -Wall -Werror turtle.c && ./a.out
  rm -f a.out
done

Each edition should print "PASS", amongst other information, and exit(0).
*/

// ¿ wuffs mimic cflags: -DWUFFS_MIMIC

#define WUFFS_IMPLEMENTATION
#define WUFFS_CONFIG__MODULES
#define WUFFS_CONFIG__MODULE__BASE
#define WUFFS_CONFIG__MODULE__TURTLE

#include "../../../release/c/wuffs-unsupported-snapshot.c"
#include "../testlib/testlib.c"
#ifdef WUFFS_MIMIC
// No mimic library.
#endif

// ---------------- Turtle Test Utilities

typedef struct {
  const uint8_t* ptr;
  size_t len;
} turtle_bytes;

#define TURTLE_BYTES(s) ((turtle_bytes){(const uint8_t*)(s), sizeof(s) - 1})

static wuffs_base__status  //
decode_closed_turtle(turtle_bytes input,
                     wuffs_base__token* token_array,
                     size_t token_cap,
                     size_t* num_tokens,
                     size_t* num_src_bytes) {
  wuffs_turtle__decoder dec;
  wuffs_base__status status = wuffs_turtle__decoder__initialize(
      &dec, sizeof dec, WUFFS_VERSION,
      WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED);
  if (status.repr) {
    return status;
  }

  wuffs_base__token_buffer dst = wuffs_base__slice_token__writer(
      wuffs_base__make_slice_token(token_array, token_cap));
  wuffs_base__io_buffer src = wuffs_base__slice_u8__reader(
      wuffs_base__make_slice_u8((uint8_t*)(void*)(input.ptr), input.len), true);
  status = wuffs_turtle__decoder__decode_tokens(&dec, &dst, &src,
                                                g_work_slice_u8);
  *num_tokens = dst.meta.wi;
  *num_src_bytes = src.meta.ri;
  return status;
}

static const char*  //
check_token_coverage(turtle_bytes input,
                     const wuffs_base__token* tokens,
                     size_t num_tokens,
                     size_t num_src_bytes) {
  uint64_t covered = 0;
  for (size_t i = 0; i < num_tokens; i++) {
    const int64_t major = wuffs_base__token__value_major(&tokens[i]);
    if ((major != 0) && (major != WUFFS_TURTLE__TOKEN_VALUE_MAJOR)) {
      RETURN_FAIL("token %zu: unexpected major %" PRId64, i, major);
    }
    covered += wuffs_base__token__length(&tokens[i]);
  }
  if (covered != input.len) {
    RETURN_FAIL("covered bytes: have %" PRIu64 ", want %zu", covered,
                input.len);
  }
  if (num_src_bytes != input.len) {
    RETURN_FAIL("source bytes: have %zu, want %zu", num_src_bytes, input.len);
  }
  return NULL;
}

// ---------------- Turtle Tests

const char*  //
test_wuffs_turtle_decode_empty_and_incomplete() {
  CHECK_FOCUS(__func__);

  wuffs_base__token tokens[8];
  wuffs_base__token_buffer dst = wuffs_base__slice_token__writer(
      wuffs_base__make_slice_token(tokens, WUFFS_TESTLIB_ARRAY_SIZE(tokens)));
  wuffs_base__io_buffer src = wuffs_base__ptr_u8__reader(NULL, 0, false);
  wuffs_turtle__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_turtle__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));

  wuffs_base__status status =
      wuffs_turtle__decoder__decode_tokens(&dec, &dst, &src, g_work_slice_u8);
  if (status.repr != wuffs_base__suspension__short_read) {
    RETURN_FAIL("open empty input: have \"%s\", want \"%s\"", status.repr,
                wuffs_base__suspension__short_read);
  }

  src.meta.closed = true;
  status = wuffs_turtle__decoder__decode_tokens(&dec, &dst, &src,
                                                g_work_slice_u8);
  if (status.repr) {
    RETURN_FAIL("closed empty input: have \"%s\", want no error", status.repr);
  }
  status = wuffs_turtle__decoder__decode_tokens(&dec, &dst, &src,
                                                g_work_slice_u8);
  if (status.repr != wuffs_base__note__end_of_data) {
    RETURN_FAIL("after end: have \"%s\", want \"%s\"", status.repr,
                wuffs_base__note__end_of_data);
  }

  CHECK_STATUS("initialize",
               wuffs_turtle__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));
  dst = wuffs_base__slice_token__writer(
      wuffs_base__make_slice_token(tokens, WUFFS_TESTLIB_ARRAY_SIZE(tokens)));
  src = wuffs_base__slice_u8__reader(
      wuffs_base__make_slice_u8((uint8_t*)(void*)"<s", 2), false);
  status = wuffs_turtle__decoder__decode_tokens(&dec, &dst, &src,
                                                g_work_slice_u8);
  if (status.repr != wuffs_base__suspension__short_read) {
    RETURN_FAIL("open truncated IRI: have \"%s\", want \"%s\"", status.repr,
                wuffs_base__suspension__short_read);
  }
  src.meta.closed = true;
  status = wuffs_turtle__decoder__decode_tokens(&dec, &dst, &src,
                                                g_work_slice_u8);
  if (status.repr != wuffs_turtle__error__bad_input) {
    RETURN_FAIL("closed truncated IRI: have \"%s\", want \"%s\"", status.repr,
                wuffs_turtle__error__bad_input);
  }
  return NULL;
}

const char*  //
test_wuffs_turtle_decode_interface() {
  CHECK_FOCUS(__func__);

  wuffs_turtle__decoder dec;
  CHECK_STATUS("initialize",
               wuffs_turtle__decoder__initialize(
                   &dec, sizeof dec, WUFFS_VERSION,
                   WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED));
  wuffs_base__token_decoder* interface =
      wuffs_turtle__decoder__upcast_as__wuffs_base__token_decoder(&dec);
  if (!interface) {
    RETURN_FAIL("upcast returned NULL");
  }

  wuffs_base__token tokens[1];
  wuffs_base__token_buffer dst =
      wuffs_base__slice_token__writer(wuffs_base__make_slice_token(tokens, 1));
  wuffs_base__io_buffer src = wuffs_base__ptr_u8__reader(NULL, 0, true);
  CHECK_STATUS("decode_tokens through interface",
               wuffs_base__token_decoder__decode_tokens(interface, &dst, &src,
                                                        g_work_slice_u8));
  if (wuffs_base__token_decoder__get_quirk_u64(interface, 12345) != 0) {
    RETURN_FAIL("get_quirk_u64 did not return zero");
  }
  wuffs_base__status status =
      wuffs_base__token_decoder__set_quirk_u64(interface, 12345, 1);
  if (status.repr != wuffs_base__error__unsupported_option) {
    RETURN_FAIL("set_quirk_u64: have \"%s\", want \"%s\"", status.repr,
                wuffs_base__error__unsupported_option);
  }
  return NULL;
}

const char*  //
test_wuffs_turtle_decode_token_stream() {
  CHECK_FOCUS(__func__);

  const turtle_bytes input = TURTLE_BYTES(
      "@prefix ex: <http://example/> .\n"
      "ex:s ex:p (true false.ish:o), "
      "[ == <n> ; ex:q \"x\"@en-1, \"y\"^^ex:T ] .");
  const uint32_t want_minors[] = {
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__DIRECTIVE_PREFIX,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__PREFIX_NAME,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__IRI,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__DOT,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__PNAME,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__PNAME,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__OPEN_COLLECTION,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__BOOLEAN,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__PNAME,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__CLOSE_COLLECTION,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__COMMA,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__OPEN_BNODE,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__ANON_NAME,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__IRI,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__SEMICOLON,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__PNAME,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__STRING,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__LANGTAG,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__COMMA,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__STRING,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__DATATYPE,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__PNAME,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__CLOSE_BNODE,
      WUFFS_TURTLE__TOKEN_VALUE_MINOR__DOT,
  };

  wuffs_base__token tokens[64];
  size_t num_tokens = 0;
  size_t num_src_bytes = 0;
  wuffs_base__status status =
      decode_closed_turtle(input, tokens, WUFFS_TESTLIB_ARRAY_SIZE(tokens),
                           &num_tokens, &num_src_bytes);
  if (status.repr) {
    RETURN_FAIL("decode: \"%s\"", status.repr);
  }
  CHECK_STRING(check_token_coverage(input, tokens, num_tokens, num_src_bytes));

  size_t have = 0;
  for (size_t i = 0; i < num_tokens; i++) {
    if (wuffs_base__token__value_major(&tokens[i]) == 0) {
      continue;
    }
    if (have >= WUFFS_TESTLIB_ARRAY_SIZE(want_minors)) {
      RETURN_FAIL("too many non-filler tokens");
    }
    const uint64_t minor = wuffs_base__token__value_minor(&tokens[i]);
    if (minor != want_minors[have]) {
      RETURN_FAIL("non-filler token %zu: minor have %" PRIu64 ", want %" PRIu32,
                  have, minor, want_minors[have]);
    }
    have++;
  }
  if (have != WUFFS_TESTLIB_ARRAY_SIZE(want_minors)) {
    RETURN_FAIL("non-filler tokens: have %zu, want %zu", have,
                WUFFS_TESTLIB_ARRAY_SIZE(want_minors));
  }
  return NULL;
}

const char*  //
test_wuffs_turtle_decode_valid() {
  CHECK_FOCUS(__func__);

  static const uint8_t raw_nul[] = {
      '<', 's', '>', ' ', '<', 'p', '>', ' ', '"', 'a', 0, 'b', '"', ' ', '.',
  };
  static const uint8_t raw_control[] = {
      '<', 's', '>', ' ', '<', 'p', '>', ' ', '"', 'a', 1, 'b', '"', ' ', '.',
  };
  const turtle_bytes test_cases[] = {
      TURTLE_BYTES(""),
      TURTLE_BYTES(" \t# comment\n"),
      TURTLE_BYTES("\xEF\xBB\xBF<s> <p> <o> ."),
      TURTLE_BYTES("@prefix ex: <http://example/> .\n"
                   "ex:s ex:p ex:o .\n"),
      TURTLE_BYTES("PreFIX ex: <http://example/>\n"
                   "bAsE <http://example/base>\n"
                   "ex:s ex:p ex:o ."),
      TURTLE_BYTES("<s> <p> true, false, +12, -3.5, .7, 1.e2, 6E-2 ."),
      TURTLE_BYTES("<s> <p> \"plain\", 'short', \"\"\"long\"\"\", "
                   "'''long''', \"lang\"@en-GB, \"typed\"^^<T> ."),
      TURTLE_BYTES("[] <p> [ <q> (<o> [ == <n> ; <r> _:b1 ]) ] ."),
      TURTLE_BYTES("@prefix false.ish: <http://example/> .\n"
                   "@prefix true.ish: <http://example/> .\n"
                   "<s> <p> false.ish:o, true.ish:o ."),
      TURTLE_BYTES("@prefix ex: <http://example/> .\n"
                   "ex:s ex:p ex:a\\~b%20c ."),
      TURTLE_BYTES("@prefix \xC3\xA9: <http://example/> .\n"
                   "\xC3\xA9:s <p> \"\xF0\x9F\x90\x8C\" ."),
      TURTLE_BYTES("<s> <p> \"\\t\\b\\n\\r\\f\\\"\\'\\\\\\u00E9\" ."),
      TURTLE_BYTES("<s> <p> \"\"\"abc\"\"\"\" ."),
      TURTLE_BYTES("<s> <p> '''abc''''' ."),
      (turtle_bytes){raw_nul, sizeof(raw_nul)},
      (turtle_bytes){raw_control, sizeof(raw_control)},
  };

  for (size_t tc = 0; tc < WUFFS_TESTLIB_ARRAY_SIZE(test_cases); tc++) {
    wuffs_base__token tokens[128];
    size_t num_tokens = 0;
    size_t num_src_bytes = 0;
    wuffs_base__status status = decode_closed_turtle(
        test_cases[tc], tokens, WUFFS_TESTLIB_ARRAY_SIZE(tokens), &num_tokens,
        &num_src_bytes);
    if (status.repr) {
      RETURN_FAIL("tc=%zu: have \"%s\", want no error", tc, status.repr);
    }
    CHECK_STRING(check_token_coverage(test_cases[tc], tokens, num_tokens,
                                      num_src_bytes));
  }
  return NULL;
}

const char*  //
test_wuffs_turtle_decode_invalid() {
  CHECK_FOCUS(__func__);

  static const uint8_t bad_utf8[] = {
      '<', 's', '>', ' ', '<', 'p', '>', ' ', '<', 0xFF, '>', ' ', '.',
  };
  static const uint8_t nul_comment[] = {'#', 0, '\n'};
  static const uint8_t raw_newline[] = {
      '<', 's', '>', ' ', '<', 'p', '>', ' ', '"', 'a', '\n', 'b', '"', ' ', '.',
  };
  struct {
    turtle_bytes input;
    const char* want;
  } test_cases[] = {
      {TURTLE_BYTES("<s> <p> <o>"), wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("<s> <p> ."), wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("@PREFIX ex: <x> ."), wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("_:.bad <p> <o> ."), wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("<s> <p> _:.bad ."), wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("<s> <p> [ = <n> ; <q> <r> ] ."),
       wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("<s> <p> [ == <n> <q> <r> ] ."),
       wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("<s> <p> \"\"\"abc\"\"\"\"@en ."),
       wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("<s> <p> '''abc''''@en ."),
       wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("<s> <p> \"\\q\" ."),
       wuffs_turtle__error__bad_backslash_escape},
      {TURTLE_BYTES("@prefix ex: <x> . <s> <p> ex:a\\qb ."),
       wuffs_turtle__error__bad_backslash_escape},
      {TURTLE_BYTES("<s> <p> 1e+ ."), wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("<s> <p> (. ) ."), wuffs_turtle__error__bad_input},
      {(turtle_bytes){bad_utf8, sizeof(bad_utf8)},
       wuffs_turtle__error__bad_utf_8},
      {(turtle_bytes){nul_comment, sizeof(nul_comment)},
       wuffs_turtle__error__bad_input},
      {(turtle_bytes){raw_newline, sizeof(raw_newline)},
       wuffs_turtle__error__bad_input},
  };

  for (size_t tc = 0; tc < WUFFS_TESTLIB_ARRAY_SIZE(test_cases); tc++) {
    wuffs_base__token tokens[128];
    size_t num_tokens = 0;
    size_t num_src_bytes = 0;
    wuffs_base__status status = decode_closed_turtle(
        test_cases[tc].input, tokens, WUFFS_TESTLIB_ARRAY_SIZE(tokens),
        &num_tokens, &num_src_bytes);
    if (status.repr != test_cases[tc].want) {
      RETURN_FAIL("tc=%zu: have \"%s\", want \"%s\"", tc, status.repr,
                  test_cases[tc].want);
    }
  }
  return NULL;
}

static const char*  //
check_long_fragment(uint32_t value_minor) {
  const size_t long_len = 70000;
  const char* prefix = "<";
  const char* suffix = "> <p> <o> .";
  uint8_t fill = 'a';
  if (value_minor == WUFFS_TURTLE__TOKEN_VALUE_MINOR__STRING) {
    prefix = "<s> <p> \"";
    suffix = "\" .";
  } else if (value_minor == WUFFS_TURTLE__TOKEN_VALUE_MINOR__INTEGER) {
    prefix = "<s> <p> ";
    suffix = " .";
    fill = '7';
  }

  const size_t prefix_len = strlen(prefix);
  const size_t suffix_len = strlen(suffix);
  const size_t input_len = prefix_len + long_len + suffix_len;
  uint8_t* input = (uint8_t*)malloc(input_len);
  wuffs_base__token* tokens =
      (wuffs_base__token*)malloc(64 * sizeof(wuffs_base__token));
  if (!input || !tokens) {
    free(input);
    free(tokens);
    RETURN_FAIL("malloc failed");
  }
  memcpy(input, prefix, prefix_len);
  memset(input + prefix_len, fill, long_len);
  memcpy(input + prefix_len + long_len, suffix, suffix_len);

  size_t num_tokens = 0;
  size_t num_src_bytes = 0;
  wuffs_base__status status = decode_closed_turtle(
      (turtle_bytes){input, input_len}, tokens, 64, &num_tokens,
      &num_src_bytes);
  if (status.repr) {
    free(input);
    free(tokens);
    RETURN_FAIL("minor=%" PRIu32 ": decode: \"%s\"", value_minor, status.repr);
  }
  const char* coverage_error = check_token_coverage(
      (turtle_bytes){input, input_len}, tokens, num_tokens, num_src_bytes);
  if (coverage_error) {
    free(input);
    free(tokens);
    return coverage_error;
  }

  bool saw_continued = false;
  bool saw_full = false;
  bool saw_final = false;
  for (size_t i = 0; i < num_tokens; i++) {
    if ((wuffs_base__token__value_major(&tokens[i]) !=
         WUFFS_TURTLE__TOKEN_VALUE_MAJOR) ||
        (wuffs_base__token__value_minor(&tokens[i]) != value_minor)) {
      continue;
    }
    const uint64_t length = wuffs_base__token__length(&tokens[i]);
    if (length == 0xFFFF) {
      saw_full = true;
    }
    if (wuffs_base__token__continued(&tokens[i])) {
      saw_continued = true;
    } else if (length > 0) {
      saw_final = true;
    }
  }
  free(input);
  free(tokens);
  if (!saw_continued || !saw_full || !saw_final) {
    RETURN_FAIL("minor=%" PRIu32
                ": fragments: continued=%d full=%d final=%d",
                value_minor, saw_continued, saw_full, saw_final);
  }
  return NULL;
}

const char*  //
test_wuffs_turtle_decode_long_fragments() {
  CHECK_FOCUS(__func__);
  CHECK_STRING(check_long_fragment(WUFFS_TURTLE__TOKEN_VALUE_MINOR__IRI));
  CHECK_STRING(check_long_fragment(WUFFS_TURTLE__TOKEN_VALUE_MINOR__STRING));
  CHECK_STRING(check_long_fragment(WUFFS_TURTLE__TOKEN_VALUE_MINOR__INTEGER));
  return NULL;
}

// ---------------- Streaming Tests

typedef struct {
  const uint8_t* input;
  size_t input_len;
  size_t input_pos;
  size_t chunk_size;
} turtle_stream;

static const char*  //
refill_turtle_stream(turtle_stream* stream, wuffs_base__io_buffer* src) {
  wuffs_base__io_buffer__compact(src);
  if (src->meta.closed) {
    return NULL;
  }
  if (stream->input_pos >= stream->input_len) {
    src->meta.closed = true;
    return NULL;
  }
  size_t n = stream->chunk_size;
  const size_t writer_length = wuffs_base__io_buffer__writer_length(src);
  if (n > writer_length) {
    n = writer_length;
  }
  if (n > (stream->input_len - stream->input_pos)) {
    n = stream->input_len - stream->input_pos;
  }
  if (n == 0) {
    RETURN_FAIL("cannot refill source buffer");
  }
  memcpy(wuffs_base__io_buffer__writer_pointer(src),
         stream->input + stream->input_pos, n);
  src->meta.wi += n;
  stream->input_pos += n;
  if (stream->input_pos >= stream->input_len) {
    src->meta.closed = true;
  }
  return NULL;
}

static const char*  //
check_turtle_stream(turtle_bytes input,
                    size_t chunk_size,
                    size_t token_cap,
                    const char* want_error) {
  uint8_t src_data[32];
  wuffs_base__io_buffer src = wuffs_base__slice_u8__writer(
      wuffs_base__make_slice_u8(src_data, sizeof(src_data)));
  wuffs_base__token tokens[16];
  wuffs_base__token_buffer dst = wuffs_base__slice_token__writer(
      wuffs_base__make_slice_token(tokens, token_cap));
  turtle_stream stream = {
      .input = input.ptr,
      .input_len = input.len,
      .input_pos = 0,
      .chunk_size = chunk_size,
  };

  wuffs_turtle__decoder dec;
  wuffs_base__status status = wuffs_turtle__decoder__initialize(
      &dec, sizeof dec, WUFFS_VERSION,
      WUFFS_INITIALIZE__LEAVE_INTERNAL_BUFFERS_UNINITIALIZED);
  if (status.repr) {
    RETURN_FAIL("initialize: \"%s\"", status.repr);
  }
  CHECK_STRING(refill_turtle_stream(&stream, &src));

  uint64_t covered = 0;
  for (int iteration = 0; iteration < 100000; iteration++) {
    status = wuffs_turtle__decoder__decode_tokens(&dec, &dst, &src,
                                                  g_work_slice_u8);
    while (dst.meta.ri < dst.meta.wi) {
      const wuffs_base__token* token = &tokens[dst.meta.ri++];
      const int64_t major = wuffs_base__token__value_major(token);
      if ((major != 0) && (major != WUFFS_TURTLE__TOKEN_VALUE_MAJOR)) {
        RETURN_FAIL("chunk=%zu cap=%zu: unexpected token major %" PRId64,
                    chunk_size, token_cap, major);
      }
      covered += wuffs_base__token__length(token);
      if (covered > input.len) {
        RETURN_FAIL("chunk=%zu cap=%zu: token coverage overflow", chunk_size,
                    token_cap);
      }
    }

    if (status.repr == wuffs_base__suspension__short_read) {
      if (src.meta.closed) {
        RETURN_FAIL("chunk=%zu cap=%zu: short read on closed source",
                    chunk_size, token_cap);
      }
      CHECK_STRING(refill_turtle_stream(&stream, &src));
      continue;
    }
    if (status.repr == wuffs_base__suspension__short_write) {
      wuffs_base__token_buffer__compact(&dst);
      continue;
    }
    if (want_error) {
      if (status.repr != want_error) {
        RETURN_FAIL("chunk=%zu cap=%zu: have \"%s\", want \"%s\"", chunk_size,
                    token_cap, status.repr, want_error);
      }
      return NULL;
    }
    if (status.repr) {
      RETURN_FAIL("chunk=%zu cap=%zu: have \"%s\", want no error", chunk_size,
                  token_cap, status.repr);
    }
    if (!src.meta.closed || (src.meta.ri != src.meta.wi) ||
        (covered != input.len)) {
      RETURN_FAIL("chunk=%zu cap=%zu: premature EOF: covered=%" PRIu64
                  " input=%zu",
                  chunk_size, token_cap, covered, input.len);
    }
    return NULL;
  }
  RETURN_FAIL("chunk=%zu cap=%zu: iteration limit", chunk_size, token_cap);
}

const char*  //
test_wuffs_turtle_decode_streaming() {
  CHECK_FOCUS(__func__);

  struct {
    turtle_bytes input;
    const char* want_error;
  } test_cases[] = {
      {TURTLE_BYTES(""), NULL},
      {TURTLE_BYTES("\xEF\xBB\xBF# comment\n<s> <p> <o> ."), NULL},
      {TURTLE_BYTES("@prefix ex: <http://example/> .\n"
                    "ex:s ex:p ex:o, true, false, +12, -3.5, .7, 1.e2, 6E-2 ."),
       NULL},
      {TURTLE_BYTES("<s> <p> \"short\\nstring\", \"lang\"@en-1, "
                    "\"typed\"^^<T>, \"\"\"long\"\"\" ."),
       NULL},
      {TURTLE_BYTES("[] <p> [ <q> (<o> [ == <n> ; <r> _:b1 ]) ] ."), NULL},
      {TURTLE_BYTES("@prefix false.ish: <x> .\n"
                    "@prefix true.ish: <x> .\n"
                    "<s> <p> false.ish:o, true.ish:o ."),
       NULL},
      {TURTLE_BYTES("<s> <p> <o>"), wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("<s> <p> \"\\q\" ."),
       wuffs_turtle__error__bad_backslash_escape},
      {TURTLE_BYTES("<s> <p> _:.bad ."), wuffs_turtle__error__bad_input},
      {TURTLE_BYTES("<s> <p> \"\"\"abc\"\"\"\"@en ."),
       wuffs_turtle__error__bad_input},
  };
  const size_t chunk_sizes[] = {1, 2, 3, 5, 7, 16, 31};
  const size_t token_caps[] = {1, 2, 3, 8};

  for (size_t tc = 0; tc < WUFFS_TESTLIB_ARRAY_SIZE(test_cases); tc++) {
    for (size_t c = 0; c < WUFFS_TESTLIB_ARRAY_SIZE(chunk_sizes); c++) {
      for (size_t t = 0; t < WUFFS_TESTLIB_ARRAY_SIZE(token_caps); t++) {
        const char* error = check_turtle_stream(
            test_cases[tc].input, chunk_sizes[c], token_caps[t],
            test_cases[tc].want_error);
        if (error) {
          RETURN_FAIL("tc=%zu: %s", tc, error);
        }
      }
    }
  }
  return NULL;
}

// ---------------- Recursion Depth Tests

static const char*  //
check_turtle_depth(size_t depth, const char* want_error) {
  const size_t input_len = (2 * depth) + 12;
  uint8_t* input = (uint8_t*)malloc(input_len);
  wuffs_base__token* tokens = (wuffs_base__token*)malloc(
      ((2 * depth) + 16) * sizeof(wuffs_base__token));
  if (!input || !tokens) {
    free(input);
    free(tokens);
    RETURN_FAIL("malloc failed");
  }

  size_t pos = 0;
  memcpy(input + pos, "<s> <p> ", 8);
  pos += 8;
  memset(input + pos, '(', depth);
  pos += depth;
  memcpy(input + pos, "<o>", 3);
  pos += 3;
  memset(input + pos, ')', depth);
  pos += depth;
  input[pos++] = '.';
  if (pos != input_len) {
    free(input);
    free(tokens);
    RETURN_FAIL("internal test input length mismatch");
  }

  size_t num_tokens = 0;
  size_t num_src_bytes = 0;
  wuffs_base__status status = decode_closed_turtle(
      (turtle_bytes){input, input_len}, tokens, (2 * depth) + 16, &num_tokens,
      &num_src_bytes);
  if (status.repr != want_error) {
    free(input);
    free(tokens);
    RETURN_FAIL("depth=%zu: have \"%s\", want \"%s\"", depth, status.repr,
                want_error);
  }
  if (!want_error) {
    const char* coverage_error = check_token_coverage(
        (turtle_bytes){input, input_len}, tokens, num_tokens, num_src_bytes);
    if (coverage_error) {
      free(input);
      free(tokens);
      return coverage_error;
    }
  }
  free(input);
  free(tokens);
  return NULL;
}

const char*  //
test_wuffs_turtle_decode_recursion_depth() {
  CHECK_FOCUS(__func__);
  CHECK_STRING(check_turtle_depth(1024, NULL));
  CHECK_STRING(check_turtle_depth(
      1025, wuffs_turtle__error__unsupported_recursion_depth));
  return NULL;
}

// ---------------- Mimic Tests

#ifdef WUFFS_MIMIC

// No mimic tests.

#endif  // WUFFS_MIMIC

// ---------------- Manifest

proc g_tests[] = {

    test_wuffs_turtle_decode_empty_and_incomplete,
    test_wuffs_turtle_decode_interface,
    test_wuffs_turtle_decode_invalid,
    test_wuffs_turtle_decode_long_fragments,
    test_wuffs_turtle_decode_recursion_depth,
    test_wuffs_turtle_decode_streaming,
    test_wuffs_turtle_decode_token_stream,
    test_wuffs_turtle_decode_valid,

#ifdef WUFFS_MIMIC

// No mimic tests.

#endif  // WUFFS_MIMIC

    NULL,
};

proc g_benches[] = {

// No Turtle benches.

#ifdef WUFFS_MIMIC

// No mimic benches.

#endif  // WUFFS_MIMIC

    NULL,
};

int  //
main(int argc, char** argv) {
  g_proc_package_name = "std/turtle";
  return test_main(argc, argv, g_tests, g_benches);
}
