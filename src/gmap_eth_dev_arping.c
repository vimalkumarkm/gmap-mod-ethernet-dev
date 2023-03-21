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

#include "gmap_eth_dev_arping.h"
#include "gmap_eth_dev_includes.h"
#include <gmap/gmap_ipquery.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <gmap/extensions/gmap_ext_arping.h>
#include <gmap/gmap_query.h>
#include <gmap/gmap_devices.h>
#include <gmap/gmap_device.h>
#include <malloc.h>
#include <amxb/amxb_subscribe.h>
#include <gmap/gmap_main.h>
#include <gmap/gmap_devices_flags.h>
#include <gmap/gmap_ipaddress.h>
#include <arpa/inet.h>
#include <string.h>
#include <inttypes.h>

/**
 * Value for `Devices.Device.<key>.DiscoverySource` if device discovery through ARP.
 * Note that this is the discovery source of the device and not of the IP.
 */
#define GMAP_DISCOVERY_SOURCE_DEVICE_ARP "neigh"

#define GMAP_DISCOVERY_SOURCE_IP_STATIC "Static"
#define GMAP_DISCOVERY_SOURCE_IP_AUTO "AutoIP"


struct gmap_eth_dev_arping {
    gmap_ext_arping_t* ext_arping;
    gmap_ipquery_t* ipquery;
    gmap_query_t* macquery;
};

/** @implements gmap_ipquery_cb_t */
static void s_on_bridge_ip_add_or_remove(const char* dev_key,
                                         const char* ip,
                                         bool ip_exists,
                                         void* const userdata) {
    gmap_eth_dev_arping_t* arping = userdata;
    amxc_var_t* dev_fields = NULL;
    when_null_trace(arping, exit, ERROR, "NULL argument arping");

    const char* mac = NULL;
    const char* netdev_name = NULL;
    dev_fields = gmap_device_get(dev_key, GMAP_NO_ACTIONS);
    mac = GET_CHAR(amxc_var_get_first(dev_fields), "PhysAddress");

    // Note: this can legitimately happen because we have no guarantee if MAC or IP is
    //       filled in first in gmap.
    when_str_empty(mac, exit);

    netdev_name = GET_CHAR(amxc_var_get_first(dev_fields), "NetDevName");
    when_str_empty_trace(netdev_name, exit, ERROR, "NetDevName not found for %s", dev_key);

    if(ip_exists) {
        // Note: when already opened and the IP changes, we loose ARP messages between the
        //       gmap_ext_arping_close() and gmap_ext_arping_open().
        //       However, this will probably also happen when opening before closing, because the
        //       ARP messages received by the opened socket that are not processed yet will probably
        //       be lost anyway.
        //       Furthermore, when changing network settings, it is common to not have connectivity
        //       during the network settings change anyway.
        //       So trying to improve here would just add complexity without really gaining
        //       anything valuable.

        gmap_ext_arping_close(arping->ext_arping, netdev_name);
        gmap_ext_arping_open(arping->ext_arping, netdev_name, mac, ip);
    } else {
        gmap_ext_arping_close(arping->ext_arping, netdev_name);
    }

exit:
    amxc_var_delete(&dev_fields);
    return;
}

/**
 * @param addresses of type amxc_htable_t with keys IP and value another amxc_htable_t
 *   describing properties of the address.
 */
static const char* s_get_first_ipv4(const amxc_var_t* addresses) {
    amxc_var_for_each(address, addresses) {
        const char* ip = GET_CHAR(address, "Address");
        when_str_empty_trace(ip, error, ERROR, "NULL Address field");
        if(gmap_ip_family(ip) == AF_INET) {
            return ip;
        }
    }

error:
    return NULL;
}

