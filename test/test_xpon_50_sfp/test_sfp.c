/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2025 SoftAtHome
**
** Redistribution and use in source and binary forms, with or without modification,
** are permitted provided that the following conditions are met:
**
** 1. Redistributions of source code must retain the above copyright notice,
** this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above copyright notice,
** this list of conditions and the following disclaimer in the documentation
** and/or other materials provided with the distribution.
**
** Subject to the terms and conditions of this license, each copyright holder
** and contributor hereby grants to those receiving rights under this license
** a perpetual, worldwide, non-exclusive, no-charge, royalty-free, irrevocable
** (except for failure to satisfy the conditions of this license) patent license
** to make, have made, use, offer to sell, sell, import, and otherwise transfer
** this software, where such license applies only to those patent claims, already
** acquired or hereafter acquired, licensable by such copyright holder or contributor
** that are necessarily infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright holders and
** non-copyrightable additions of contributors, in source or binary form) alone;
** or
**
** (b) combination of their Contribution(s) with the work of authorship to which
** such Contribution(s) was added by such copyright holder or contributor, if,
** at the time the Contribution is added, such addition causes such combination
** to be necessarily infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any copyright
** holder or contributor is granted under this license, whether expressly, by
** implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
** AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
** IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
** ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR CONTRIBUTORS BE
** LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
** DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
** SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
** CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
** OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
** USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/

/* System headers */
#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>

/* Other libraries' headers */
#include <amxc/amxc.h>
#include <amxp/amxp_signal.h>           /* to satisfy amxo_types.h */
#include <amxo/amxo_types.h>            /* AMXO_START */
#include <amxd/amxd_object_parameter.h> /* amxd_object_get_param() */
#include <amxd/amxd_transaction.h>      /* amxd_trans_t */

#include <amxut/amxut_macros.h>
#include <amxut/amxut_bus.h>
#include <amxut/amxut_dm.h>

/* Own headers */
#include "test_sfp.h"
#include "xpon_mngr.h"  /* _xpon_mngr_main() */
#include "dm_actions.h" /* _read_param() */
#include "dm_events.h"  /* _onu_enable_changed() */
#include "xpon_trace.h"
#include "../common/common_functions.h"

#undef ME
#define ME "runtest"

static const char* const NAME_PARAMETER = "Name";
static const char* const ANI_1 = "XPON.ONU.1.ANI.1";

static amxd_dm_t* test_get_dm(void) {
    return amxut_bus_dm();
}

int test_setup(UNUSED void** state) {
    const char* const definition_file = "../../odl/tr181-xpon_definition.odl";

    amxut_bus_setup(NULL);

    sahTraceOpen("mytest", 0);
    sahTraceSetLevel(500);
    sahTraceAddZone(500, "xpon");
    sahTraceAddZone(500, "runtest");

    amxut_resolve_function("read_param", _read_param);
    amxut_resolve_function("lastchange_on_read", _lastchange_on_read);
    amxut_resolve_function("onu_destroyed", _onu_destroyed);
    amxut_resolve_function("ethernet_uni_destroyed", _ethernet_uni_destroyed);
    amxut_resolve_function("ani_destroyed", _ani_destroyed);
    amxut_resolve_function("check_password", _check_password);

    amxut_resolve_function("xpon_mngr_app_start", _xpon_mngr_app_start);
    amxut_resolve_function("onu_enable_changed", _onu_enable_changed);
    amxut_resolve_function("ani_enable_changed", _ani_enable_changed);
    amxut_resolve_function("ethernet_uni_added", _ethernet_uni_added);
    amxut_resolve_function("ani_added", _ani_added);
    amxut_resolve_function("ethernet_uni_status_changed", _ethernet_uni_status_changed);
    amxut_resolve_function("ani_status_changed", _ani_status_changed);
    amxut_resolve_function("password_changed", _password_changed);

    amxut_dm_load_odl(definition_file);
    amxut_dm_load_odl("mock_sfp_dm.odl");

    const int rc = _xpon_mngr_main(AMXO_START, amxut_bus_dm(), amxut_bus_parser());
    assert_int_equal(rc, 0);

    return 0;
}

