/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2023 SoftAtHome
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

#include "gmap_eth_dev_bridgesseen.h"
#include "gmap_eth_dev_includes.h"
#include <gmap/extensions/ip/gmap_ext_ipaddress.h>

#include <gmap/gmap_main.h>
#include <gmap/gmap_devices_flags.h>
#include <gmap/gmap_devices.h>
#include <gmap/gmap_device.h>
#include <gmap/gmap_config.h>
#include "gmap_eth_dev.h"

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <malloc.h>
#include <amxb/amxb_subscribe.h>
#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>

#include <arpa/inet.h>
#include <string.h>
#include <inttypes.h>

#define NB_IP_PROTOCOLS 2
static const char* const ip_protocols[NB_IP_PROTOCOLS] = {"ipv4", "ipv6"};

typedef struct {
    amxc_htable_it_t it;
} bridge_seen_t;

/** @implements amxc_htable_it_delete_t */
static void s_bridge_seen_delete(UNUSED const char* key, amxc_htable_it_t* it) {
    bridge_seen_t* bridge_seen = amxc_htable_it_get_data(it, bridge_seen_t, it);
    free(bridge_seen);
}

struct gmap_eth_dev_bridgesseen {
    /**
     * Per IP family, set of bridges that we've seen and attempted to open sockets for
     * (or NULL if all bridges were seen).
     *
     * This is used to check if we've seen all bridges that we should have seen. When we've seen
     * all of them, discoping is ready to be used. Before, discoping is not ready to be used,
     * because we can't verify if an IP is up without having opened the socket to send ARP/NDP.
     * So before all sockets are seen, we should not call functions like gmap_eth_dev_discoping_verify,
     * because that function can conclude the IP is not reachable on all open sockets - while
     * not all needed sockets are opened yet.
     * The mechanism to prevent such functions are called, is simply to defer initialising
     * the "classes" that can call them, until all bridges we expect to see are seen.
     * Note that discoping itself will find new IPs on the already-opened sockets before all
     * sockets are opened, but that's fine because those IPs are reachable over the already-opened
     * sockets.
     *
     * Note that we cannot simply reuse the bookkeeping of opened sockets for this, since opening
     * a socket can fail. So a bridge for which opening the socket failed is not in the list of
     * opened sockets, but must be in the list of bridges that are seen.
     *
     * Key of the array is which IP protocol we're talking about (ipv4, ipv6).
     * Elements in the array are hashtable. In the hashtable, the key is the gmap name/key/alias of
     * the bridge that is seen, value is @ref bridge_seen_t
     */
    amxc_htable_t* bridges_seen[NB_IP_PROTOCOLS];

    bool all_seen;
};

static bool s_ip_protocol_name_to_index(const char* ip_protocol_name, int* target_index) {
    when_str_empty_trace(ip_protocol_name, exit, ERROR, "NULL/Empty argument");
    when_null_trace(target_index, exit, ERROR, "NULL argument");
    for(int i = 0; i < NB_IP_PROTOCOLS; i++) {
        if(0 == strcmp(ip_protocol_name, ip_protocols[i])) {
            *target_index = i;
            return true;
        }
    }

exit:
    return false;
}

void gmap_eth_dev_bridgesseen_new(gmap_eth_dev_bridgesseen_t** bridgesseen) {
    int status = -1;
    when_null_trace(bridgesseen, error, ERROR, "NULL argument");
    *bridgesseen = (gmap_eth_dev_bridgesseen_t*) calloc(1, sizeof(gmap_eth_dev_bridgesseen_t));
    when_null_trace(*bridgesseen, error, ERROR, "Out of mem");
    bool ok = false;

    for(int i = 0; i < NB_IP_PROTOCOLS; i++) {
        status = amxc_htable_new(&(*bridgesseen)->bridges_seen[i], 4);
        when_failed_trace(status, error, ERROR, "Out of mem");
    }

    ok = gmap_config_load(GMAP_CONFIG_MODULE_NAME);
    if(!ok) {
        SAH_TRACEZ_ERROR(ME, "Error loading config " GMAP_CONFIG_MODULE_NAME);
    }

    return;
error:
    gmap_eth_dev_bridgesseen_delete(bridgesseen);
}

void gmap_eth_dev_bridgesseen_delete(gmap_eth_dev_bridgesseen_t** bridgesseen) {
    if((bridgesseen == NULL) || (*bridgesseen == NULL)) {
        return;
    }

    for(int i = 0; i < NB_IP_PROTOCOLS; i++) {
        amxc_htable_delete(&(*bridgesseen)->bridges_seen[i], s_bridge_seen_delete);
    }

    free(*bridgesseen);
    *bridgesseen = NULL;
}

