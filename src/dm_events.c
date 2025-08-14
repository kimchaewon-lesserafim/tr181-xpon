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

/* Related header */
#include "dm_events.h"

/* System headers */

/* Other libraries' headers */
#include <amxc/amxc_macros.h>           /* UNUSED */
#include <amxp/amxp_signal.h>           /* needed by amxd_types.h */
#include <amxd/amxd_object_hierarchy.h> /* amxd_object_get_instance() */

/* Own headers */
#include "ani.h"              /* ani_strip_tc_authentication() */
#include "ani_priv.h"         /* ani_priv_t */
#include "ani_sfp.h"          /* ani_sfp_init() */
#include "dm_info.h"          /* object_id_t */
#include "object_intf_priv.h" /* oipriv_attach_private_data() */
#include "password.h"         /* passwd_set_password() */
#include "persistency.h"      /* persistency_enable() */
#include "pon_ctrl.h"         /* pon_ctrl_set_enable() */
#include "restore_to_hal.h"   /* rth_disable() */
#include "xpon_mngr.h"        /* xpon_mngr_get_dm() */
#include "xpon_trace.h"

static int isdot(int c) {
    return (c == '.') ? 1 : 0;
}

/**
 * The Enable param of an XPON.ONU or XPON.ONU.x.ANI instance changed value.
 *
 * @param[in] event_data  has path and new value of the Enable param which
 *                        changed value.
 * @param[in] onu If true, Enable of an ONU instance changed, else Enable of
 *                an ANI instance changed
 *
 * The function forwards the value to:
 * - the vendor module
 * - the persistency part of this plugin
 */
static void onu_or_ani_enable_changed(const amxc_var_t* const event_data, bool onu) {

    const char* const path = GETP_CHAR(event_data, "path");
    const bool enable = GETP_BOOL(event_data, "parameters.Enable.to");

    when_null_trace(path, exit, ERROR, "path is NULL");

    SAH_TRACEZ_INFO(ME, "path='%s' enable=%d", path, enable);

    amxc_string_t path_no_dot; /* path with dot at the end trimmed */
    amxc_string_init(&path_no_dot, 0);
    amxc_string_set(&path_no_dot, path);
    amxc_string_trimr(&path_no_dot, isdot);

    const char* const path_no_dot_cstr = amxc_string_get(&path_no_dot, 0);

    /**
     * When enabling an ONU, avoid enabling the ONU while tr181-xpon is still
     * busy querying whether the ONU has EthernetUNI and ANI instances. Schedule
     * a task to enable the ONU in the near future.
     */
    if(enable && onu) {
        rth_schedule_enable(path_no_dot_cstr);
    } else {
        pon_ctrl_set_enable(path_no_dot_cstr, enable);
    }
    persistency_enable(path_no_dot_cstr, enable);

    /**
     * restore_to_hal part maybe still has task to enable the object towards
     * the hal. Remove that task if this function asks to disable the object.
     */
    if(!enable) {
        rth_disable(path_no_dot_cstr);
    }

    amxc_string_clean(&path_no_dot);

exit:
    return;
}

/**
 * Handle the app:start event.
 *
 * amxrt sends the event after calling all the entry points and before starting
 * the event loop.
 *
 * amxrt calls all entry points at startup. amxrt adds an entry point related to
 * save/restore to the list of entry points upon startup, and it's the last
 * element in the list of entry points.
 *
 * This function specifically calls persistency_init(). That function among
 * others checks if the folder tr181-xpon uses for persistence exists. amxrt
 * creates the folder at startup. The entry point related to save/restore
 * creates that folder. When amxrt sends the app:start event, the folder should
 * exist.
 */
void _xpon_mngr_app_start(UNUSED const char* const sig_name,
                          UNUSED const amxc_var_t* const data,
                          UNUSED void* const priv) {

    SAH_TRACEZ_INFO(ME, "called");
    persistency_init();
}

/**
 * The Enable param of an XPON.ONU instance changed value.
 *
 * @param[in] event_data  has path and new value of the Enable param which
 *                        changed value.
 */
void _onu_enable_changed(UNUSED const char* const event_name,
                         const amxc_var_t* const event_data,
                         UNUSED void* const priv) {

    onu_or_ani_enable_changed(event_data, /*onu=*/ true);
}

/**
 * The Enable param of an XPON.ONU.x.ANI instance changed value.
 *
 * @param[in] event_data  has path and new value of the Enable param which
 *                        changed value.
 */
void _ani_enable_changed(UNUSED const char* const event_name,
                         const amxc_var_t* const event_data,
                         UNUSED void* const priv) {

    onu_or_ani_enable_changed(event_data, /*onu=*/ false);
}

