/*
	Copyright 2026 Lindboard

	This file is part of the VESC firmware.

	The VESC firmware is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    The VESC firmware is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
    */

#ifndef MAIN_LISP_RESCUE_H_
#define MAIN_LISP_RESCUE_H_

#include <stdint.h>
#include <stdbool.h>

// A rescue Lisp package (.lpkg) can be built into the firmware with the
// HW_RESCUE_LPKG environment variable. It runs instead of the stored Lisp when
// that was written under another firmware, so typically between a firmware
// and a Lisp update, when the old Lisp may not work on the new firmware.

typedef enum {
	LISP_RESCUE_NONE = 0, // Run the stored Lisp.
	LISP_RESCUE_STALE,     // The stored Lisp was written under another firmware.
	LISP_RESCUE_REQUESTED, // The stored Lisp asked for the rescue, (lisp-rescue).
	LISP_RESCUE_MISSING,   // No valid Lisp is stored.
} lisp_rescue_reason;

// Why the rescue should run now, or LISP_RESCUE_NONE.
lisp_rescue_reason lisp_rescue_check(void);

// The embedded package, as stored in the Lisp partition: a 4-byte length, a
// CRC, flags, then the program. NULL without a rescue. size is its length in
// bytes.
const uint8_t *lisp_rescue_package(uint32_t *size);

// The Lisp partition was erased for new Lisp, written under this firmware.
void lisp_rescue_lisp_erased(void);

void lisp_rescue_load_extensions(lisp_rescue_reason running);

#endif /* MAIN_LISP_RESCUE_H_ */
