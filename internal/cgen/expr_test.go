// Copyright 2026 The Wuffs Authors.
//
// Licensed under the Apache License, Version 2.0 <LICENSE-APACHE or
// https://www.apache.org/licenses/LICENSE-2.0> or the MIT license
// <LICENSE-MIT or https://opensource.org/licenses/MIT>, at your
// option. This file may not be copied, modified, or distributed
// except according to those terms.
//
// SPDX-License-Identifier: Apache-2.0 OR MIT

package cgen

import (
	"strings"
	"testing"

	a "github.com/google/wuffs/lang/ast"
	"github.com/google/wuffs/lang/check"
	"github.com/google/wuffs/lang/parse"
	t "github.com/google/wuffs/lang/token"
)

func generateForTest(tt *testing.T, src string) string {
	tt.Helper()
	tm := &t.Map{}
	tokens, _, err := t.Tokenize(tm, "test.wuffs", []byte(src))
	if err != nil {
		tt.Fatal(err)
	}
	file, err := parse.Parse(tm, "test.wuffs", tokens, nil)
	if err != nil {
		tt.Fatal(err)
	}
	if _, err := check.Check(tm, []*a.File{file}, nil); err != nil {
		tt.Fatal(err)
	}
	g := &gen{
		PKGPREFIX: "WUFFS_TEST__",
		PKGNAME:   "TEST",
		pkgPrefix: "wuffs_test__",
		pkgName:   "test",
		tm:        tm,
		files:     []*a.File{file},
	}
	out, err := g.generate()
	if err != nil {
		tt.Fatal(err)
	}
	return string(out)
}

func TestTildeModStarU16Promotion(tt *testing.T) {
	src := `pub struct foo?(
	v : base.u16,
)

pub func foo.bar!(x: base.u16, y: base.u16) base.u16 {
	return args.x ~mod* args.y
}

pub func foo.baz!(y: base.u16) {
	this.v = 65535
	this.v ~mod*= args.y
}
`
	out := generateForTest(tt, src)
	for _, want := range []string{
		"return ((uint16_t)((uint32_t)(a_x) * (uint32_t)(a_y)));",
		"self->private_impl.f_v *= (uint32_t)(a_y);",
	} {
		if !strings.Contains(out, want) {
			tt.Errorf("generated C does not contain %q\n%s", want, out)
		}
	}
}

func TestTildeModStarWideTypesUnchanged(tt *testing.T) {
	src := `pub struct foo?()

pub func foo.bar!(x: base.u32, y: base.u32) base.u32 {
	return args.x ~mod* args.y
}
`
	out := generateForTest(tt, src)
	want := "return ((uint32_t)(a_x * a_y));"
	if !strings.Contains(out, want) {
		tt.Errorf("generated C does not contain %q\n%s", want, out)
	}
}