static void interface_object_added_common(const amxc_var_t* const event_data,
                                          object_id_t oid,
                                          amxd_object_t** object) {

    when_false(obj_id_ethernet_uni == oid || obj_id_ani == oid, exit);
    const char* const path = GETP_CHAR(event_data, "path");
    const uint32_t index = GET_UINT32(event_data, "index");
    SAH_TRACEZ_DEBUG(ME, "path='%s' index=%d", path, index);
    amxd_dm_t* const dm = xpon_mngr_get_dm();
    const amxd_object_t* const templ_obj = amxd_dm_signal_get_object(dm, event_data);
    when_null_trace(templ_obj, exit, ERROR, "%s: failed to get template object", path);
    amxd_object_t* const inst = amxd_object_get_instance(templ_obj, NULL, index);
    when_null_trace(inst, exit, ERROR, "%s.%d: failed to get instance", path, index);
    if(object) {
        *object = inst;
    }

    oipriv_attach_private_data(inst, path, index, oid);
    when_null_trace(inst->priv, exit, ERROR, "%s.%d: failed to add private data",
                    path, index);
exit:
    return;
}

/**
 * The component added an EthernetUNI instance.
 *
 * @param[in] event_data: has info about the instance added
 *
 * The function attaches private data to the instance to support the LastChange
 * parameter.
 */
void _ethernet_uni_added(UNUSED const char* const event_name,
                         const amxc_var_t* const event_data,
                         UNUSED void* const priv) {
    interface_object_added_common(event_data, obj_id_ethernet_uni, NULL);
}

/**
 * The component added an ANI instance.
 *
 * @param[in] event_data: has info about the instance added
 *
 * The function attaches private data to the instance to support the LastChange
 * parameter.
 */
void _ani_added(UNUSED const char* const event_name,
                const amxc_var_t* const event_data,
                UNUSED void* const priv) {

    const char* const path = GETP_CHAR(event_data, "path");
    const uint32_t index = GET_UINT32(event_data, "index");
    const char* const sfp_reference = GETP_CHAR(event_data, "parameters.SFPReferenceList");
    when_null_trace(path, exit, ERROR, "Failed to get path");

    amxd_object_t* object = NULL;
    interface_object_added_common(event_data, obj_id_ani, &object);
    when_null_trace(object, exit, ERROR, "%s.%d: failed to get object", path, index);
    when_null_trace(object->priv, exit, ERROR, "%s.%d has no private data", path, index);

    when_str_empty(sfp_reference, exit);
    ani_priv_t* ani_priv = (ani_priv_t*) object->priv;
    ani_sfp_init(ani_priv, sfp_reference);

exit:
    return;
}

static void status_changed_common(const amxc_var_t* const event_data,
                                  object_id_t oid) {

    amxd_dm_t* const dm = xpon_mngr_get_dm();
    amxd_object_t* const obj = amxd_dm_signal_get_object(dm, event_data);
    when_null_trace(obj, exit, ERROR, "Failed to get object");

    oipriv_update_last_change(obj, oid);
exit:
    return;
}

/**
 * The Status parameter of an EthernetUNI instance changed value.
 *
 * @param[in] event_data: has info about object whose Status parameter changed
 *                        value
 *
 * The function updates the 'last_change' timestamp in the private data attached
 * to the object.
 */
void _ethernet_uni_status_changed(UNUSED const char* const event_name,
                                  const amxc_var_t* const event_data,
                                  UNUSED void* const priv) {

    status_changed_common(event_data, obj_id_ethernet_uni);
}

/**
 * The Status parameter of an ANI instance changed value.
 *
 * @param[in] event_data: has info about object whose Status parameter changed
 *                        value
 *
 * The function updates the 'last_change' timestamp in the private data attached
 * to the object.
 */
void _ani_status_changed(UNUSED const char* const event_name,
                         const amxc_var_t* const event_data,
                         UNUSED void* const priv) {

    status_changed_common(event_data, obj_id_ani);
}

/**
 * The Password parameter of an ANI instance changed value.
 *
 * @param[in] event_data: contains both the path of TC.Authentication object of
 *     the ANI instance whose Password parameter changed value, and the new
 *     value for that Password
 *
 * The function does not need to check if the password is valid:
 * _check_password() already did that.
 *
 * The function (indirectly) forwards the value to:
 * - the vendor module
 * - the part of this plugin responsible for the upgrade persistent settings
 */
void _password_changed(UNUSED const char* const event_name,
                       const amxc_var_t* const event_data,
                       UNUSED void* const priv) {

    amxc_string_t path_no_dot; /* path with dot at the end trimmed */
    amxc_string_t ani_instance;
    amxc_string_init(&path_no_dot, 0);
    amxc_string_init(&ani_instance, 0);

    const char* const path = GETP_CHAR(event_data, "path");
    const char* const password = GETP_CHAR(event_data, "parameters.Password.to");

    when_null_trace(path, exit, ERROR, "path is NULL");
    when_null_trace(password, exit, ERROR, "password is NULL");

    SAH_TRACEZ_DEBUG(ME, "path='%s' password='%s'", path, password);

    amxc_string_set(&path_no_dot, path);
    amxc_string_trimr(&path_no_dot, isdot);

    const char* const path_no_dot_cstr = amxc_string_get(&path_no_dot, 0);

    if(!ani_strip_tc_authentication(path_no_dot_cstr, &ani_instance)) {
        SAH_TRACEZ_ERROR(ME, "%s: failed to check password", path_no_dot_cstr);
        goto exit;
    }

    const char* const ani_instance_cstr = amxc_string_get(&ani_instance, 0);
    passwd_set_password(ani_instance_cstr, password);

exit:
    amxc_string_clean(&path_no_dot);
    amxc_string_clean(&ani_instance);
}

