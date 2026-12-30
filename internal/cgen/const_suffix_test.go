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

func generateConstSuffixTest(tt *testing.T, src string) string {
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

func TestSignedConstantSuffix(tt *testing.T) {
	src := `pub struct foo?(
	a : array[1] base.u8,
)

pub func foo.guard!(x: base.i32[-1000 ..= 0]) {
	if args.x >= 0 {
		this.a[args.x] = 42
	}
}

pub func foo.sub!(x: base.i32[0 ..= 10]) base.i64 {
	return (args.x - 1) as base.i64
}

pub func foo.assoc!(x: base.i32[-100 ..= 100]) base.i32 {
	return args.x + 1 + 2
}

pub func foo.unsigned!(x: base.u32) base.u32 {
	return args.x ~mod* 0x8000_0000
}

pub func foo.left!(x: base.i32[-10 ..= 10]) {
	if 0 <= args.x {
		this.a[0] = 1
	}
}

pub func foo.ucmp!(x: base.u32) {
	if args.x < 0x8000_0000 {
		this.a[0] = 1
	}
}

pub func foo.mirror!(x: base.u32) {
	if args.x > -1 {
		this.a[0] = 42
	}
}

pub func foo.mirror_false!(x: base.u32) {
	if args.x < -1 {
		this.a[0] = 43
	}
}
`
	out := generateConstSuffixTest(tt, src)
	for _, want := range []string{
		"if (a_x >= 0) {",
		"return ((int64_t)((a_x - 1)));",
		"return (a_x + 1 + 2);",
		"return ((uint32_t)(a_x * 2147483648u));",
		"if (0 <= a_x) {",
		"if (a_x < 2147483648u) {",
		"if (true) {",
		"if (false) {",
	} {
		if !strings.Contains(out, want) {
			tt.Errorf("generated C does not contain %q\n%s", want, out)
		}
	}
	for _, unwanted := range []string{
		"if (a_x >= 0u) {",
		"a_x - 1u",
		"a_x + 1u",
	} {
		if strings.Contains(out, unwanted) {
			tt.Errorf("generated C unexpectedly contains %q\n%s", unwanted, out)
		}
	}
}