int test_teardown(UNUSED void** state) {
    const int rc = _xpon_mngr_main(AMXO_STOP, amxut_bus_dm(), amxut_bus_parser());
    assert_int_equal(rc, 0);
    amxut_bus_teardown(NULL);
    return 0;
}

typedef struct _ani_config {
    const char* pon_mode;
    const char* sfp_reference;
} ani_config_t;

static void add_onu_or_ani_common(const char* path, uint32_t index, const char* name,
                                  const ani_config_t* ani_config) {
    amxc_var_t* v;
    amxc_var_t value;
    amxc_var_t args;

    amxd_dm_t* const dm = test_get_dm();
    assert_non_null(dm);

    amxc_var_init(&value);
    amxc_var_init(&args);
    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    v = amxc_var_add_key(cstring_t, &args, "path", path);
    assert_non_null(v);
    v = amxc_var_add_key(uint32_t, &args, "index", index);
    assert_non_null(v);
    amxc_var_t* const keys = amxc_var_add_key(amxc_htable_t, &args, "keys", NULL);
    assert_non_null(keys);
    v = amxc_var_add_key(cstring_t, keys, NAME_PARAMETER, name);
    assert_non_null(v);
    if(ani_config) {
        amxc_var_t* const parameters = amxc_var_add_key(amxc_htable_t, &args, "parameters", NULL);
        assert_non_null(parameters);
        v = amxc_var_add_key(csv_string_t, parameters, "SFPReferenceList", ani_config->sfp_reference);
        assert_non_null(v);
        v = amxc_var_add_key(cstring_t, parameters, "PONMode", ani_config->pon_mode);
        assert_non_null(v);
    }

    call_xpon_mngr_pon_stat_function("dm_instance_added", &args);

    char instance_path[64];
    snprintf(instance_path, 64, "%s.%d", path, index);
    amxd_object_t* obj = amxd_dm_findf(dm, instance_path);
    assert_non_null(obj);
    assert_int_equal(amxd_object_get_param(obj, NAME_PARAMETER, &value), amxd_status_ok);
    assert_string_equal(GET_CHAR(&value, NULL), name);
    if(ani_config) {
        assert_int_equal(amxd_object_get_param(obj, "SFPReferenceList", &value), amxd_status_ok);
        assert_string_equal(GET_CHAR(&value, NULL), ani_config->sfp_reference);
        assert_int_equal(amxd_object_get_param(obj, "PONMode", &value), amxd_status_ok);
        assert_string_equal(GET_CHAR(&value, NULL), ani_config->pon_mode);
    }

    amxc_var_clean(&args);
    amxc_var_clean(&value);
}

static void add_onu(const char* path, uint32_t index, const char* name) {
    add_onu_or_ani_common(path, index, name, /* ani_config = */ NULL);
}

static void add_ani(const char* path, uint32_t index, const char* name,
                    const char* pon_mode, const char* sfp_reference) {
    ani_config_t ani;
    ani.pon_mode = pon_mode;
    ani.sfp_reference = sfp_reference;

    add_onu_or_ani_common(path, index, name, &ani);
}

static void remove_onu(void) {
    amxd_dm_t* const dm = test_get_dm();
    assert_non_null(dm);

    amxc_var_t* v;
    amxc_var_t args;
    amxc_var_init(&args);
    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    v = amxc_var_add_key(cstring_t, &args, "path", "XPON.ONU");
    assert_non_null(v);
    v = amxc_var_add_key(uint32_t, &args, "index", 1);
    assert_non_null(v);

    call_xpon_mngr_pon_stat_function("dm_instance_removed", &args);

    amxd_object_t* obj = amxd_dm_findf(dm, "XPON.ONU.1");
    assert_null(obj);

    amxc_var_clean(&args);
}

