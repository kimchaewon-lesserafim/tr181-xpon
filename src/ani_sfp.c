/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2025 SoftAtHome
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
#include "ani_sfp.h"

/* System headers */
#include <stdlib.h> /* free() */
#include <string.h> /* strcmp() */

/* Other libraries' headers */
#include <amxc/amxc_macros.h>
#include <amxp/amxp_slot.h>   /* required by amxb.h */
#include <amxb/amxb.h>        /* amxb_bus_ctx_t */

/* Own headers */
#include "dm_ani.h"   /* dm_ani_get_pon_mode() */
#include "pon_mode.h" /* pon_mode_t */
#include "xpon_trace.h"

static const int BUS_TIMEOUT_S = 5;

static void handle_sfp_status(ani_priv_t* ani, bool sfp_present,
                              const char* sfp_type) {
    pon_mode_t pon_mode_sfp = pon_mode_unknown;
    bool not_present = false;
    when_null(ani, exit);
    when_null(ani->object, exit);
    if(sfp_present) {
        pon_mode_sfp = string_to_pon_mode(sfp_type);
        const pon_mode_t pon_mode_ani = dm_ani_get_pon_mode(ani->object);
        if((pon_mode_sfp != pon_mode_unknown) &&
           (pon_mode_ani != pon_mode_unknown) &&
           (pon_mode_sfp != pon_mode_ani)) {
            SAH_TRACEZ_WARNING(ME, "PON Mode SFP (%s) != PON mode ANI (%s) => "
                               "set ANI.x.Status=NotPresent",
                               pon_mode_to_string(pon_mode_sfp),
                               pon_mode_to_string(pon_mode_ani));
            not_present = true;
        }
    } else {
        SAH_TRACEZ_INFO(ME, "SFP not present => set ANI.x.Status=NotPresent");
        not_present = true;
    }
    ani->force_status_to_not_present = not_present;
    dm_ani_set_operational_status(ani->object,
                                  not_present ? status_not_present :
                                  status_unknown);
exit:
    return;
}

static void handle_sfp_info(ani_priv_t* ani, const char* const sfp_reference) {
    amxc_var_t data;
    amxc_var_init(&data);

    when_null_trace(ani, exit, ERROR, "ani is NULL");
    when_null_trace(ani->object, exit, ERROR, "ani->object is NULL");
    when_str_empty_trace(sfp_reference, exit, ERROR, "sfp_reference is empty");

    amxb_bus_ctx_t* const ctx = amxb_be_who_has("SFPs.");
    when_null_trace(ctx, exit, ERROR, "Failed to get bus context for SFPs");

    const int rc = amxb_get(ctx, sfp_reference, 0, &data, BUS_TIMEOUT_S);
    when_failed_trace(rc, exit, ERROR, "amxb_get() for SFP values failed: rc=%d", rc);

    const bool present = GETP_BOOL(&data, "0.0.SFPPresent");
    const char* type = NULL;
    if(present) {
        type = GETP_CHAR(&data, "0.0.SFPType");
    }
    SAH_TRACEZ_DEBUG(ME, "%s: present=%d type='%s'", sfp_reference, present,
                     type ? : "");
    handle_sfp_status(ani, present, type);

exit:
    amxc_var_clean(&data);
}

static void sfp_cage_cb(UNUSED const char* const sig_name,
                        const amxc_var_t* const data,
                        void* const priv) {

    ani_priv_t* ani = (ani_priv_t*) priv;
    when_null_trace(ani, exit, ERROR, "ani is NULL");
    when_null_trace(priv, exit, ERROR, "priv is NULL");
    const char* const sfp_reference = GETP_CHAR(data, "object");
    when_null_trace(sfp_reference, exit, ERROR, "sfp_reference is NULL");
    SAH_TRACEZ_DEBUG(ME, "sfp_reference='%s'", sfp_reference);
    handle_sfp_info(ani, sfp_reference);
exit:
    return;
}

static void sfp_subscribe(ani_priv_t* ani) {
    int rc;
    amxc_string_t sfp_path_dot;
    amxb_bus_ctx_t* ctx = NULL;

    amxc_string_init(&sfp_path_dot, 0);

    when_null_trace(ani, exit, ERROR, "ani is NULL");
    when_str_empty_trace(ani->sfp_reference, exit, ERROR, "sfp_reference is empty");

    ctx = amxb_be_who_has("SFPs.");
    when_null_trace(ctx, exit, ERROR, "Failed to get bus context for SFPs");

    amxc_string_setf(&sfp_path_dot, "%s.", ani->sfp_reference);
    if(ani->sfp_subscription) {
        SAH_TRACEZ_WARNING(ME, "ANI already has an SFP subscription");
        amxb_subscription_delete(&(ani->sfp_subscription));
    }

    const char* const sfp_path_dot_cstr = amxc_string_get(&sfp_path_dot, 0);
    rc = amxb_subscription_new(&(ani->sfp_subscription), ctx, sfp_path_dot_cstr,
                               "contains('parameters.SFPPresent')", sfp_cage_cb, ani);
    when_failed_trace(rc, exit, ERROR, "amxb_subscription_new() for %s failed: rc=%d",
                      sfp_path_dot_cstr, rc);
    when_null_trace(ani->sfp_subscription, exit, ERROR, "Failed to create subscription for %s",
                    sfp_path_dot_cstr);
    handle_sfp_info(ani, sfp_path_dot_cstr);

exit:
    amxc_string_clean(&sfp_path_dot);
}

