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

/**
 * @file Please read documentation in `gmap_eth_dev_dhcp_reader.h`.
 */

#include "gmap_eth_dev_dhcp_reader.h"
#include "gmap_eth_dev_dhcp_server.h"
#include "gmap_eth_dev_dhcp_option.h"
#include "gmap_eth_dev_dhcp_ip.h"
#include "gmap_eth_dev_dhcp.h"
#include "gmap_eth_dev.h"
#include "gmap_eth_dev_includes.h"
#include "gmap_eth_dev_util.h"
#include <amxb/amxb_subscribe.h>
#include <amxd/amxd_object_event.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <amxb/amxb.h>
#include <amxd/amxd_path.h>
#include <netmodel/common_api.h>
#include <netmodel/client.h>
#include <arpa/inet.h>
#include <string.h>
#include <stdlib.h>

struct gmap_eth_dev_dhcp_reader {
    netmodel_query_t* netmodel_query;
    gmap_eth_dev_dhcp_server_t* dhcp_server;
    gmap_eth_dev_dhcp_pool_t* dhcp_pool;
    gmap_eth_dev_discoping_t* discoping;
    char* iface;
    gmap_eth_dev_dhcp_pool_subscription_t* pool_sub;
};

static void s_on_client_added(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                              const gmap_dhcp_client_t* client,
                              UNUSED void* priv) {
    UNUSED gmap_eth_dev_dhcp_reader_t* reader = priv;
    amxc_var_t values;
    bool exists = false;
    bool success;
    char* dev_key = NULL;

    amxc_var_init(&values);

    SAH_TRACEZ_INFO(ME, "%s client added {"
                    ".chaddr = '%s', .active = %d, .tr181 = '%s'}",
                    reader->iface,
                    client->chaddr, client->active, client->tr181_path);

    success = gmap_devices_createDeviceOrGetKey(&dev_key, &exists, client->chaddr,
                                                GMAP_DISCOVERY_SOURCE_DEVICE_DHCP,
                                                "lan edev mac physical ipv4 dhcp", true, NULL, NULL);
    when_false_trace(success, exit, ERROR, "%s Error creating device or getting key", client->chaddr);
    if(exists) {
        success = gmap_device_setTag(dev_key, "ipv4 dhcp", NULL, gmap_traverse_this);
        if(!success) {
            SAH_TRACEZ_ERROR(ME, "%s %s Error setting tag!", dev_key, client->chaddr);
        }
    }

    amxc_var_set_type(&values, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &values, "DHCPv4Client", client->tr181_path);

    success = gmap_device_set(dev_key, &values);
    if(!success) {
        SAH_TRACEZ_ERROR(ME, "%s %s Error setting DHCPv4Client='%s'!",
                         dev_key, client->chaddr, client->tr181_path);
    }

exit:
    amxc_var_clean(&values);
    free(dev_key);
}

static void s_on_client_removed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                const gmap_dhcp_client_t* client,
                                UNUSED void* priv) {
    UNUSED gmap_eth_dev_dhcp_reader_t* reader = priv;
    amxc_var_t values;
    char* dev_key = NULL;

    amxc_var_init(&values);

    SAH_TRACEZ_INFO(ME, "%s client removed {"
                    ".chaddr = '%s', .active = %d, .tr181 = '%s'}",
                    reader->iface,
                    client->chaddr, client->active, client->tr181_path);

    dev_key = gmap_devices_findByMac(client->chaddr);
    when_null(dev_key, exit);

    amxc_var_set_type(&values, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &values, "DHCPv4Client", "");

    if(!gmap_device_set(dev_key, &values)) {
        SAH_TRACEZ_ERROR(ME, "%s %s Error setting DHCPv4Client='%s'!",
                         dev_key, client->chaddr, client->tr181_path);
    }

exit:
    amxc_var_clean(&values);
    free(dev_key);
}

static void s_client_foreach_address_cb(const gmap_dhcp_client_t* client,
                                        const gmap_dhcp_address_t* address,
                                        UNUSED void* priv) {
    gmap_eth_dev_dhcp_ip_on_active_change(client->chaddr, address->ip_address, client->active);
}

static void s_on_client_changed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                const gmap_dhcp_client_t* client,
                                void* priv) {
    gmap_eth_dev_dhcp_reader_t* reader = priv;
    SAH_TRACEZ_INFO(ME, "%s client changed {"
                    ".chaddr = '%s', .active = %d, .tr181 = '%s'}",
                    reader->iface,
                    client->chaddr, client->active, client->tr181_path);
    // Only the active state could have changed here. The paths are fixed and a
    // different mac is interpreted as removing a client and adding a new one.
    gmap_eth_dev_dhcp_server_client_foreach_address(client, s_client_foreach_address_cb, reader);
}