static void check_ani_status(const char* expected_status) {

    amxc_var_t value;
    amxc_var_init(&value);
    amxd_dm_t* const dm = test_get_dm();
    assert_non_null(dm);
    amxd_object_t* const obj = amxd_dm_findf(dm, ANI_1);
    assert_non_null(obj);

    assert_int_equal(amxd_object_get_param(obj, "Status", &value), amxd_status_ok);
    assert_string_equal(GET_CHAR(&value, NULL), expected_status);

    amxc_var_clean(&value);
}

static void set_sfp_present_and_type(bool present, const char* sfp_type) {
    amxd_dm_t* const dm = test_get_dm();
    assert_non_null(dm);
    amxd_trans_t transaction;
    amxd_trans_init(&transaction);
    amxd_trans_select_pathf(&transaction, "SFPs.SFPCage.1.");
    amxd_trans_set_attr(&transaction, amxd_tattr_change_ro, true);
    amxd_trans_set_value(bool, &transaction, "SFPPresent", present);
    amxd_trans_set_value(cstring_t, &transaction, "SFPType", sfp_type);
    amxd_trans_apply(&transaction, dm);
    amxd_trans_clean(&transaction);
    amxut_bus_handle_events();
}

static void remove_sfp(void) {
    set_sfp_present_and_type(false, "Unsupported");
}

static void insert_sfp(const char* sfp_type) {
    set_sfp_present_and_type(true, sfp_type);
}

/**
 * Basic SFP test.
 *
 * - Create ONU.1
 * - Create ONU.1.ANI.1 with PONMode="G-PON" and SFPReferenceList="SFPs.SFPCage.1"
 * - test_setup() created SFPs.SFPCage.1 with no SFP present. Hence
 *   ONU.1.ANI.1.Status should be NotPresent.
 * - Insert G-PON SFP => ONU.1.ANI.1.Status should be Unknown.
 * - Remove SFP => ONU.1.ANI.1.Status should be NotPresent.
 * - Insert NG-PON2 SFP => ONU.1.ANI.1.Status should be NotPresent.
 * - Clean up: remove ONU (this also removes the ANI)
 */
void test_sfp_basic(UNUSED void** state) {
    const char* const ANI_PON_MODE = "G-PON";
    add_onu("XPON.ONU", 1, "ONU-1");
    add_ani("XPON.ONU.1.ANI", 1, "ANI-1", ANI_PON_MODE, "SFPs.SFPCage.1");
    amxut_bus_handle_events();
    check_ani_status("NotPresent");
    /* Insert SFP with same PON type as PON type of the ANI */
    insert_sfp(ANI_PON_MODE);
    check_ani_status("Unknown");
    remove_sfp();
    check_ani_status("NotPresent");
    /* Insert SFP with a PON type different from the PON type of the ANI */
    insert_sfp("NG-PON2");
    check_ani_status("NotPresent");
    remove_onu();
}

/**
 * Test ANI being created when an SFP with the good PON mode is already present.
 *
 * - Remove SFP (for a clean start)
 * - Insert XG-PON SFP
 * - Create ONU.1
 * - Create ONU.1.ANI.1 with PONMode="XG-PON" and SFPReferenceList="SFPs.SFPCage.1"
 *   => ONU.1.ANI.1.Status should be Unknown: the PON mode of the SFP matches the
 *      PON mode of the ANI.
 * - Clean up: remove ONU (this also removes the ANI)
 */
void test_sfp_with_good_pon_mode_present_at_startup_of_pon(UNUSED void** state) {
    const char* const ANI_PON_MODE = "XG-PON";
    remove_sfp();
    insert_sfp(ANI_PON_MODE);
    add_onu("XPON.ONU", 1, "ONU-1");
    add_ani("XPON.ONU.1.ANI", 1, "ANI-1", ANI_PON_MODE, "SFPs.SFPCage.1");
    amxut_bus_handle_events();
    check_ani_status("Unknown");
    remove_onu();
}

