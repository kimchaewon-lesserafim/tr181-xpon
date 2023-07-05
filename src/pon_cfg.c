
#include "pon_cfg.h"

#include "xpon_trace.h"

#include "data_model.h"
#include <amxc/amxc.h>

/**
 * Allow vendor module for ask a parameters value from the data model.
 *
 * @param[in] path     path of the object containing the parameter
 * @param[in] args     htable of function arguments. The following
 *                     keys are required:
 *                          path (cstring): path to object containing the parameter
 *                          name (cstring): parameter name
 * @param[in,out] ret  function returns result via this parameter. This will
 *                     be a variant with the type matching the data model.
 * *
 * @return 0 on success, -1 upon error
 */
int pon_cfg_get_param_value(const char* function_name,
                            amxc_var_t* args,
                            amxc_var_t* ret) {

    const char* const path = GET_CHAR(args, "path");
    const char* const name = GET_CHAR(args, "name");

    SAH_TRACEZ_DEBUG(ME, "func='%s' path='%s', name='%s'", function_name, path, name);

    if(!dm_get_param(path, name, ret)) {
        SAH_TRACEZ_ERROR(ME, "failed to retrieve %s from DM", name);
        return -1;
    }

    return 0;
}