/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2022 SoftAtHome
**
** Redistribution and use in source and binary forms, with or
** without modification, are permitted provided that the following
** conditions are met:
**
** 1. Redistributions of source code must retain the above copyright
** notice, this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above
** copyright notice, this list of conditions and the following
** disclaimer in the documentation and/or other materials provided
** with the distribution.
**
** Subject to the terms and conditions of this license, each
** copyright holder and contributor hereby grants to those receiving
** rights under this license a perpetual, worldwide, non-exclusive,
** no-charge, royalty-free, irrevocable (except for failure to
** satisfy the conditions of this license) patent license to make,
** have made, use, offer to sell, sell, import, and otherwise
** transfer this software, where such license applies only to those
** patent claims, already acquired or hereafter acquired, licensable
** by such copyright holder or contributor that are necessarily
** infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright
** holders and non-copyrightable additions of contributors, in
** source or binary form) alone; or
**
** (b) combination of their Contribution(s) with the work of
** authorship to which such Contribution(s) was added by such
** copyright holder or contributor, if, at the time the Contribution
** is added, such addition causes such combination to be necessarily
** infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any
** copyright holder or contributor is granted under this license,
** whether expressly, by implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
** CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
** INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
** MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR
** CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
** USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
** AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
** LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
** ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
** POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/

#include "module_mgmt.h"

#include <dlfcn.h>  /* dlerror() */
#include <stdlib.h> /* free() */
#include <unistd.h> /* access() */

#include <amxc/amxc_macros.h>
#include <amxc/amxc.h>
#include <amxm/amxm.h>

#include "data_model.h" /* dm_get_vendor_module() */
#include "pon_stat.h"   /* dm_instance_added() */
#include "xpon_trace.h"

#define MOD_PON_STAT "pon_stat"

static amxm_module_t* s_pon_stat_module = NULL;
static bool s_vendor_module_loaded = false;
static amxm_shared_object_t* s_so = NULL;

typedef struct _pon_stat_function {
    const char* name;
    amxm_callback_t impl;
} pon_stat_function_t;

static const pon_stat_function_t PON_STAT_FUNCTIONS[] = {

    { .name = "dm_instance_added", .impl = dm_instance_added   },
    { .name = "dm_instance_removed", .impl = dm_instance_removed },
    { .name = "dm_object_changed", .impl = dm_object_changed   },
    { .name = "dm_add_or_change_instance", .impl = dm_add_or_change_instance },
    { .name = "omci_reset_mib", .impl = omci_reset_mib      },
    { .name = "watch_file_descriptor_start", .impl = watch_file_descriptor_start },
    { .name = "watch_file_descriptor_stop", .impl = watch_file_descriptor_stop },
    { .name = NULL, .impl = NULL } /* sentinel */
};

static bool register_pon_stat_module(void) {

    bool rv = false;
    amxm_shared_object_t* so = amxm_get_so("self");
    if(!so) {
        SAH_TRACEZ_ERROR(ME, "Failed to get amxm_shared_object_t for self");
        goto exit;
    }

    if(amxm_module_register(&s_pon_stat_module, so, MOD_PON_STAT)) {
        SAH_TRACEZ_ERROR(ME, "Failed to register %s module namespace", MOD_PON_STAT);
        goto exit;
    }

    int i;
    for(i = 0; PON_STAT_FUNCTIONS[i].name != NULL; ++i) {
        if(amxm_module_add_function(s_pon_stat_module, PON_STAT_FUNCTIONS[i].name,
                                    PON_STAT_FUNCTIONS[i].impl)) {
            SAH_TRACEZ_ERROR(ME, "Failed to register self.%s.%s()", MOD_PON_STAT,
                             PON_STAT_FUNCTIONS[i].name);
        }
    }
    rv = true;

exit:
    return rv;
}

/**
 * Load the vendor module specified in XPON.Module.
 *
 * @return true on success, else false
 */
static bool load_vendor_module(void) {

    bool rv = false;
    const char* module = dm_get_vendor_module(); /* shared_object_name */

    SAH_TRACEZ_INFO(ME, "module='%s'", module);

    amxc_string_t mod_path;

    amxc_string_init(&mod_path, 0);
    amxc_string_setf(&mod_path, "/usr/lib/amx/tr181-xpon/modules/%s.so", module);

    const char* path_to_so = amxc_string_get(&mod_path, /*offset=*/ 0);

    if(access(path_to_so, F_OK) != 0) {
        SAH_TRACEZ_ERROR(ME, "%s does not exist", path_to_so);
        goto exit;
    }

    if(amxm_so_open(&s_so, module, path_to_so)) {
        const char* error = dlerror();
        SAH_TRACEZ_ERROR(ME, "Failed to load %s module", module);
        SAH_TRACEZ_ERROR(ME, "dlerror(): '%s'", error ? error : "No error");
        goto exit;
    }

    s_vendor_module_loaded = true;
    rv = true;

exit:
    amxc_string_clean(&mod_path);
    return rv;
}

/**
 * Initialize the module_mgmt part of this plugin.
 *
 * The function:
 * - registers the 'pon_stat' namespace. The namespace has functions which can
 *   be called by the vendor module.
 * - loads the vendor module.
 *
 * The plugin must call this function once at startup.
 *
 * @return true on success, else false
 */
bool mod_module_mgmt_init(void) {

    if(!register_pon_stat_module()) {
        return false;
    }

    if(!load_vendor_module()) {
        return false;
    }
    return true;
}

/**
 * Return the name of the vendor module the plugin loaded at startup.
 *
 * @return the name of that vendor module upon success
 * @return NULL if the plugin failed to load the vendor module at startup
 */
const char* mod_get_vendor_module_loaded(void) {

    return s_vendor_module_loaded ? dm_get_vendor_module() : NULL;
}

/**
 * Clean up the module_mgmt part of this plugin.
 *
 * The function does the reverse of mod_module_mgmt_init():
 * - unload the vendor module
 * - unregisters the 'pon_stat' namespace.
 *
 * The plugin must call this function once when stopping.
 */
void mod_module_mgmt_cleanup(void) {

    if(s_so) {
        if(amxm_so_close(&s_so)) {
            SAH_TRACEZ_ERROR(ME, "Failed to close module");
        }
    }
    s_vendor_module_loaded = false;

    if(s_pon_stat_module) {
        amxm_module_deregister(&s_pon_stat_module);
    }
}
