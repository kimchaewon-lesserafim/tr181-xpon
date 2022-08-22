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

#include "restore_to_hal.h"

#include <stdlib.h> /* free() */
#include <string.h> /* strcmp() */

#include <amxc/amxc_macros.h>
#include <amxc/amxc.h>
#include <amxp/amxp_timer.h>

#include "pon_ctrl.h"           /* pon_ctrl_set_enable() */
#include "xpon_mgr_constants.h" /* SHORT_TIMEOUT_MS */
#include "xpon_trace.h"

/* List of tasks of type rth_task_t */
static amxc_llist_t s_rth_tasks;

/* Timer to process tasks in s_rth_tasks */
static amxp_timer_t* s_timer_handle_rth_tasks = NULL;

/**
 * Task to enable an object in the HAL.
 *
 * - path: path of object to be enabled, e.g. "XPON.ONU.1"
 * - it: iterator to put it in s_rth_tasks
 */
typedef struct _rth_task {
    amxc_string_t path;
    amxc_llist_it_t it;
} rth_task_t;


static void rth_task_clean(rth_task_t* const task) {
    amxc_string_clean(&task->path);
}

/**
 * Create task and append it to 's_rth_tasks'.
 *
 * If it fails to create the task or to append the task to 's_rth_tasks', the
 * function is a no-op.
 *
 * @return task created on success, else NULL
 */
static rth_task_t* rth_task_create(const char* const path) {

    rth_task_t* task = (rth_task_t*) calloc(1, sizeof(rth_task_t));
    when_null_trace(task, exit, ERROR, "Failed to allocate memory");

    amxc_string_init(&task->path, 0);
    amxc_string_set(&task->path, path);

    if(amxc_llist_append(&s_rth_tasks, &task->it)) {
        SAH_TRACEZ_ERROR(ME, "Failed to append task to 's_rth_tasks'");
        SAH_TRACEZ_ERROR(ME, "   path='%s'", path);
        rth_task_clean(task);
        free(task);
        task = NULL;
    }

exit:
    return task;
}

static void rth_task_delete(amxc_llist_it_t* hit) {
    rth_task_t* task = amxc_container_of(hit, rth_task_t, it);
    const char* path = amxc_string_get(&task->path, 0);
    SAH_TRACEZ_DEBUG(ME, "path='%s'", path);
    rth_task_clean(task);
    free(task);
}

/**
 * Handle all tasks in the list s_rth_tasks and then clear the list.
 *
 * Handling a task is calling pon_ctrl_set_enable() for the path/object in the
 * task.
 */
static void handle_rth_tasks(UNUSED amxp_timer_t* timer, UNUSED void* priv) {

    if(amxc_llist_is_empty(&s_rth_tasks)) {
        SAH_TRACEZ_WARNING(ME, "No tasks");
        return;
    }

    rth_task_t* task;
    const char* path;
    amxc_llist_iterate(it, &s_rth_tasks) {
        task = amxc_llist_it_get_data(it, rth_task_t, it);
        path = amxc_string_get(&task->path, 0);
        pon_ctrl_set_enable(path, /*enable=*/ true);
    }
    amxc_llist_clean(&s_rth_tasks, rth_task_delete);
}


void rth_init(void) {
    amxc_llist_init(&s_rth_tasks);

    if(amxp_timer_new(&s_timer_handle_rth_tasks, handle_rth_tasks, NULL)) {
        SAH_TRACEZ_ERROR(ME, "Failed to create timer to handle tasks");
    }
}

void rth_cleanup(void) {
    if(!amxc_llist_is_empty(&s_rth_tasks)) {
        /* Normally s_rth_tasks should be empty upon stopping */
        SAH_TRACEZ_WARNING(ME, "size(s_rth_tasks)=%zd != 0",
                           amxc_llist_size(&s_rth_tasks));
        amxc_llist_clean(&s_rth_tasks, rth_task_delete);
    }
    amxp_timer_delete(&s_timer_handle_rth_tasks);
}

/**
 * Schedule task to enable an object in the HAL.
 *
 * @param[in] object  object path, e.g. "XPON.ONU.1"
 *
 * The function creates a task to enable the object in the HAL, appends it to
 * the list of tasks managed by this restore_to_hal part, and starts the timer
 * to handle all tasks in that list.
 */
void rth_schedule_enable(const char* const object) {

    SAH_TRACEZ_DEBUG(ME, "object='%s'", object);

    when_null_trace(s_timer_handle_rth_tasks, exit, ERROR, "No timer");

    if(rth_task_create(object) != NULL) {
        amxp_timer_start(s_timer_handle_rth_tasks, SHORT_TIMEOUT_MS);
    }

exit:
    return;
}

/**
 * Remove task to enable an object in the HAL if such task exists.
 *
 * @param[in] object object path, e.g. "XPON.ONU.1"
 */
void rth_disable(const char* const object) {
    if(amxc_llist_is_empty(&s_rth_tasks)) {
        return;
    }
    rth_task_t* task;
    const char* path;
    amxc_llist_for_each(it, &s_rth_tasks) {
        task = amxc_llist_it_get_data(it, rth_task_t, it);
        path = amxc_string_get(&task->path, 0);
        if(strcmp(object, path) == 0) {
            amxc_llist_it_take(it);
            rth_task_delete(it);
            break; /* out of iteration over s_rth_tasks */
        }
    }
}