static void s_on_client_address_added(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                      const gmap_dhcp_client_t* client,
                                      const gmap_dhcp_address_t* address,
                                      bool recent,
                                      void* priv) {
    gmap_eth_dev_dhcp_reader_t* reader = priv;
    SAH_TRACEZ_INFO(ME, "%s %sclient addr added {"
                    ".chaddr = '%s', .active = %d, .tr181 = '%s', "
                    ".ipaddr = '%s', .static = %d}",
                    reader->iface, recent ? "recent" : "",
                    client->chaddr, client->active, client->tr181_path,
                    address->ip_address, address->is_static);
    gmap_eth_dev_dhcp_ip_on_add_or_update(reader->discoping, client->chaddr,
                                          client->active, address->is_static,
                                          address->ip_address, recent);
}

static void s_on_client_address_removed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                        const gmap_dhcp_client_t* client,
                                        const gmap_dhcp_address_t* address,
                                        bool replaced,
                                        void* priv) {
    gmap_eth_dev_dhcp_reader_t* reader = priv;
    SAH_TRACEZ_INFO(ME, "%s client addr removed {"
                    ".chaddr = '%s', .active = %d, .tr181 = '%s', "
                    ".ipaddr = '%s', .static = %d} for replacement? %d",
                    reader->iface,
                    client->chaddr, client->active, client->tr181_path,
                    address->ip_address, address->is_static,
                    replaced);
    if(replaced) {
        gmap_eth_dev_discoping_verify(reader->discoping, address->ip_address, client->chaddr);
    } else {
        gmap_eth_dev_dhcp_ip_on_delete(client->chaddr, address->ip_address);
    }
}

static void s_on_client_address_changed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                        const gmap_dhcp_client_t* client,
                                        const gmap_dhcp_address_t* address,
                                        void* priv) {
    UNUSED gmap_eth_dev_dhcp_reader_t* reader = priv;
    SAH_TRACEZ_INFO(ME, "%s client addr changed {"
                    ".chaddr = '%s', .active = %d, .tr181 = '%s', "
                    ".ipaddr = '%s', .static = %d}",
                    reader->iface,
                    client->chaddr, client->active, client->tr181_path,
                    address->ip_address, address->is_static);
    gmap_eth_dev_dhcp_ip_on_static(client->chaddr, address->ip_address, address->is_static);
}

static void s_on_client_option_added(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                     const gmap_dhcp_client_t* client,
                                     const gmap_dhcp_option_t* option,
                                     void* priv) {
    UNUSED gmap_eth_dev_dhcp_reader_t* reader = priv;
    SAH_TRACEZ_INFO(ME, "%s client option added {"
                    ".chaddr = '%s', .active = %d, .tr181 = '%s', "
                    ".tag = %" PRIu32 ", .value = '%s'}",
                    reader->iface,
                    client->chaddr, client->active, client->tr181_path,
                    option->tag, option->value);
    gmap_eth_dev_dhcp_option_on_add_or_change(client->chaddr, option->tag, option->value);
}

static void s_on_client_option_changed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                       const gmap_dhcp_client_t* client,
                                       const gmap_dhcp_option_t* option,
                                       void* priv) {
    UNUSED gmap_eth_dev_dhcp_reader_t* reader = priv;
    SAH_TRACEZ_INFO(ME, "%s client option changed {"
                    ".chaddr = '%s', .active = %d, .tr181 = '%s', "
                    ".tag = %" PRIu32 ", .value = '%s'}",
                    reader->iface,
                    client->chaddr, client->active, client->tr181_path,
                    option->tag, option->value);
    gmap_eth_dev_dhcp_option_on_add_or_change(client->chaddr, option->tag, option->value);
}

static void s_pool_match_cb(UNUSED gmap_eth_dev_dhcp_pool_t* pool,
                            const char* path,
                            const char* iface,
                            bool matching,
                            void* const priv) {
    gmap_eth_dev_dhcp_reader_t* reader = (gmap_eth_dev_dhcp_reader_t*) priv;

    when_null_trace(reader, exit, ERROR, "NULL argument");
    when_null_trace(path, exit, ERROR, "NULL argument");
    when_null_trace(iface, exit, ERROR, "NULL argument");

    SAH_TRACEZ_INFO(ME, "Found interface '%s' at pool '%s' matching %d", iface, path, matching);

    if(matching) {
        gmap_eth_dev_dhcp_server_add_pool(reader->dhcp_server, path);
    } else {
        gmap_eth_dev_dhcp_server_remove_pool(reader->dhcp_server, path);
    }

exit:
    return;
}