amxc_var_t* gmap_eth_dev_bridgesseen_get_bridges_to_wait_for(const char* ip_protocol_name) {
    amxc_string_split_status_t status = AMXC_ERROR_STRING_SPLIT_INVALID_INPUT;
    amxc_var_t* bridges_list_of_var_of_csv = NULL;
    const char* bridges_csv = NULL;
    amxc_var_t* bridges_list_of_cstr = NULL;
    amxc_var_t list_csv_amxstr;
    amxc_string_t bridges_amxstr_of_csv;
    amxc_string_t config_parameter;
    amxc_var_init(&list_csv_amxstr);
    amxc_string_init(&bridges_amxstr_of_csv, 0);
    amxc_string_init(&config_parameter, 32);
    when_str_empty_trace(ip_protocol_name, exit, ERROR, "NULL/Empty parameter");

    amxc_string_setf(&config_parameter, "%s%s", GMAP_CONFIG_BRIDGES_PREFIX, ip_protocol_name);

    bridges_list_of_var_of_csv = gmap_config_get(GMAP_CONFIG_MODULE_NAME, amxc_string_get(&config_parameter, 0));
    bridges_csv = GETI_CHAR(bridges_list_of_var_of_csv, 0);
    when_null_trace(bridges_csv, exit, ERROR,
                    "Error retrieving config value '%s' for module " GMAP_CONFIG_MODULE_NAME,
                    amxc_string_get(&config_parameter, 0));

    amxc_string_set(&bridges_amxstr_of_csv, bridges_csv);
    amxc_var_new(&bridges_list_of_cstr);
    status = amxc_string_csv_to_var(&bridges_amxstr_of_csv, bridges_list_of_cstr, NULL);
    when_failed_trace(status, error, ERROR, "Failed to split csv %s", bridges_csv);

    goto exit;
error:
    amxc_var_delete(&bridges_list_of_cstr);

exit:
    amxc_string_clean(&config_parameter);
    amxc_string_clean(&bridges_amxstr_of_csv);
    amxc_var_delete(&bridges_list_of_var_of_csv);
    return bridges_list_of_cstr;
}

bool gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(gmap_eth_dev_bridgesseen_t* bridgesseen) {
    bool retval = false;
    amxc_var_t* wait_for_bridges = NULL;
    when_null_trace(bridgesseen, exit, ERROR, "NULL argument");
    if(bridgesseen->all_seen) {
        return true;
    }

    for(int i = 0; i < NB_IP_PROTOCOLS; i++) {
        wait_for_bridges = gmap_eth_dev_bridgesseen_get_bridges_to_wait_for(ip_protocols[i]);

        amxc_var_for_each(bridge_var, wait_for_bridges) {
            const char* bridge = GET_CHAR(bridge_var, NULL);
            amxc_htable_it_t* it = amxc_htable_get(bridgesseen->bridges_seen[i], bridge);
            when_null(it, exit);
        }

        amxc_var_delete(&wait_for_bridges);
    }

    retval = true;
    bridgesseen->all_seen = true;
    for(int i = 0; i < NB_IP_PROTOCOLS; i++) {
        amxc_htable_delete(&bridgesseen->bridges_seen[i], s_bridge_seen_delete);
    }

    gmap_eth_dev_init_after_bridges();

exit:
    amxc_var_delete(&wait_for_bridges);
    return retval;
}

/**
 *
 * @param bridge: netdevname of the bridge
 */
void gmap_eth_dev_bridgesseen_mark_seen(gmap_eth_dev_bridgesseen_t* bridgesseen, const char* bridge_key, const char* ip) {
    bridge_seen_t* bridge_seen = NULL;
    amxc_htable_it_t* it = NULL;
    bool ok = false;
    int ip_protocol_index = -1;
    when_null_trace(bridgesseen, exit, ERROR, "NULL argument");
    when_str_empty_trace(bridge_key, exit, ERROR, "NULL/empty argument");
    when_str_empty_trace(ip, exit, ERROR, "NULL/empty argument");
    when_true(bridgesseen->all_seen, exit);
    ok = s_ip_protocol_name_to_index(gmap_ip_family_id2string(gmap_ip_family(ip)), &ip_protocol_index);
    when_false_trace(ok, exit, ERROR, "Unknown IP protocol for IP %s", ip);

    it = amxc_htable_get(bridgesseen->bridges_seen[ip_protocol_index], bridge_key);
    if(it != NULL) {
        bridge_seen = amxc_htable_it_get_data(it, bridge_seen_t, it);
    }
    if(bridge_seen == NULL) {
        bridge_seen = calloc(1, sizeof(bridge_seen_t));
        when_null_trace(bridge_seen, exit, ERROR, "Out of mem");
        amxc_htable_insert(bridgesseen->bridges_seen[ip_protocol_index], bridge_key, &bridge_seen->it);
        gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(bridgesseen);
    }

exit:
    return;
}

