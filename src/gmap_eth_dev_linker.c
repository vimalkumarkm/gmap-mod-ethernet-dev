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

#include "gmap_eth_dev_linker.h"
#include <amxc/amxc_variant.h>
#include <amxc/amxc_macros.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <stdbool.h>

struct gmap_eth_dev_linker {
    gmap_query_t* query;

    /**
     * Mapping from device key to netdevindex of device's port (until we can look that up in NetDev)
     *
     * This mapping can be removed when gmap-ethernet-dev talks to NetDev instead of netlink.
     * Then this can just be looked up in NetDev.
     * See also HOP-1566.
     *
     * Values are of type @ref amxc_var_t which are of type @ref AMXC_VAR_ID_UINT32.
     */
    amxc_htable_t key_to_port_idx;
};

static void s_try_link_in_gmap(const amxc_var_t* port, const char* device_key) {
    const char* const port_key = GET_CHAR(port, "Key");
    const bool port_is_wifi = amxc_var_get_key(port, "BSSID", AMXC_VAR_FLAG_DEFAULT) != NULL;
    const char* link_type = port_is_wifi ? "wifi" : "ethernet";
    bool ok = false;
    when_null_trace(port, exit, ERROR, "NULL");
    when_str_empty_trace(device_key, exit, ERROR, "EMPTY");
    when_str_empty_trace(port_key, exit, ERROR, "EMPTY");

    ok = gmap_devices_setLink(port_key, device_key, link_type);
    when_false_trace(ok, exit, ERROR, "Failed to link %s<->%s", port_key, device_key);

exit:
    return;
}

/**
 * Link all devices that should be linked to given port.
 *
 * Useful if port exists later in gmap than when @gmap_eth_dev_linker_link was called.
 *
 * @param port_gmap_fields: of type @ref AMXC_VAR_ID_HTABLE with entries of type @ref amxc_var_t.
 *   Parameters of port in gmap. Not NULL.
 *   Must have NetDevIndex field.
 */
static void s_on_new_gmap_port(gmap_eth_dev_linker_t* linker, const char* port_gmap_key, amxc_var_t* port_gmap_fields) {
    uint32_t port_netdev_index = 0;
    when_null_trace(linker, exit, ERROR, "NULL");
    when_str_empty_trace(port_gmap_key, exit, ERROR, "EMPTY");
    when_null_trace(port_gmap_fields, exit, ERROR, "NULL");
    port_netdev_index = GET_UINT32(port_gmap_fields, "NetDevIndex");
    when_false_trace(port_netdev_index != 0, exit, ERROR, "NetDevIndex == 0 (query constraint violated?)");

    amxc_htable_for_each(it, &linker->key_to_port_idx) {
        const char* candidate_dev_key = amxc_htable_it_get_key(it);
        uint32_t candidate_port_idx = amxc_var_constcast(uint32_t, amxc_htable_it_get_data(it, amxc_var_t, hit));
        if(candidate_port_idx == port_netdev_index) {
            s_try_link_in_gmap(port_gmap_fields, candidate_dev_key);
            break;
        }
    }

exit:
    return;
}

static void s_remove_link_from_memory(gmap_eth_dev_linker_t* linker, const char* dev_key) {
    amxc_htable_it_t* port_idx_it = amxc_htable_take(&linker->key_to_port_idx, dev_key);
    if(port_idx_it != NULL) {
        amxc_var_t* port_idx_var = amxc_htable_it_get_data(port_idx_it, amxc_var_t, hit);
        amxc_var_delete(&port_idx_var);
    }
}

/**
 * Remember dev<->port link so we can link it in gmap at a later point in time.
 *
 * This function can be removed as soon as this information can be looked up in NetDev.
 */
static void s_add_link_in_memory(gmap_eth_dev_linker_t* linker, const char* dev_key, uint32_t port_netdev_idx) {
    amxc_var_t* port_netdev_idx_var = NULL;
    amxc_var_new(&port_netdev_idx_var);
    amxc_var_set_uint32_t(port_netdev_idx_var, port_netdev_idx);
    s_remove_link_from_memory(linker, dev_key);
    amxc_htable_insert(&linker->key_to_port_idx, dev_key, &port_netdev_idx_var->hit);
}

void gmap_eth_dev_linker_link(gmap_eth_dev_linker_t* linker, const amxc_var_t* port, uint32_t port_netdev_idx, const char* dev_key) {
    when_null_trace(linker, exit, ERROR, "NULL");
    when_str_empty_trace(dev_key, exit, ERROR, "EMPTY");
    when_false_trace(port_netdev_idx != 0, exit, ERROR, "Invalid argument");

    s_add_link_in_memory(linker, dev_key, port_netdev_idx);

    if(port) {
        s_try_link_in_gmap(port, dev_key);
    }

exit:
    return;
}

void gmap_eth_dev_linker_unlink(gmap_eth_dev_linker_t* linker, const amxc_var_t* port, uint32_t port_netdev_idx, const char* dev_key) {
    when_null_trace(linker, exit, ERROR, "NULL");
    when_str_empty_trace(dev_key, exit, ERROR, "EMPTY");
    when_false_trace(port_netdev_idx != 0, exit, ERROR, "Invalid argument");

    s_remove_link_from_memory(linker, dev_key);

    if(port) {
        const char* port_key = GET_CHAR(port, "Key");
        gmap_devices_unlink(port_key, dev_key);
    }

exit:
    return;
}

/**
 * Called when a port comes into existence in gmap.
 *
 * Implements @ref gmap_query_cb_t
 */
static void s_on_query_result(gmap_query_t* query, const char* port_gmap_key,
                              amxc_var_t* port_gmap_fields, gmap_query_action_t action) {
    gmap_eth_dev_linker_t* linker = query->data;
    when_null_trace(linker, exit, ERROR, "NULL");

    when_false_trace(action != gmap_query_error, exit, ERROR, "Error on query (%s)", port_gmap_key);
    when_true(action != gmap_query_expression_start_matching, exit);

    s_on_new_gmap_port(linker, port_gmap_key, port_gmap_fields);

exit:
    return;
}

void gmap_eth_dev_linker_new(gmap_eth_dev_linker_t** linker) {
    when_null_trace(linker, exit, ERROR, "NULL");
    *linker = calloc(1, sizeof(gmap_eth_dev_linker_t));
    when_null_trace(*linker, exit, ERROR, "Out of mem");
    amxc_htable_init(&(*linker)->key_to_port_idx, 16);
    (*linker)->query = gmap_query_open_ext("self interface && (eth || wifi) && .NetDevIndex != 0", "port-to-link-dev", s_on_query_result, *linker);
    if((*linker)->query == NULL) {
        SAH_TRACEZ_ERROR(ME, "Error: cannot init gmap query. Linking will be unreliable.");
    }


exit:
    return;
}

void gmap_eth_dev_linker_delete(gmap_eth_dev_linker_t** linker) {
    if((linker == NULL) || (*linker == NULL)) {
        return;
    }

    amxc_htable_clean(&(*linker)->key_to_port_idx, variant_htable_it_free);

    if((*linker)->query != NULL) {
        gmap_query_close((*linker)->query);
    }

    free(*linker);
    *linker = NULL;
}
