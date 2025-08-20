/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2024 SoftAtHome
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

#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>

#include <amxc/amxc.h>        /* to satisfy amxp_signal.h */
#include <amxc/amxc_macros.h>
#include <amxp/amxp_signal.h> /* to satisfy amxo.h */
#include <amxo/amxo.h>

#include <debug/sahtrace.h>

#include "dm_actions.h" /* _read_param() */
#include "dm_events.h"  /* _onu_enable_changed() */
#include "xpon_mngr.h"  /* _xpon_mngr_main() */
#include "test_start_stop.h"


static amxd_dm_t dm;
static amxo_parser_t parser;

int test_setup(UNUSED void** state) {
    amxd_object_t* root_obj = NULL;
    const char* const definition_file = "../../odl/tr181-xpon_definition.odl";

    sahTraceOpen("mytest", 0);
    sahTraceSetLevel(500);
    sahTraceAddZone(500, "xpon");

    assert_int_equal(amxd_dm_init(&dm), amxd_status_ok);
    assert_int_equal(amxo_parser_init(&parser), 0);

    root_obj = amxd_dm_get_root(&dm);
    assert_non_null(root_obj);

    /* actions */
    assert_int_equal(amxo_resolver_ftab_add(&parser, "read_param", AMXO_FUNC(_read_param)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "lastchange_on_read", AMXO_FUNC(_lastchange_on_read)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "onu_destroyed", AMXO_FUNC(_onu_destroyed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "ethernet_uni_destroyed", AMXO_FUNC(_ethernet_uni_destroyed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "ani_destroyed", AMXO_FUNC(_ani_destroyed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "check_password", AMXO_FUNC(_check_password)), 0);

    /* events */
    assert_int_equal(amxo_resolver_ftab_add(&parser, "xpon_mngr_app_start", AMXO_FUNC(_xpon_mngr_app_start)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "onu_enable_changed", AMXO_FUNC(_onu_enable_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "ani_enable_changed", AMXO_FUNC(_ani_enable_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "ethernet_uni_added", AMXO_FUNC(_ethernet_uni_added)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "ani_added", AMXO_FUNC(_ani_added)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "ethernet_uni_status_changed", AMXO_FUNC(_ethernet_uni_status_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "ani_status_changed", AMXO_FUNC(_ani_status_changed)), 0);
    assert_int_equal(amxo_resolver_ftab_add(&parser, "password_changed", AMXO_FUNC(_password_changed)), 0);

    assert_int_equal(amxo_parser_parse_file(&parser, definition_file, root_obj), 0);

    return 0;
}

int test_teardown(UNUSED void** state) {
    amxo_parser_clean(&parser);
    amxd_dm_clean(&dm);

    return 0;
}

void test_start_plugin(UNUSED void** state) {
    const int rc = _xpon_mngr_main(0, &dm, &parser);
    assert_int_equal(rc, 0);
}

void test_invoke_main_entry_point_with_invalid_reason(UNUSED void** state) {
    const int invalid_reason = 99;
    const int rc = _xpon_mngr_main(invalid_reason, &dm, &parser);
    assert_int_equal(rc, 0);
}

void test_invoke_main_entry_point_with_invalid_args(UNUSED void** state) {
    int rc = _xpon_mngr_main(0, &dm, NULL);
    assert_int_equal(rc, 1);

    rc = _xpon_mngr_main(0, NULL, &parser);
    assert_int_equal(rc, 1);
}

void test_stop_plugin(UNUSED void** state) {
    const int rc = _xpon_mngr_main(1, &dm, &parser);
    assert_int_equal(rc, 0);
}
