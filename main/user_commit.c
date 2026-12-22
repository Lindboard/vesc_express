/*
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

#include "user_commit.h"

// In its own file, so that code reading it can't take its length at build
// time: a build may patch the commit into the binary afterwards, padded with
// null bytes.
#ifdef USER_GIT_COMMIT_HASH
const char user_commit_hash[] = USER_GIT_COMMIT_HASH;
#else
const char user_commit_hash[] = "";
#endif
