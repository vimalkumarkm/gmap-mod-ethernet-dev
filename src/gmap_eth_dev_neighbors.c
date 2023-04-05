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

#include "gmap_eth_dev_neighbors.h"
#include "gmap_eth_dev_discoping.h"
#include "gmap_eth_dev.h"
#include "gmap_eth_dev_includes.h"
#include "gmap_eth_dev_util.h"

#include <gmap/gmap_devices.h>
#include <gmap/gmap_device.h>
#include <gmap/gmap_ipaddress.h>
#include <amxc/amxc_htable.h>
#include <amxc/amxc_variant.h>
#include <amxd/amxd_path.h>
#include <amxb/amxb_subscription.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <malloc.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <amxc/amxc_macros.h>

/** Discovery source for devices (not for IP) */
#define GMAP_DISCOVERY_SOURCE_DEVICE_NEIGHBORS "neigh"

struct gmap_eth_dev_neighbors {
    amxb_subscription_t* subscription;
    gmap_eth_dev_discoping_t* discoping;
};

static void s_add_ip(gmap_eth_dev_discoping_t* discoping, const char* mac, const char* ip, bool certainly_reachable) {
    bool ok = false;
    char* dev_key = NULL;
    bool dev_already_existed = false;
    bool ip_already_existed = false;
    when_null_trace(mac, exit, ERROR, "NULL argument");
    when_null_trace(ip, exit, ERROR, "NULL argument");
    when_null_trace(discoping, exit, ERROR, "NULL argument");
    when_false_trace(0 != strcmp("0.0.0.0", ip), exit, ERROR, "Invalid IP");

    ok = gmap_devices_createDeviceOrGetKey(&dev_key, &dev_already_existed, mac, GMAP_DISCOVERY_SOURCE_DEVICE_NEIGHBORS,
                                           "lan edev mac physical ipv4 ipv6", true, NULL, NULL);
    when_false_trace(ok, exit, ERROR, "Failed to create/get a gmap device");
    when_str_empty_trace(dev_key, exit, ERROR, "Device create/get did not yield key");

    if(dev_already_existed) {
        ok = gmap_device_setTag(dev_key, "ipv4 ipv6", NULL, gmap_traverse_this);
        if(!ok) {
            SAH_TRACEZ_ERROR(ME, "%s %s Error setting tag!", dev_key, mac);
        }
    }

    ip_already_existed = gmap_eth_dev_util_does_ip_exists_in_gmap(dev_key, ip);
    when_true(ip_already_existed, exit);

    if(certainly_reachable) {
        amxd_status_t status = gmap_ip_device_add_address(dev_key, gmap_ip_family(ip), ip,
                                                          gmap_eth_dev_util_scope_of_ip(ip), GMAP_IP_STATUS_REACHABLE, gmap_eth_dev_discoping_ip_disco_source(gmap_ip_family(ip), ip), false);
        when_failed_trace(status, exit, ERROR, "Failed to add IPAddress %s (mib_ip inactive?)", ip);
        SAH_TRACEZ_INFO(ME, "%s: Added IPAddress %s", dev_key, ip);
        gmap_eth_dev_discoping_mark_seen(discoping, ip, mac);
    } else {
        gmap_eth_dev_discoping_verify(discoping, ip, mac);
    }

exit:
    free(dev_key);
}