static void s_query_iface_callback(const char* sig_name, const amxc_var_t* data, void* priv) {
    gmap_eth_dev_dhcp_reader_t* reader = (gmap_eth_dev_dhcp_reader_t*) priv;
    const char* iface = NULL;

    when_null_trace(sig_name, exit, ERROR, "NULL argument");
    when_null_trace(data, exit, ERROR, "NULL argument");
    when_null_trace(reader, exit, ERROR, "NULL argument");

    iface = amxc_var_constcast(cstring_t, data);
    when_str_empty_trace(iface, exit, ERROR, "Null or non-string argument");

    if(reader->iface != NULL) {
        when_true(iface != NULL && strcmp(reader->iface, iface) == 0, exit);

        gmap_eth_dev_dhcp_pool_unsubscribe(reader->pool_sub);
        reader->pool_sub = NULL;

        free(reader->iface);
        reader->iface = NULL;
    }
    if(iface != NULL) {
        reader->iface = strdup(iface);
        when_null_trace(reader->iface, exit, ERROR, "Out of memory");

        reader->pool_sub = gmap_eth_dev_dhcp_pool_subscribe(reader->dhcp_pool, reader->iface, s_pool_match_cb, reader);
    }

exit:
    return;
}

static void s_query_iface(gmap_eth_dev_dhcp_reader_t* reader, gmap_eth_dev_bridge_t* bridge) {
    const char* intf = gmap_eth_dev_bridge_get_key(bridge);
    uint32_t proto = gmap_eth_dev_bridge_get_protocol_family(bridge);
    amxc_string_t subscriber;

    amxc_string_init(&subscriber, 0);
    when_not_null_trace(reader->netmodel_query, exit, ERROR,
                        "Double netmodel query for %s protocol %d",
                        intf, proto);

    when_str_empty_trace(intf, exit, ERROR, "Null bridge key");
    amxc_string_setf(&subscriber, "gmap-mod-eth-dev_%s_%d", intf, proto);

    reader->netmodel_query = netmodel_openQuery_getFirstParameter(intf,
                                                                  amxc_string_get(&subscriber, 0),
                                                                  "InterfacePath",
                                                                  "ip",
                                                                  "up",
                                                                  s_query_iface_callback,
                                                                  reader);
    when_null_trace(reader->netmodel_query, exit, ERROR,
                    "Failed to create netmodel query for %s protocol %d",
                    intf, proto);

exit:
    amxc_string_clean(&subscriber);
}

void gmap_eth_dev_dhcp_reader_new(gmap_eth_dev_dhcp_reader_t** reader,
                                  gmap_eth_dev_bridge_t* bridge,
                                  gmap_eth_dev_dhcp_pool_t* pool) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    uint32_t protocol_family = 0;
    gmap_dhcp_server_cbs_t cbs = {
        .on_client_added = s_on_client_added,
        .on_client_removed = s_on_client_removed,
        .on_client_changed = s_on_client_changed,
        .on_client_address_added = s_on_client_address_added,
        .on_client_address_removed = s_on_client_address_removed,
        .on_client_address_changed = s_on_client_address_changed,
        .on_client_option_added = s_on_client_option_added,
        /* Don't remove options from clients. */
        .on_client_option_removed = NULL,
        .on_client_option_changed = s_on_client_option_changed,
        /* Don't create devices for static addresses without lease.
         * Lease static is handled by on_client_address_* */
        .on_static_address_added = NULL,
        .on_static_address_removed = NULL,
        .on_static_address_changed = NULL,
    };

    when_null_trace(reader, exit, ERROR, "NULL argument");
    when_null_trace(bridge, exit, ERROR, "NULL argument");
    when_null_trace(pool, exit, ERROR, "NULL argument");

    protocol_family = gmap_eth_dev_bridge_get_protocol_family(bridge);
    when_false_trace(protocol_family == AF_INET, exit, ERROR, "Invalid protocol family %d, expected %d", protocol_family, AF_INET);

    discoping = gmap_eth_dev_bridge_get_discoping(bridge);
    when_null_trace(discoping, exit, ERROR, "NULL");

    *reader = (gmap_eth_dev_dhcp_reader_t*) calloc(1, sizeof(gmap_eth_dev_dhcp_reader_t));
    when_null_trace(*reader, exit, ERROR, "Out of mem");

    (*reader)->discoping = discoping;
    (*reader)->dhcp_pool = pool;
    gmap_eth_dev_dhcp_server_new(&(*reader)->dhcp_server, gmap_eth_dev_get_ctx_dhcp(), &cbs, *reader);
    when_null_trace((*reader)->dhcp_server, exit, ERROR, "Failed to create dhcp server");
    s_query_iface(*reader, bridge);

exit:
    return;
}

void gmap_eth_dev_dhcp_reader_delete(gmap_eth_dev_dhcp_reader_t** reader) {
    if((reader == NULL) || (*reader == NULL)) {
        return;
    }

    gmap_eth_dev_dhcp_server_delete(&(*reader)->dhcp_server);
    if((*reader)->netmodel_query != NULL) {
        netmodel_closeQuery((*reader)->netmodel_query);
    }
    if((*reader)->iface != NULL) {
        gmap_eth_dev_dhcp_pool_unsubscribe((*reader)->pool_sub);
        (*reader)->pool_sub = NULL;
        free((*reader)->iface);
    }

    free(*reader);
    *reader = NULL;
}