/**
 * Test ANI being created when an SFP with the wrong PON mode is already present.
 *
 * - Remove SFP (for a clean start)
 * - Insert NG-PON2 SFP
 * - Create ONU.1
 * - Create ONU.1.ANI.1 with PONMode="XG-PON" and SFPReferenceList="SFPs.SFPCage.1"
 *   => ONU.1.ANI.1.Status should be NotPresent: the PON mode of the SFP does not
 *      match the PON mode of the ANI.
 * - Clean up: remove ONU (this also removes the ANI)
 */
void test_sfp_with_wrong_pon_mode_present_at_startup_of_pon(UNUSED void** state) {
    const char* const ANI_PON_MODE = "XG-PON";
    remove_sfp();
    insert_sfp("NG-PON2");
    add_onu("XPON.ONU", 1, "ONU-1");
    add_ani("XPON.ONU.1.ANI", 1, "ANI-1", ANI_PON_MODE, "SFPs.SFPCage.1");
    amxut_bus_handle_events();
    check_ani_status("NotPresent");
    remove_onu();
}

/**
 * Attempt to set XPON.ONU.1.ANI.1.Status to Up.
 *
 * Simulate that a vendor module attempts to set XPON.ONU.1.ANI.1.Status to Up.
 */
static void attempt_setting_ani_status_to_up(void) {
    amxc_var_t* v;
    amxc_var_t args;
    amxc_var_init(&args);
    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    v = amxc_var_add_key(cstring_t, &args, "path", "XPON.ONU.1.ANI");
    assert_non_null(v);
    v = amxc_var_add_key(uint32_t, &args, "index", 1);
    assert_non_null(v);
    amxc_var_t* const parameters = amxc_var_add_key(amxc_htable_t, &args, "parameters", NULL);
    assert_non_null(parameters);
    v = amxc_var_add_key(cstring_t, parameters, "Status", "Up");
    assert_non_null(v);

    call_xpon_mngr_pon_stat_function("dm_object_changed", &args);

    amxc_var_clean(&args);
    amxut_bus_handle_events();
}

/**
 * Check that tr181-xpon forces the ANI Status to NotPresent
 *
 * - Remove SFP (for a clean start)
 * - Create ONU.1
 * - Create ONU.1.ANI.1 with PONMode="XGS-PON" and SFPReferenceList="SFPs.SFPCage.1"
 *   => ONU.1.ANI.1.Status should be NotPresent because no SFP is present
 * - Simulate that a vendor module attempts to set XPON.ONU.1.ANI.1.Status to Up.
 *   The call to do that succeeds, but tr181-xpon should keep ONU.1.ANI.1.Status
 *   set to NotPresent (as no SFP is present).
 * - Insert XGS-PON SFP => ONU.1.ANI.1.Status should be Unknown
 * - Simulate that a vendor module attempts to set XPON.ONU.1.ANI.1.Status to Up.
 *   => XPON.ONU.1.ANI.1.Status should be Up: the PON mode of the SFP matches the
 *      PON mode of the ANI.
 * - Clean up: remove ONU (this also removes the ANI)
 */
void test_pon_mngr_forces_ani_status_to_not_present(UNUSED void** state) {
    const char* const ANI_PON_MODE = "XGS-PON";
    remove_sfp();
    add_onu("XPON.ONU", 1, "ONU-1");
    add_ani("XPON.ONU.1.ANI", 1, "ANI-1", ANI_PON_MODE, "SFPs.SFPCage.1");
    amxut_bus_handle_events();
    check_ani_status("NotPresent");
    attempt_setting_ani_status_to_up();
    check_ani_status("NotPresent");

    insert_sfp(ANI_PON_MODE);
    check_ani_status("Unknown");
    attempt_setting_ani_status_to_up();
    check_ani_status("Up");
    remove_onu();
}
