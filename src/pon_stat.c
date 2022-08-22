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

#include "pon_stat.h"

#include <amxc/amxc_macros.h> /* UNUSED */

#include "data_model.h"
#include "xpon_trace.h"


/**
 * Add an instance to the XPON DM.
 *
 * @param[in] args : must be htable with the keys 'path', 'index' and 'keys'.
 *                   The htable normally also has an entry with the key
 *                   'parameters'.
 *
 * @return 0 on success, else -1.
 */
int dm_instance_added(UNUSED const char* function_name,
                      amxc_var_t* args,
                      UNUSED amxc_var_t* ret) {

    SAH_TRACEZ_INFO(ME, "called");
    return dm_add_instance(args);
}

/**
 * Remove an instance from the XPON DM.
 *
 * @param[in] args : must be htable with the keys 'path' and 'index'
 *
 * @return 0 on success, else -1.
 */
int dm_instance_removed(UNUSED const char* function_name,
                        amxc_var_t* args,
                        UNUSED amxc_var_t* ret) {

    SAH_TRACEZ_INFO(ME, "called");
    return dm_remove_instance(args);
}

/**
 * Update one of more params of an object in the XPON DM.
 *
 * @param[in] args : must be htable with the keys 'path' and 'parameters'
 *
 * @return 0 on success, else -1.
 */
int dm_object_changed(UNUSED const char* function_name,
                      amxc_var_t* args,
                      UNUSED amxc_var_t* ret) {

    SAH_TRACEZ_INFO(ME, "called");
    return dm_change_object(args);
}

/**
 * Notify plugin an OMCI reset MIB message was received for an ONU.
 *
 * @param[in] args : must be htable with the key 'index'. The 'index' must
 *                   indicate for which XPON.ONU instance an OMCI reset MIB is
 *                   received.
 *
 * @return 0 on success, else -1.
 */
int omci_reset_mib(UNUSED const char* function_name,
                   amxc_var_t* args,
                   UNUSED amxc_var_t* ret) {

    SAH_TRACEZ_INFO(ME, "called");
    return dm_omci_reset_mib(args);
}