static void s_subscription_callback(const char* const sig_name UNUSED,
                                    const amxc_var_t* const data,
                                    void* const priv) {
    gmap_eth_dev_neighbors_t* neighbors = priv;
    const char* dev_mac = NULL;
    const char* dev_ip = NULL;
    const char* family = NULL;
    const char* state = NULL;
    amxc_var_t ret;
    amxc_var_init(&ret);
    const amxc_var_t* params = NULL;
    when_null_trace(neighbors, exit, ERROR, "NULL");

    if(0 == strcmp(GETP_CHAR(data, "notification"), "dm:object-changed")) {
        int status = -1;
        state = GETP_CHAR(data, "parameters.State.to");
        when_false(state != NULL && 0 == strcmp(state, "reachable"), exit);
        status = amxb_get(gmap_eth_dev_get_ctx_netdev(), GETP_CHAR(data, "object"), 0, &ret, GMAP_ETH_DEV_BUS_TIMEOUT_SEC);
        when_failed_trace(status, exit, ERROR, "amxb_get() failed (%d)", status);
        params = amxc_var_get_first(amxc_var_get_first(&ret));
    } else {
        params = GETP_ARG(data, "parameters");
    }

    state = GETP_CHAR(params, "State");
    when_str_empty_trace(state, exit, ERROR, "Empty state");
    when_false(0 == strcmp(state, "reachable"), exit);

    family = GETP_CHAR(params, "Family");
    when_str_empty_trace(family, exit, ERROR, "Empty family");
    when_false(0 == strcmp(family, "ipv4"), exit); // only ipv4 supported for now.

    dev_mac = GETP_CHAR(params, "LLAddress");
    when_str_empty_trace(dev_mac, exit, ERROR, "Empty mac");

    dev_ip = GETP_CHAR(params, "Dst");
    when_str_empty_trace(dev_ip, exit, ERROR, "Empty IP");

    s_add_ip(neighbors->discoping, dev_mac, dev_ip, true);

exit:
    amxc_var_clean(&ret);
    return;
}

static void s_subscribe(gmap_eth_dev_neighbors_t* neighbors) {
    int status = amxb_subscription_new(&neighbors->subscription, gmap_eth_dev_get_ctx_netdev(),
                                       "NetDev.Link.[Kind == 'bridge'].Neigh.",
                                       "notification in ['dm:instance-added', 'dm:object-changed']",
                                       s_subscription_callback, neighbors);
    when_failed_trace(status, exit, ERROR, "Error subscribing to NetDev");
exit:
    return;
}

static void s_initial_populate(gmap_eth_dev_neighbors_t* neighbors) {
    int status = -1;
    amxc_var_t ret;
    const amxc_var_t* netdev_dm = NULL;
    amxc_var_init(&ret);
    status = amxb_get(gmap_eth_dev_get_ctx_netdev(), "NetDev.Link.[Kind == 'bridge'].Neigh.", 1,
                      &ret, GMAP_ETH_DEV_BUS_TIMEOUT_SEC);
    when_failed_trace(status, exit, ERROR, "amxb_get() failed (%d)", status);
    netdev_dm = amxc_var_get_first(&ret);
    amxc_htable_for_each(it, amxc_var_constcast(amxc_htable_t, netdev_dm)) {
        const amxc_var_t* params = amxc_htable_it_get_data(it, amxc_var_t, hit);
        const char* ip = GET_CHAR(params, "Dst");
        const char* mac = GET_CHAR(params, "LLAddress");
        const char* family = GET_CHAR(params, "Family");
        const char* state = GET_CHAR(params, "State");
        // note: state == NULL can happen when htable item is `NetDev.Link.2.Neigh. = {}`
        if((state == NULL) || (0 != strcmp("reachable", state))) {
            continue;
        }
        if((ip == NULL) || (mac == NULL) || (family == NULL)) {
            SAH_TRACEZ_ERROR(ME, "NULL ip/mac/family when not in error state");
            continue;
        }
        if(0 != strcmp("ipv4", family)) {
            continue; // only ipv4 supported for now
        }

        s_add_ip(neighbors->discoping, mac, ip, false);

    }
exit:
    amxc_var_clean(&ret);
}

void gmap_eth_dev_neighbors_new(gmap_eth_dev_neighbors_t** neighbors, gmap_eth_dev_discoping_t* discoping) {
    when_null_trace(neighbors, exit, ERROR, "NULL");
    when_null_trace(discoping, exit, ERROR, "NULL");
    *neighbors = calloc(1, sizeof(gmap_eth_dev_neighbors_t));
    when_null_trace(*neighbors, exit, ERROR, "Out of mem");
    (*neighbors)->discoping = discoping;

    s_subscribe(*neighbors);
    s_initial_populate(*neighbors);

exit:
    return;
}

void gmap_eth_dev_neighbors_delete(gmap_eth_dev_neighbors_t** neighbors) {
    if((neighbors == NULL) || (*neighbors == NULL)) {
        return;
    }

    amxb_subscription_delete(&(*neighbors)->subscription);
    free(*neighbors);
    *neighbors = NULL;
}