/** @implements gmap_query_cb_t */
static void s_on_bridge_mac_add_or_remove(gmap_query_t* query, const char* dev_key, amxc_var_t* dev_fields, gmap_query_action_t action) {
    const char* mac = NULL;
    gmap_eth_dev_arping_t* arping = NULL;
    const char* ip = NULL;
    const char* netdev_name = NULL;
    bool ok = false;
    amxd_status_t status = amxd_status_unknown_error;
    amxc_var_t ips;
    amxc_var_init(&ips);
    // Note: changing MAC is not supported at the moment.
    when_false(action == gmap_query_expression_start_matching, exit);
    when_null_trace(query, exit, ERROR, "NULL argument query");
    when_str_empty_trace(dev_key, exit, ERROR, "NULL/empty argument dev_key");

    arping = query->data;
    mac = GET_CHAR(dev_fields, "PhysAddress");
    when_str_empty_trace(mac, exit, ERROR, "NULL/empty field PhysAddress");
    netdev_name = GET_CHAR(dev_fields, "NetDevName");
    when_str_empty_trace(netdev_name, exit, ERROR, "NULL/empty field NetDevName");

    status = gmap_ip_device_get_addresses(dev_key, &ips);
    when_failed_trace(status, exit, ERROR, "Error getting IPs");
    ip = s_get_first_ipv4(&ips);
    // Note: can legitimately happen because mac can be synced before ip.
    when_null(ip, exit);

    ok = gmap_ext_arping_open(arping->ext_arping, netdev_name, mac, ip);
    when_false_trace(ok, exit, ERROR, "Error opening ARP for %s %s %s %s", dev_key, netdev_name, mac, ip);

exit:
    amxc_var_clean(&ips);
    return;
}

static bool s_is_ip_address_auto(uint32_t family, const char* address) {
    struct in_addr ipv4_addr;
    int net = 0;
    int status = 0;
    when_false(family == AF_INET, error); // auto ip only in ipv4
    when_str_empty_trace(address, error, ERROR, "NULL/Empty argument address");

    status = inet_pton(family, address, &ipv4_addr);
    when_false_trace(status == 1, error, ERROR, "Error converting addr '%s'", address);

    net = inet_netof(ipv4_addr);
    SAH_TRACEZ_INFO(ME, "IPv4 network part = %X", net);
    return (net & 0xA9FE) == 0xA9FE;

error:
    return false;
}

const char* gmap_eth_dev_arping_ip_disco_source(uint32_t family, const char* dev_ip) {
    return s_is_ip_address_auto(family, dev_ip) ? GMAP_DISCOVERY_SOURCE_IP_AUTO
            : GMAP_DISCOVERY_SOURCE_IP_STATIC;
}

/**
 *
 * @param family Only @ref AF_INET currently supported.
 * @param ip_status One of @ref GMAP_IP_STATUS_REACHABLE, @ref GMAP_IP_STATUS_ERROR, etc.
 */
