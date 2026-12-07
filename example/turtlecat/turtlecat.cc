// Copyright 2026 The Wuffs Authors.
//
// Licensed under the Apache License, Version 2.0 <LICENSE-APACHE or
// https://www.apache.org/licenses/LICENSE-2.0> or the MIT license
// <LICENSE-MIT or https://opensource.org/licenses/MIT>, at your
// option. This file may not be copied, modified, or distributed
// except according to those terms.
//
// SPDX-License-Identifier: Apache-2.0 OR MIT

// turtlecat converts Turtle to N-Triples. The Wuffs decoder checks and tokenizes
// the Turtle grammar. This example adds the allocating, application-level RDF
// semantics: namespace expansion, URI resolution, term construction and output.

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#define WUFFS_IMPLEMENTATION
#define WUFFS_CONFIG__MODULES
#define WUFFS_CONFIG__MODULE__BASE
#define WUFFS_CONFIG__MODULE__TURTLE
#ifndef WUFFS_TURTLECAT_IMPLEMENTATION_HEADER
#define WUFFS_TURTLECAT_IMPLEMENTATION_HEADER \
  "../../release/c/wuffs-unsupported-snapshot.c"
#endif
#include WUFFS_TURTLECAT_IMPLEMENTATION_HEADER

namespace {

using std::string;

constexpr uint32_t MAJOR = WUFFS_TURTLE__TOKEN_VALUE_MAJOR;
constexpr uint32_t IRI = WUFFS_TURTLE__TOKEN_VALUE_MINOR__IRI;
constexpr uint32_t PNAME = WUFFS_TURTLE__TOKEN_VALUE_MINOR__PNAME;
constexpr uint32_t PREFIX_NAME = WUFFS_TURTLE__TOKEN_VALUE_MINOR__PREFIX_NAME;
constexpr uint32_t BLANK_LABEL = WUFFS_TURTLE__TOKEN_VALUE_MINOR__BLANK_NODE_LABEL;
constexpr uint32_t STRING = WUFFS_TURTLE__TOKEN_VALUE_MINOR__STRING;
constexpr uint32_t LANGTAG = WUFFS_TURTLE__TOKEN_VALUE_MINOR__LANGTAG;
constexpr uint32_t INTEGER = WUFFS_TURTLE__TOKEN_VALUE_MINOR__INTEGER;
constexpr uint32_t DECIMAL = WUFFS_TURTLE__TOKEN_VALUE_MINOR__DECIMAL;
constexpr uint32_t DOUBLE = WUFFS_TURTLE__TOKEN_VALUE_MINOR__DOUBLE;
constexpr uint32_t BOOLEAN = WUFFS_TURTLE__TOKEN_VALUE_MINOR__BOOLEAN;
constexpr uint32_t DIRECTIVE_PREFIX = WUFFS_TURTLE__TOKEN_VALUE_MINOR__DIRECTIVE_PREFIX;
constexpr uint32_t DIRECTIVE_BASE = WUFFS_TURTLE__TOKEN_VALUE_MINOR__DIRECTIVE_BASE;
constexpr uint32_t VERB_A = WUFFS_TURTLE__TOKEN_VALUE_MINOR__VERB_A;
constexpr uint32_t DOT = WUFFS_TURTLE__TOKEN_VALUE_MINOR__DOT;
constexpr uint32_t SEMICOLON = WUFFS_TURTLE__TOKEN_VALUE_MINOR__SEMICOLON;
constexpr uint32_t COMMA = WUFFS_TURTLE__TOKEN_VALUE_MINOR__COMMA;
constexpr uint32_t OPEN_BNODE = WUFFS_TURTLE__TOKEN_VALUE_MINOR__OPEN_BNODE;
constexpr uint32_t CLOSE_BNODE = WUFFS_TURTLE__TOKEN_VALUE_MINOR__CLOSE_BNODE;
constexpr uint32_t OPEN_COLLECTION = WUFFS_TURTLE__TOKEN_VALUE_MINOR__OPEN_COLLECTION;
constexpr uint32_t CLOSE_COLLECTION = WUFFS_TURTLE__TOKEN_VALUE_MINOR__CLOSE_COLLECTION;
constexpr uint32_t DATATYPE = WUFFS_TURTLE__TOKEN_VALUE_MINOR__DATATYPE;
constexpr uint32_t ANON_NAME = WUFFS_TURTLE__TOKEN_VALUE_MINOR__ANON_NAME;

const string RDF = "http://www.w3.org/1999/02/22-rdf-syntax-ns#";
const string XSD = "http://www.w3.org/2001/XMLSchema#";

struct Token {
  uint32_t minor = 0;
  string text;
};

struct ParseError : std::runtime_error {
  explicit ParseError(const string& message) : std::runtime_error(message) {}
};

[[noreturn]] void fail(const string& message) {
  throw ParseError(message);
}

int hex_digit(unsigned char c) {
  if ((c >= '0') && (c <= '9')) {
    return c - '0';
  }
  if ((c >= 'A') && (c <= 'F')) {
    return c - 'A' + 10;
  }
  if ((c >= 'a') && (c <= 'f')) {
    return c - 'a' + 10;
  }
  return -1;
}

void append_utf8(string* out, uint32_t cp) {
  if ((cp > 0x10FFFF) || ((cp >= 0xD800) && (cp <= 0xDFFF))) {
    fail("Unicode escape is not a scalar value");
  }
  if (cp <= 0x7F) {
    out->push_back(static_cast<char>(cp));
  } else if (cp <= 0x7FF) {
    out->push_back(static_cast<char>(0xC0 | (cp >> 6)));
    out->push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp <= 0xFFFF) {
    out->push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out->push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out->push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out->push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out->push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out->push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out->push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

uint32_t read_uchar_escape(const string& text, size_t* position) {
  const size_t i = *position;
  if ((i + 2 > text.size()) || (text[i] != '\\') ||
      ((text[i + 1] != 'u') && (text[i + 1] != 'U'))) {
    fail("invalid Unicode escape");
  }
  const size_t digits = (text[i + 1] == 'u') ? 4 : 8;
  if (i + 2 + digits > text.size()) {
    fail("truncated Unicode escape");
  }
  uint32_t cp = 0;
  for (size_t j = 0; j < digits; ++j) {
    const int h = hex_digit(static_cast<unsigned char>(text[i + 2 + j]));
    if (h < 0) {
      fail("invalid Unicode escape");
    }
    cp = (cp << 4) | static_cast<uint32_t>(h);
  }
  *position += 2 + digits;
  return cp;
}

bool decode_utf8(const string& text, size_t* position, uint32_t* cp) {
  const size_t i = *position;
  if (i >= text.size()) {
    return false;
  }
  const auto c0 = static_cast<unsigned char>(text[i]);
  if (c0 < 0x80) {
    *cp = c0;
    *position += 1;
    return true;
  }
  size_t n = 0;
  uint32_t value = 0;
  if ((c0 >= 0xC2) && (c0 <= 0xDF)) {
    n = 2;
    value = c0 & 0x1F;
  } else if ((c0 >= 0xE0) && (c0 <= 0xEF)) {
    n = 3;
    value = c0 & 0x0F;
  } else if ((c0 >= 0xF0) && (c0 <= 0xF4)) {
    n = 4;
    value = c0 & 0x07;
  } else {
    fail("invalid UTF-8 in decoded term");
  }
  if (i + n > text.size()) {
    fail("truncated UTF-8 in decoded term");
  }
  for (size_t j = 1; j < n; ++j) {
    const auto c = static_cast<unsigned char>(text[i + j]);
    if ((c & 0xC0) != 0x80) {
      fail("invalid UTF-8 continuation in decoded term");
    }
    value = (value << 6) | (c & 0x3F);
  }
  if (((n == 3) && (value < 0x800)) || ((n == 4) && (value < 0x10000)) ||
      (value > 0x10FFFF) || ((value >= 0xD800) && (value <= 0xDFFF))) {
    fail("invalid UTF-8 scalar value");
  }
  *cp = value;
  *position += n;
  return true;
}

void append_uchar_escape(string* out, uint32_t cp) {
  static constexpr char HEX[] = "0123456789ABCDEF";
  const int digits = (cp <= 0xFFFF) ? 4 : 8;
  out->append((digits == 4) ? "\\u" : "\\U");
  for (int shift = (digits - 1) * 4; shift >= 0; shift -= 4) {
    out->push_back(HEX[(cp >> shift) & 0xF]);
  }
}

string escape_iri(const string& iri) {
  string out;
  size_t position = 0;
  uint32_t cp = 0;
  while (decode_utf8(iri, &position, &cp)) {
    const bool ascii_safe =
        (cp >= 0x21) && (cp <= 0x7E) && (cp != '"') && (cp != '<') &&
        (cp != '>') && (cp != '\\') && (cp != '^') && (cp != '`') &&
        (cp != '{') && (cp != '|') && (cp != '}');
    if (ascii_safe) {
      out.push_back(static_cast<char>(cp));
    } else {
      append_uchar_escape(&out, cp);
    }
  }
  return out;
}

string escape_literal(const string& literal) {
  string out;
  size_t position = 0;
  uint32_t cp = 0;
  while (decode_utf8(literal, &position, &cp)) {
    switch (cp) {
      case '\\': out.append("\\\\"); continue;
      case '"': out.append("\\\""); continue;
      case '\n': out.append("\\n"); continue;
      case '\r': out.append("\\r"); continue;
      case '\t': out.append("\\t"); continue;
      default: break;
    }
    if ((cp >= 0x20) && (cp <= 0x7E)) {
      out.push_back(static_cast<char>(cp));
    } else {
      append_uchar_escape(&out, cp);
    }
  }
  return out;
}

struct Uri {
  string scheme;
  string authority;
  string path;
  string query;
  string fragment;
  bool has_authority = false;
  bool has_query = false;
  bool has_fragment = false;
};

bool valid_scheme(const string& text, size_t* colon) {
  if (text.empty() || !std::isalpha(static_cast<unsigned char>(text[0]))) {
    return false;
  }
  for (size_t i = 1; i < text.size(); ++i) {
    const unsigned char c = text[i];
    if (c == ':') {
      *colon = i;
      return true;
    }
    if (c == '/' || c == '?' || c == '#') {
      return false;
    }
    if (!std::isalnum(c) && (c != '+') && (c != '-') && (c != '.')) {
      return false;
    }
  }
  return false;
}

Uri parse_uri(const string& text) {
  Uri uri;
  size_t position = 0;
  size_t colon = 0;
  if (valid_scheme(text, &colon)) {
    uri.scheme = text.substr(0, colon);
    position = colon + 1;
  }
  if ((position + 1 < text.size()) && (text[position] == '/') &&
      (text[position + 1] == '/')) {
    uri.has_authority = true;
    position += 2;
    const size_t start = position;
    while ((position < text.size()) && (text[position] != '/') &&
           (text[position] != '?') && (text[position] != '#')) {
      ++position;
    }
    uri.authority = text.substr(start, position - start);
  }
  const size_t path_start = position;
  while ((position < text.size()) && (text[position] != '?') &&
         (text[position] != '#')) {
    ++position;
  }
  uri.path = text.substr(path_start, position - path_start);
  if ((position < text.size()) && (text[position] == '?')) {
    uri.has_query = true;
    const size_t start = ++position;
    while ((position < text.size()) && (text[position] != '#')) {
      ++position;
    }
    uri.query = text.substr(start, position - start);
  }
  if ((position < text.size()) && (text[position] == '#')) {
    uri.has_fragment = true;
    uri.fragment = text.substr(position + 1);
  }
  return uri;
}

string serialize_uri(const Uri& uri) {
  string out;
  if (!uri.scheme.empty()) {
    out.append(uri.scheme).push_back(':');
  }
  if (uri.has_authority) {
    out.append("//").append(uri.authority);
    if (!uri.path.empty() && (uri.path[0] != '/') &&
        (uri.authority.empty() || (uri.authority.back() != '/'))) {
      out.push_back('/');
    }
  }
  out.append(uri.path);
  if (uri.has_query) {
    out.push_back('?');
    out.append(uri.query);
  }
  if (uri.has_fragment) {
    out.push_back('#');
    out.append(uri.fragment);
  }
  return out;
}

// Match Serd's deliberately limited RFC 3986 path handling: leading dot
// segments are resolved, but dot segments later in a relative path are kept.
string remove_leading_dot_segments(const string& path, size_t* up) {
  size_t i = 0;
  *up = 0;
  while (i < path.size()) {
    const string rest = path.substr(i);
    if (rest == ".") {
      i += 1;
    } else if (rest == "..") {
      ++*up;
      i += 2;
    } else if ((rest.compare(0, 2, "./") == 0) ||
               (rest.compare(0, 3, "/./") == 0)) {
      i += 2;
    } else if ((rest.compare(0, 3, "../") == 0) ||
               (rest.compare(0, 4, "/../") == 0)) {
      ++*up;
      i += 3;
    } else {
      break;
    }
  }
  return path.substr(i);
}

string merge_paths(const string& base_path, const string& reference_path) {
  size_t up = 0;
  const string suffix = remove_leading_dot_segments(reference_path, &up);
  if (base_path.empty()) {
    return suffix;
  }
  size_t cut = base_path.size();
  size_t search = base_path.size();
  for (size_t n = 0; n <= up; ++n) {
    if (search == 0) {
      break;
    }
    const size_t slash = base_path.rfind('/', search - 1);
    cut = (slash == string::npos) ? 0 : slash + 1;
    search = (slash == string::npos) ? 0 : slash;
  }
  return base_path.substr(0, cut) + suffix;
}

string resolve_uri(const string& reference, const string& base_string) {
  if (reference.empty()) {
    return base_string;
  }
  const Uri r = parse_uri(reference);
  const Uri base = parse_uri(base_string);
  if (base.scheme.empty() || !r.scheme.empty()) {
    return reference;
  }
  Uri t;
  t.scheme = base.scheme;
  t.fragment = r.fragment;
  t.has_fragment = r.has_fragment;
  if (r.has_authority) {
    t.has_authority = true;
    t.authority = r.authority;
    t.path = r.path;
    t.query = r.query;
    t.has_query = r.has_query;
  } else {
    t.has_authority = base.has_authority;
    t.authority = base.authority;
    if (r.path.empty()) {
      t.path = base.path;
      t.query = r.has_query ? r.query : base.query;
      t.has_query = r.has_query || base.has_query;
    } else {
      t.path = merge_paths(r.path[0] == '/' ? string() : base.path, r.path);
      t.query = r.query;
      t.has_query = r.has_query;
    }
  }
  return serialize_uri(t);
}

string decode_iriref(const string& lexical) {
  if ((lexical.size() < 2) || (lexical.front() != '<') ||
      (lexical.back() != '>')) {
    fail("invalid IRI token");
  }
  string out;
  for (size_t i = 1; i + 1 < lexical.size();) {
    if (lexical[i] == '\\') {
      const uint32_t cp = read_uchar_escape(lexical, &i);
      if ((cp == ' ') || (cp == '<') || (cp == '>')) {
        fail("invalid escaped IRI character");
      }
      append_utf8(&out, cp);
    } else {
      out.push_back(lexical[i++]);
    }
  }
  return out;
}

string decode_string(const string& lexical) {
  if (lexical.size() < 2) {
    fail("invalid string token");
  }
  const char quote = lexical[0];
  const bool long_string = (lexical.size() >= 6) && (lexical[1] == quote) &&
                           (lexical[2] == quote);
  const size_t delimiter = long_string ? 3 : 1;
  if ((lexical.size() < 2 * delimiter) ||
      (lexical.compare(lexical.size() - delimiter, delimiter,
                       string(delimiter, quote)) != 0)) {
    fail("unterminated string token");
  }
  string out;
  const size_t end = lexical.size() - delimiter;
  for (size_t i = delimiter; i < end;) {
    if (lexical[i] != '\\') {
      out.push_back(lexical[i++]);
      continue;
    }
    if ((i + 1 < end) && ((lexical[i + 1] == 'u') || (lexical[i + 1] == 'U'))) {
      append_utf8(&out, read_uchar_escape(lexical, &i));
      continue;
    }
    if (++i >= end) {
      fail("truncated string escape");
    }
    const char escaped = lexical[i++];
    switch (escaped) {
      case 't': out.push_back('\t'); break;
      case 'b': out.push_back('\b'); break;
      case 'n': out.push_back('\n'); break;
      case 'r': out.push_back('\r'); break;
      case 'f': out.push_back('\f'); break;
      case '\\': out.push_back('\\'); break;
      case '"': out.push_back('"'); break;
      case '\'': out.push_back('\''); break;
      default: fail("invalid string escape");
    }
  }
  return out;
}

struct Term {
  enum class Kind { Iri, Blank, Literal } kind = Kind::Iri;
  string value;
  string language;
  string datatype;

  static Term iri(string value) {
    Term term;
    term.kind = Kind::Iri;
    term.value = std::move(value);
    return term;
  }
  static Term blank(string value) {
    Term term;
    term.kind = Kind::Blank;
    term.value = std::move(value);
    return term;
  }
  static Term literal(string value, string language = string(),
                      string datatype = string()) {
    Term term;
    term.kind = Kind::Literal;
    term.value = std::move(value);
    term.language = std::move(language);
    term.datatype = std::move(datatype);
    return term;
  }
};

class Parser {
 public:
  Parser(std::vector<Token> tokens, string base, std::ostream* output)
      : tokens_(std::move(tokens)), base_(std::move(base)), output_(output) {}

  void parse_document() {
    while (position_ < tokens_.size()) {
      if (peek(DIRECTIVE_PREFIX)) {
        parse_prefix();
      } else if (peek(DIRECTIVE_BASE)) {
        parse_base();
      } else {
        Term subject = parse_node(nullptr, nullptr);
        if (peek(DOT)) {
          ++position_;
          continue;
        }
        parse_predicate_list(subject, false);
        take(DOT);
      }
    }
  }

 private:
  const Token& take(uint32_t minor) {
    if (position_ >= tokens_.size()) {
      fail("unexpected end of token stream");
    }
    const Token& token = tokens_[position_++];
    if (token.minor != minor) {
      fail("unexpected Turtle token");
    }
    return token;
  }

  bool peek(uint32_t minor) const {
    return (position_ < tokens_.size()) && (tokens_[position_].minor == minor);
  }

  Term rdf(const char* local) const { return Term::iri(RDF + local); }
  Term xsd(const char* local) const { return Term::iri(XSD + local); }

  string expand_pname(const string& lexical) {
    const size_t colon = lexical.find(':');
    if (colon == string::npos) {
      fail("prefixed name has no colon");
    }
    const auto found = prefixes_.find(lexical.substr(0, colon));
    if (found == prefixes_.end()) {
      fail("undefined namespace prefix '" + lexical.substr(0, colon) + "'");
    }
    string local;
    for (size_t i = colon + 1; i < lexical.size(); ++i) {
      if (lexical[i] == '\\') {
        if (++i >= lexical.size()) {
          fail("truncated local-name escape");
        }
      }
      local.push_back(lexical[i]);
    }
    return found->second + local;
  }

  Term parse_iri_term() {
    if (peek(IRI)) {
      return Term::iri(resolve_uri(decode_iriref(take(IRI).text), base_));
    }
    if (peek(PNAME)) {
      return Term::iri(expand_pname(take(PNAME).text));
    }
    fail("expected IRI");
  }

  Term new_blank() { return Term::blank("b" + std::to_string(next_blank_++)); }

  Term labeled_blank(const string& lexical) {
    if ((lexical.size() < 3) || (lexical.compare(0, 2, "_:") != 0)) {
      fail("invalid blank-node label");
    }
    string label = lexical.substr(2);
    if ((label.size() >= 2) && std::isdigit(static_cast<unsigned char>(label[1]))) {
      if (label[0] == 'b') {
        label[0] = 'B';
        seen_generated_label_ = true;
      } else if (seen_generated_label_ && (label[0] == 'B')) {
        fail("found both 'b' and 'B' blank IDs");
      }
    }
    return Term::blank(std::move(label));
  }

  void emit(const Term& subject, const Term& predicate, const Term& object) {
    write_term(subject);
    output_->put(' ');
    write_term(predicate);
    output_->put(' ');
    write_term(object);
    (*output_) << " .\n";
    if (!*output_) {
      fail("write error");
    }
  }

  void write_term(const Term& term) {
    switch (term.kind) {
      case Term::Kind::Iri:
        output_->put('<');
        {
          const string escaped = escape_iri(term.value);
          output_->write(escaped.data(), static_cast<std::streamsize>(escaped.size()));
        }
        output_->put('>');
        return;
      case Term::Kind::Blank:
        (*output_) << "_:" << term.value;
        return;
      case Term::Kind::Literal:
        output_->put('"');
        {
          const string escaped = escape_literal(term.value);
          output_->write(escaped.data(), static_cast<std::streamsize>(escaped.size()));
        }
        output_->put('"');
        if (!term.language.empty()) {
          output_->put('@');
          (*output_) << term.language;
        } else if (!term.datatype.empty()) {
          (*output_) << "^^<" << escape_iri(term.datatype) << '>';
        }
        return;
    }
  }

  void parse_prefix() {
    const string directive = take(DIRECTIVE_PREFIX).text;
    string name = take(PREFIX_NAME).text;
    if (name.empty() || (name.back() != ':')) {
      fail("invalid prefix declaration");
    }
    name.pop_back();
    const Term uri = parse_iri_term();
    if (!directive.empty() && (directive[0] == '@')) {
      take(DOT);
    }
    prefixes_[name] = uri.value;
  }

  void parse_base() {
    const string directive = take(DIRECTIVE_BASE).text;
    const Term uri = parse_iri_term();
    if (!directive.empty() && (directive[0] == '@')) {
      take(DOT);
    }
    base_ = uri.value;
  }

  Term parse_verb() {
    if (peek(VERB_A)) {
      take(VERB_A);
      return rdf("type");
    }
    return parse_iri_term();
  }

  void parse_predicate_list(const Term& subject, bool in_blank) {
    while (position_ < tokens_.size()) {
      if ((in_blank && peek(CLOSE_BNODE)) || (!in_blank && peek(DOT))) {
        return;
      }
      const Term predicate = parse_verb();
      while (true) {
        (void)parse_node(&subject, &predicate);
        if (!peek(COMMA)) {
          break;
        }
        take(COMMA);
      }
      if (!peek(SEMICOLON)) {
        return;
      }
      while (peek(SEMICOLON)) {
        take(SEMICOLON);
      }
    }
  }

  Term parse_node(const Term* outer_subject, const Term* outer_predicate) {
    const bool object = outer_subject != nullptr;
    auto finish_simple = [&](Term term) {
      if (object) {
        emit(*outer_subject, *outer_predicate, term);
      }
      return term;
    };

    if (peek(IRI) || peek(PNAME)) {
      return finish_simple(parse_iri_term());
    }
    if (peek(BLANK_LABEL)) {
      return finish_simple(labeled_blank(take(BLANK_LABEL).text));
    }
    if (peek(STRING)) {
      string value = decode_string(take(STRING).text);
      string language;
      string datatype;
      if (peek(LANGTAG)) {
        language = take(LANGTAG).text;
        if (!language.empty() && (language[0] == '@')) {
          language.erase(language.begin());
        }
      } else if (peek(DATATYPE)) {
        take(DATATYPE);
        datatype = parse_iri_term().value;
      }
      return finish_simple(Term::literal(std::move(value), std::move(language),
                                         std::move(datatype)));
    }
    if (peek(INTEGER) || peek(DECIMAL) || peek(DOUBLE) || peek(BOOLEAN)) {
      const uint32_t minor = tokens_[position_].minor;
      const string lexical = tokens_[position_++].text;
      const char* type = (minor == INTEGER) ? "integer"
                         : (minor == DECIMAL) ? "decimal"
                         : (minor == DOUBLE) ? "double" : "boolean";
      if (!object) {
        fail("literal cannot be a subject");
      }
      return finish_simple(Term::literal(lexical, string(), XSD + type));
    }
    if (peek(OPEN_BNODE)) {
      take(OPEN_BNODE);
      Term blank;
      bool named = false;
      if (peek(ANON_NAME)) {
        take(ANON_NAME);
        blank = parse_iri_term();
        take(SEMICOLON);
        named = true;
      } else {
        blank = new_blank();
      }
      if (object) {
        emit(*outer_subject, *outer_predicate, blank);
      }
      if (named || !peek(CLOSE_BNODE)) {
        parse_predicate_list(blank, true);
      }
      take(CLOSE_BNODE);
      return blank;
    }
    if (peek(OPEN_COLLECTION)) {
      take(OPEN_COLLECTION);
      if (peek(CLOSE_COLLECTION)) {
        take(CLOSE_COLLECTION);
        return finish_simple(rdf("nil"));
      }
      const Term head = new_blank();
      if (object) {
        emit(*outer_subject, *outer_predicate, head);
      }
      Term cell = head;
      const Term first = rdf("first");
      while (!peek(CLOSE_COLLECTION)) {
        (void)parse_node(&cell, &first);
        Term rest = peek(CLOSE_COLLECTION) ? rdf("nil") : new_blank();
        emit(cell, rdf("rest"), rest);
        cell = std::move(rest);
      }
      take(CLOSE_COLLECTION);
      return head;
    }
    fail("expected RDF term");
  }

  std::vector<Token> tokens_;
  size_t position_ = 0;
  string base_;
  std::ostream* output_;
  std::unordered_map<string, string> prefixes_;
  uint32_t next_blank_ = 1;
  bool seen_generated_label_ = false;
};

std::vector<Token> decode(const std::vector<uint8_t>& input) {
  wuffs_turtle__decoder decoder;
  wuffs_base__status status = wuffs_turtle__decoder__initialize(
      &decoder, sizeof(decoder), WUFFS_VERSION, 0);
  if (!wuffs_base__status__is_ok(&status)) {
    fail(status.repr);
  }

  wuffs_base__io_buffer src = wuffs_base__slice_u8__reader(
      wuffs_base__make_slice_u8(const_cast<uint8_t*>(input.data()), input.size()),
      true);
  wuffs_base__token token_array[64];
  wuffs_base__token_buffer dst = wuffs_base__slice_token__writer(
      wuffs_base__make_slice_token(token_array, 64));

  std::vector<Token> result;
  Token pending;
  bool have_pending = false;
  size_t source_position = 0;
  for (size_t iteration = 0; iteration < 10000000; ++iteration) {
    status = wuffs_turtle__decoder__decode_tokens(
        &decoder, &dst, &src, wuffs_base__make_slice_u8(nullptr, 0));
    while (dst.meta.ri < dst.meta.wi) {
      const wuffs_base__token token = token_array[dst.meta.ri++];
      const uint64_t length = wuffs_base__token__length(&token);
      if ((length > input.size()) || (source_position + length > input.size())) {
        fail("decoder token exceeds input");
      }
      const uint32_t major =
          static_cast<uint32_t>(wuffs_base__token__value_major(&token));
      const uint32_t minor =
          static_cast<uint32_t>(wuffs_base__token__value_minor(&token));
      if (major == MAJOR) {
        if (minor <= BOOLEAN) {
          if (!have_pending) {
            pending = Token();
            pending.minor = minor;
            have_pending = true;
          }
          pending.text.append(reinterpret_cast<const char*>(input.data() + source_position),
                              static_cast<size_t>(length));
          pending.minor = minor;
          if (!wuffs_base__token__continued(&token)) {
            result.push_back(std::move(pending));
            pending = Token();
            have_pending = false;
          }
        } else {
          if (have_pending) {
            fail("unterminated decoder token fragment");
          }
          Token complete;
          complete.minor = minor;
          complete.text.assign(
              reinterpret_cast<const char*>(input.data() + source_position),
              static_cast<size_t>(length));
          result.push_back(std::move(complete));
        }
      }
      source_position += static_cast<size_t>(length);
    }

    if (wuffs_base__status__is_ok(&status)) {
      if (have_pending || (source_position != input.size())) {
        fail("incomplete Turtle token stream: pending=" +
             std::to_string(have_pending) + " covered=" +
             std::to_string(source_position) + " input=" +
             std::to_string(input.size()));
      }
      return result;
    }
    if (status.repr == wuffs_base__suspension__short_write) {
      wuffs_base__token_buffer__compact(&dst);
      continue;
    }
    if (status.repr == wuffs_base__suspension__short_read) {
      fail("unexpected short read on closed Turtle input");
    }
    fail(status.repr ? status.repr : "Turtle decoding failed");
  }
  fail("Turtle decoder iteration limit exceeded");
}

string read_input(const char* path) {
  if (string(path) == "-") {
    return string(std::istreambuf_iterator<char>(std::cin),
                  std::istreambuf_iterator<char>());
  }
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    fail(string("failed to open input file: ") + path);
  }
  return string(std::istreambuf_iterator<char>(input),
                std::istreambuf_iterator<char>());
}

int usage(const char* program) {
  std::cerr << "Usage: " << program << " [-o ntriples] INPUT [BASE_URI]\n";
  return 1;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    const char* input_path = nullptr;
    const char* base = nullptr;
    for (int i = 1; i < argc; ++i) {
      const string argument = argv[i];
      if (argument == "-o") {
        if ((++i >= argc) || (string(argv[i]) != "ntriples")) {
          std::cerr << "turtlecat: only N-Triples output is supported\n";
          return 1;
        }
      } else if ((argument == "-q") || (argument == "-e") ||
                 (argument == "-a") || (argument == "-b")) {
        // Compatibility flags do not change this example's N-Triples output.
      } else if ((argument == "-h") || (argument == "--help")) {
        std::cout << "Usage: " << argv[0] << " [-o ntriples] INPUT [BASE_URI]\n";
        return 0;
      } else if (!argument.empty() && (argument[0] == '-') && (argument != "-")) {
        std::cerr << "turtlecat: unsupported option: " << argument << '\n';
        return usage(argv[0]);
      } else if (!input_path) {
        input_path = argv[i];
      } else if (!base) {
        base = argv[i];
      } else {
        return usage(argv[0]);
      }
    }
    if (!input_path) {
      return usage(argv[0]);
    }

    const string contents = read_input(input_path);
    const std::vector<uint8_t> bytes(contents.begin(), contents.end());
    Parser parser(decode(bytes), base ? base : "", &std::cout);
    parser.parse_document();
    std::cout.flush();
    if (!std::cout) {
      fail("write error");
    }
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "turtlecat: " << error.what() << '\n';
    return 1;
  }
}