static void sfp_wait_done_cb(UNUSED const char* const signal,
                             UNUSED const amxc_var_t* const data,
                             void* const priv) {
    ani_priv_t* ani = (ani_priv_t*) priv;
    SAH_TRACEZ_DEBUG(ME, "called");
    when_null_trace(ani, exit, ERROR, "ani is NULL");
    const int rc = amxp_slot_disconnect_with_priv(NULL, sfp_wait_done_cb, ani);
    when_failed_trace_without_goto(rc, ERROR, "amxp_slot_disconnect_with_priv() failed: rc=%d", rc);
    SAH_TRACEZ_DEBUG(ME, "SFPs DM present");
    sfp_subscribe(ani);

exit:
    return;
}

static void set_ani_status_to_not_present(ani_priv_t* const ani) {
    when_null(ani, exit);
    when_null(ani->object, exit);
    dm_ani_set_operational_status(ani->object, status_not_present);
exit:
    return;
}

/**
 * Start monitoring the SFP cage referred to by an ANI.
 *
 * @param[in,out] ani: the ANI
 * @param[in] sfp_reference: the value of the parameter SFPReferenceList of the
 *     ANI. This function should only be called if that parameter is a non-empty
 *     string.
 *
 * tr181-xpon sets/forces Status of the ANI to NotPresent as long as the SFP is
 * not present or its PON mode does not match the PON mode of the ANI.
 */
void ani_sfp_init(ani_priv_t* ani, const char* sfp_reference) {

    amxb_bus_ctx_t* ctx = NULL;
    int rc;

    when_null_trace(ani, exit, ERROR, "ani is NULL");
    when_str_empty_trace(sfp_reference, exit, ERROR, "sfp_reference is empty");
    const char* const comma = strstr(sfp_reference, ",");
    when_not_null_trace(comma, exit, ERROR,
                        "tr181-xpon supports max 1 element in SFPReferenceList");
    if(ani->sfp_reference) {
        SAH_TRACEZ_ERROR(ME, "ANI already has an SFP reference");
        free(ani->sfp_reference);
    }
    ani->sfp_reference = strdup(sfp_reference);
    SAH_TRACEZ_DEBUG(ME, "sfp_reference='%s'", sfp_reference);
    set_ani_status_to_not_present(ani);

    ctx = amxb_be_who_has("SFPs.");
    if(ctx == NULL) {
        rc = amxp_slot_connect_filtered(NULL, "^wait:SFPs.$", NULL, sfp_wait_done_cb, ani);
        when_failed_trace(rc, exit, ERROR, "amxp_slot_connect_filtered() failed: rc=%d", rc);
        rc = amxb_wait_for_object("SFPs.");
        when_failed_trace(rc, exit, ERROR, "amxb_wait_for_object() failed: rc=%d", rc);
    } else {
        sfp_subscribe(ani);
    }

exit:
    return;
}

/**
 * Possibly override a parameter value of an ANI.
 *
 * @param[in] ani_object: the ANI. It can be NULL if this function is called
 *     when tr181-xpon is busy creating an ANI instance. Then this function
 *     immediately returns.
 * @param[in] param_name: name of the ANI parameter, e.g. "Status" or "PONMode"
 * @param[in,out] param_value: value of the ANI parameter
 *
 * The function sets @a param_value to NotPresent if @a param_name is "Status"
 * and the member 'force_status_to_not_present' of the private data attached to
 * the ANI object is true. This ensures that the Status of the ANI stays not
 * NotPresent if 'force_status_to_not_present' is true while a vendor module is
 * asking to e.g. set it to Down.
 */
void ani_sfp_handle_param_value(const amxd_object_t* ani_object, const char* param_name,
                                amxc_var_t* param_value) {
    when_null(ani_object, exit);
    const bool is_status_param = (strcmp(param_name, "Status") == 0);
    when_false(is_status_param, exit);
    when_null_trace(ani_object->priv, exit, ERROR, "ANI object has no private data");

    const ani_priv_t* const ani_priv = (const ani_priv_t*) ani_object->priv;
    when_false(ani_priv->force_status_to_not_present, exit);

    const char* const status_requested = GET_CHAR(param_value, NULL);
    const bool status_requested_is_not_present = (strcmp(status_requested, "NotPresent") == 0);
    /**
     * If the Status param is already being set to NotPresent, there is no
     * reason to override it.
     */
    when_true(status_requested_is_not_present, exit);

    /* Override the Status value */
    SAH_TRACEZ_DEBUG(ME, "Override ANI Status to NotPresent (requested=%s)",
                     status_requested);
    amxc_var_set(cstring_t, param_value, "NotPresent");

exit:
    return;
}