static void s_add_or_update_ip(const char* dev_ip, uint32_t family, const char* dev_mac, const char* ip_status) {
    char* dev_key = NULL;
    bool already_exists = false;
    bool ok = false;
    gmap_ip_address_scope_t scope = scope_unknown;
    amxd_status_t status = amxd_status_unknown_error;
    amxc_var_t old_addr_data;
    amxc_var_init(&old_addr_data);
    when_false_trace(family == AF_INET, exit, ERROR, "unexpected IP family");
    when_str_empty_trace(ip_status, exit, ERROR, "Invalid argument");
    when_str_empty_trace(dev_mac, exit, ERROR, "Invalid argument");

    status = gmap_ip_addressScope(family, dev_ip, &scope);
    when_failed_trace(status, exit, ERROR, "Error getting scope of '%s'", dev_ip);

    ok = gmap_devices_createDeviceOrGetKey(&dev_key, &already_exists, dev_mac,
                                           GMAP_DISCOVERY_SOURCE_DEVICE_ARP, "lan edev mac physical ipv4 ipv6", true, NULL, NULL);
    when_false_trace(ok, exit, ERROR, "Failed to create/get a gmap device");
    when_str_empty_trace(dev_key, exit, ERROR, "Device create/get did not yield key");
    if(already_exists) {
        ok = gmap_device_setTag(dev_key, "ipv4 ipv6", NULL, gmap_traverse_this);
        if(!ok) {
            SAH_TRACEZ_ERROR(ME, "%s %s Error setting tag!", dev_key, dev_mac);
        }
    }

    status = gmap_ip_device_get_address(dev_key, family, dev_ip, &old_addr_data);
    if(status == amxd_status_ok) {
        bool old_reserved = GET_BOOL(&old_addr_data, "Reserved");
        status = gmap_ip_device_set_address(dev_key, family, dev_ip, NULL, ip_status, NULL, old_reserved);
        when_failed_trace(status, exit, ERROR, "Error setting address %s %s", dev_key, dev_ip);
    } else {
        const char* source = gmap_eth_dev_arping_ip_disco_source(family, dev_ip);
        status = gmap_ip_device_add_address(dev_key, family, dev_ip, gmap_ip_address_scope2string(scope), ip_status, source, false);
        when_failed_trace(status, exit, ERROR, "Error adding address %s %s", dev_key, dev_ip);
    }

exit:
    amxc_var_clean(&old_addr_data);
    free(dev_key);
}

/**
 * @implements gmap_ext_arping_up_cb_t
 *
 * Called when an IP was found to be up (not collision) according to ARP reply or gratuitous ARP.
 */
static void s_on_arp_up(const char* dev_ip, uint32_t family, const char* dev_mac, UNUSED void* userdata) {
    s_add_or_update_ip(dev_ip, family, dev_mac, GMAP_IP_STATUS_REACHABLE);
}

/**
 * @implements gmap_ext_arping_collision_cb_t
 *
 * Called when an IP was found to be claimed by 2 or more MAC addresses.
 */
static void s_on_arp_collision(const char* dev_ip, uint32_t family, const amxc_var_t* dev_mac_list,
                               UNUSED void* userdata) {

    amxc_var_for_each(mac_var, dev_mac_list) {
        const char* dev_mac = amxc_var_constcast(cstring_t, mac_var);
        s_add_or_update_ip(dev_ip, family, dev_mac, GMAP_IP_STATUS_ERROR);
    }
}

/**
 * @implements gmap_ext_arping_down_cb_t
 *
 * Called when an IP was found to be down according to ARP reply timeout
 */
static void s_on_arp_down(const char* dev_ip, uint32_t family, const char* dev_mac, UNUSED void* userdata) {
    char* dev_key = NULL;
    const char* address_source = NULL;
    amxc_var_t ip_data;
    bool ip_owned = false;
    amxc_var_init(&ip_data);
    when_false_trace(family == AF_INET, exit, ERROR, "unexpected IP family %" PRIu32, family);
    when_str_empty_trace(dev_ip, exit, ERROR, "NULL/Empty ip");
    when_str_empty_trace(dev_mac, exit, ERROR, "NULL/Empty mac");

    dev_key = gmap_devices_findByMac(dev_mac);
    when_null_trace(dev_key, exit, ERROR, "IP down but for unknown MAC %s %s", dev_ip, dev_mac);

    gmap_ip_device_get_address(dev_key, gmap_ip_family(dev_ip), dev_ip, &ip_data);
    address_source = GETP_CHAR(&ip_data, "AddressSource");
    when_null_trace(address_source, exit, ERROR, "NULL address source");

    // If the IP is detected/owned by arping, delete it.
    // Otherwise, mark as unreachable (owner can then delete it, e.g. on dhcp lease expire)
    ip_owned = 0 == strcmp(address_source, GMAP_DISCOVERY_SOURCE_IP_AUTO)
        || 0 == strcmp(address_source, GMAP_DISCOVERY_SOURCE_IP_STATIC);
    if(ip_owned) {
        amxd_status_t status = gmap_ip_device_delete_address(dev_key, family, dev_ip);
        when_failed_trace(status, exit, ERROR, "Failed deleting %s %s", dev_ip, dev_mac);
    } else {
        bool reserved = GET_BOOL(&ip_data, "Reserved");
        amxd_status_t status = gmap_ip_device_set_address(dev_key, family, dev_ip, NULL,
                                                          GMAP_IP_STATUS_NOT_REACHABLE, NULL, reserved);
        when_failed_trace(status, exit, ERROR, "Failed set %s %s unreachable", dev_ip, dev_mac);
    }

exit:
    free(dev_key);
    amxc_var_clean(&ip_data);
}

