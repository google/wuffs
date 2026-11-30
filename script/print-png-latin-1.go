// Copyright 2021 The Wuffs Authors.
//
// Licensed under the Apache License, Version 2.0 <LICENSE-APACHE or
// https://www.apache.org/licenses/LICENSE-2.0> or the MIT license
// <LICENSE-MIT or https://opensource.org/licenses/MIT>, at your
// option. This file may not be copied, modified, or distributed
// except according to those terms.
//
// SPDX-License-Identifier: Apache-2.0 OR MIT

//go:build ignore
// +build ignore

package main

// print-png-latin-1.go prints the UTF-8 encoding of the std/png Latin-1 table.
//
// Usage: go run print-png-latin-1.go

import (
	"fmt"
	"os"
)

func main() {
	if err := main1(); err != nil {
		os.Stderr.WriteString(err.Error() + "\n")
		os.Exit(1)
	}
}

func main1() error {
	// "Keywords shall contain only printable Latin-1 [ISO_8859-1] characters
	// and spaces; that is, only code points 0x20-7E and 0xA1-FF are allowed...
	// There are also tEXt and zTXt chunks, whose content is restricted to the
	// printable Latin-1 character set plus U+000A LINE FEED (LF)."
	//
	// https://www.w3.org/TR/png-3/#11textinfo
	for r := rune(0); r <= 0xFF; r++ {
		if ((r < 32) && (r != '\n')) || ((127 <= r) && (r < 161)) {
			fmt.Printf(" 0x0000,")
		} else if r < 128 {
			fmt.Printf(" 0x%04X,", r)
		} else {
			s := fmt.Sprintf("%c", r)
			fmt.Printf(" 0x%02X%02X,", s[1], s[0]) // UTF-8 as little-endian uint16.
		}

		if r%8 == 7 {
			fmt.Println()
		}
	}
	return nil
}
