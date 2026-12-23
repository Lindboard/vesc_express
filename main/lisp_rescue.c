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

#include "lisp_rescue.h"
#include "flash_helper.h"
#include "lispif.h"
#include "lispbm.h"
#include "comm_wifi.h"

#include "esp_app_desc.h"
#include "esp_system.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <string.h>

#define NVS_NAMESPACE	"lisp_rescue"
// The ELF SHA-256 of the firmware the stored Lisp was written under.
#define NVS_KEY_FW		"fw"
// Set by (lisp-rescue), cleared when Lisp is written.
#define NVS_KEY_REQ		"req"

#ifdef HW_HAS_RESCUE_LPKG
extern const uint8_t rescue_lpkg_start[] asm("_binary_rescue_lpkg_start");
extern const uint8_t rescue_lpkg_end[] asm("_binary_rescue_lpkg_end");
#endif

static lbm_uint sym_stale;
static lbm_uint sym_requested;
static lbm_uint sym_missing;
static lisp_rescue_reason running_reason = LISP_RESCUE_NONE;

const uint8_t *lisp_rescue_package(uint32_t *size) {
#ifdef HW_HAS_RESCUE_LPKG
	*size = rescue_lpkg_end - rescue_lpkg_start;
	return rescue_lpkg_start;
#else
	*size = 0;
	return NULL;
#endif
}

static const uint8_t *running_fw_sha256(void) {
	return esp_app_get_description()->app_elf_sha256;
}

// Marks the stored Lisp as written under this firmware, and clears a request.
static void mark_current(void) {
	nvs_handle_t handle;
	if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) {
		return;
	}
	nvs_set_blob(handle, NVS_KEY_FW, running_fw_sha256(), 32);
	nvs_erase_key(handle, NVS_KEY_REQ);
	nvs_commit(handle);
	nvs_close(handle);
}

lisp_rescue_reason lisp_rescue_check(void) {
	uint32_t size;
	if (!lisp_rescue_package(&size)) {
		return LISP_RESCUE_NONE;
	}

	if (flash_helper_code_size(CODE_IND_LISP) == 0) {
		return LISP_RESCUE_MISSING;
	}

	uint8_t stored[32];
	size_t stored_size = sizeof(stored);
	uint8_t requested = 0;
	bool known = false;

	nvs_handle_t handle;
	if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) == ESP_OK) {
		known = nvs_get_blob(handle, NVS_KEY_FW, stored, &stored_size) == ESP_OK &&
				stored_size == sizeof(stored);
		nvs_get_u8(handle, NVS_KEY_REQ, &requested);
		nvs_close(handle);
	}

	if (requested) {
		return LISP_RESCUE_REQUESTED;
	}

	// Unknown when the Lisp predates a firmware with this, so also after
	// installing that firmware over the old Lisp.
	if (!known || memcmp(stored, running_fw_sha256(), sizeof(stored)) != 0) {
		return LISP_RESCUE_STALE;
	}

	return LISP_RESCUE_NONE;
}

void lisp_rescue_lisp_erased(void) {
	mark_current();
}

static void restart(void) {
	lispif_prepare_restart(true);
	comm_wifi_disconnect();
	vTaskDelay(50 / portTICK_PERIOD_MS);
	esp_restart();
}

// signature: (lisp-rescue) -> nil
//
// Restarts into the rescue Lisp, which runs until Lisp is written. For Lisp
// that finds it can't run on this firmware. Returns nil without a rescue.
static lbm_value ext_lisp_rescue(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;

	uint32_t size;
	if (!lisp_rescue_package(&size)) {
		return ENC_SYM_NIL;
	}

	nvs_handle_t handle;
	if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) {
		return ENC_SYM_NIL;
	}
	bool ok = nvs_set_u8(handle, NVS_KEY_REQ, 1) == ESP_OK && nvs_commit(handle) == ESP_OK;
	nvs_close(handle);

	if (ok) {
		restart();
	}
	return ENC_SYM_NIL;
}

// signature: (lisp-rescue-reason) -> symbol
//
// Why the rescue is running: 'stale (the stored Lisp was written under another
// firmware), 'requested (by lisp-rescue) or 'missing (no Lisp stored). nil
// when the stored Lisp is running.
static lbm_value ext_lisp_rescue_reason(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;

	switch (running_reason) {
	case LISP_RESCUE_STALE: return lbm_enc_sym(sym_stale);
	case LISP_RESCUE_REQUESTED: return lbm_enc_sym(sym_requested);
	case LISP_RESCUE_MISSING: return lbm_enc_sym(sym_missing);
	default: return ENC_SYM_NIL;
	}
}

// signature: (lisp-rescue-exit) -> nil
//
// From the rescue: marks the stored Lisp as belonging to this firmware and
// restarts into it, e.g. when no Lisp update came after a firmware update.
static lbm_value ext_lisp_rescue_exit(lbm_value *args, lbm_uint argn) {
	(void)args; (void)argn;

	if (running_reason == LISP_RESCUE_NONE || running_reason == LISP_RESCUE_MISSING) {
		return ENC_SYM_NIL;
	}

	mark_current();
	restart();
	return ENC_SYM_NIL;
}

void lisp_rescue_load_extensions(lisp_rescue_reason running) {
	running_reason = running;

	lbm_add_symbol_const("stale", &sym_stale);
	lbm_add_symbol_const("requested", &sym_requested);
	lbm_add_symbol_const("missing", &sym_missing);

	lbm_add_extension("lisp-rescue", ext_lisp_rescue);
	lbm_add_extension("lisp-rescue-reason", ext_lisp_rescue_reason);
	lbm_add_extension("lisp-rescue-exit", ext_lisp_rescue_exit);
}