void gmap_eth_dev_arping_new(gmap_eth_dev_arping_t** arping, amxo_parser_t* parser) {
    when_null_trace(arping, error, ERROR, "NULL argument arping");
    when_null_trace(parser, error, ERROR, "NULL argument parser");
    *arping = calloc(1, sizeof(gmap_eth_dev_arping_t));
    when_null_trace(*arping, error, ERROR, "Out of mem");

    gmap_ext_arping_new(&(*arping)->ext_arping, parser);
    when_null_trace((*arping)->ext_arping, error, ERROR, "Error initializing arping");
    gmap_ext_arping_set_userdata((*arping)->ext_arping, *arping);
    gmap_ext_arping_set_on_up_cb((*arping)->ext_arping, s_on_arp_up);
    gmap_ext_arping_set_on_down_cb((*arping)->ext_arping, s_on_arp_down);
    gmap_ext_arping_set_on_collision_cb((*arping)->ext_arping, s_on_arp_collision);

    // Note: when gmap_query_open adds support for talking about IP adresess, then the following
    //       two queries can be merged into one.

    (*arping)->macquery = gmap_query_open_ext("bridge mac interface lan && .PhysAddress != '' && .NetDevName != ''", "eth_dev_bridge_mac", s_on_bridge_mac_add_or_remove, *arping);
    if((*arping)->macquery == NULL) {
        SAH_TRACEZ_ERROR(ME, "Error initializing MAC query");
    }

    gmap_ipquery_new(&(*arping)->ipquery, AF_INET, "bridge", "eth_dev_bridge_ip", s_on_bridge_ip_add_or_remove, *arping);
    if((*arping)->ipquery == NULL) {
        SAH_TRACEZ_ERROR(ME, "Error initializing ipquery");
    }

    return;
error:
    gmap_eth_dev_arping_delete(arping);
}

void gmap_eth_dev_arping_delete(gmap_eth_dev_arping_t** arping) {
    if((arping == NULL) || (*arping == NULL)) {
        return;
    }

    gmap_ext_arping_delete(&(*arping)->ext_arping);
    gmap_ipquery_delete(&(*arping)->ipquery);
    free(*arping);
    *arping = NULL;
}

void gmap_eth_dev_arping_verify(gmap_eth_dev_arping_t* arping, const char* ip, const char* mac) {
    when_null_trace(arping, exit, ERROR, "NULL argument");
    gmap_ext_arping_verify(arping->ext_arping, ip, mac);
exit:
    return;
}

void gmap_eth_dev_arping_verify_if_unknown(gmap_eth_dev_arping_t* arping, const char* ip, const char* mac) {
    when_null_trace(arping, exit, ERROR, "NULL argument");

    if(!gmap_ext_arping_is_watching(arping->ext_arping, ip, mac)) {
        gmap_ext_arping_verify(arping->ext_arping, ip, mac);
    }

exit:
    return;
}

void gmap_eth_dev_arping_mark_seen(gmap_eth_dev_arping_t* arping, const char* ip, const char* mac) {
    when_null_trace(arping, exit, ERROR, "NULL argument");
    gmap_ext_arping_mark_seen(arping->ext_arping, ip, mac);
exit:
    return;
}
