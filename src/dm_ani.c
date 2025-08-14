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
#include "dm_ani.h"

/* System headers */

/* Other libraries' headers */
#include <amxc/amxc_macros.h>
#include <amxd/amxd_object_parameter.h>
#include <amxd/amxd_transaction.h>

/* Own headers */
#include "xpon_mngr.h" /* xpon_mngr_get_dm() */
#include "xpon_trace.h"

void dm_ani_set_operational_status(amxd_object_t* ani,
                                   operational_status_t status) {
    amxd_trans_t trans;
    amxd_trans_init(&trans);

    when_null(ani, exit);
    amxd_dm_t* const dm = xpon_mngr_get_dm();
    when_null(dm, exit);
    const char* const status_cstr = operational_status_to_string(status);
    when_null(status_cstr, exit);

    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(&trans, ani);
    amxd_trans_set_value(cstring_t, &trans, "Status", status_cstr);
    SAH_TRACEZ_DEBUG(ME, "Set ANI Status = %s", status_cstr);
    const amxd_status_t rc = amxd_trans_apply(&trans, dm);
    when_failed_trace(rc, exit, ERROR, "Failed to set Status to %s",
                      status_cstr);

exit:
    amxd_trans_clean(&trans);
}

pon_mode_t dm_ani_get_pon_mode(const amxd_object_t* ani) {
    pon_mode_t result = pon_mode_unknown;
    when_null(ani, exit);
    const amxc_var_t* const val = amxd_object_get_param_value(ani, "PONMode");
    when_null_trace(val, exit, ERROR, "Failed to get PONMode");
    const char* const mode = amxc_var_constcast(cstring_t, val);
    when_null_trace(mode, exit, ERROR, "Failed to get PONMode as cstring_t");
    result = string_to_pon_mode(mode);

exit:
    return result;
}

