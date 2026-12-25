// Copyright 2026 The Wuffs Authors.
//
// Licensed under the Apache License, Version 2.0 <LICENSE-APACHE or
// https://www.apache.org/licenses/LICENSE-2.0> or the MIT license
// <LICENSE-MIT or https://opensource.org/licenses/MIT>, at your
// option. This file may not be copied, modified, or distributed
// except according to those terms.
//
// SPDX-License-Identifier: Apache-2.0 OR MIT

package main

import (
	"os"
	"path/filepath"
	"testing"
)

func TestMultipleDirectories(tt *testing.T) {
	const src = "pri func f() {\nreturn ok\n}\n"
	const want = "pri func f() {\n    return ok\n}\n"

	dir0, dir1 := tt.TempDir(), tt.TempDir()
	for _, dir := range []string{dir0, dir1} {
		if err := os.WriteFile(filepath.Join(dir, "x.wuffs"), []byte(src), 0644); err != nil {
			tt.Fatalf("WriteFile: %v", err)
		}
	}

	defer func(args []string) { os.Args = args }(os.Args)
	os.Args = []string{"wuffsfmt", "-w", dir0, dir1}
	if err := main1(); err != nil {
		tt.Fatalf("main1: %v", err)
	}

	for i, dir := range []string{dir0, dir1} {
		if got, err := os.ReadFile(filepath.Join(dir, "x.wuffs")); err != nil {
			tt.Fatalf("i=%d: ReadFile: %v", i, err)
		} else if string(got) != want {
			tt.Fatalf("i=%d: got %q, want %q", i, got, want)
		}
	}
}
