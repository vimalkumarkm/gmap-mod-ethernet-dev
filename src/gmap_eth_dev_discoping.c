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

#include "gmap_eth_dev_discoping.h"
#include "gmap_eth_dev_includes.h"
#include "gmap_eth_dev_bridgesseen.h"
#include <gmap/extensions/ip/gmap_ext_ipaddress.h>

#include <gmap/gmap_main.h>
#include <gmap/gmap_devices_flags.h>
#include <discoping/discoping.h>
#include <gmap/gmap_query.h>
#include <gmap/gmap_devices.h>
#include <gmap/gmap_device.h>

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <malloc.h>
#include <amxb/amxb_subscribe.h>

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


struct gmap_eth_dev_discoping {
    discoping_t* lib_discoping;

    /**
     *
     * Note: we must keep this query open ever after we've seen all bridges (see `bridges_seen`),
     * because we can still get notifications from this query when the bridge changes IP or MAC.
     */
    gmap_query_t* bridge_query;

    gmap_eth_dev_bridgesseen_t* bridgesseen;
};


/** @param ips: list of hashmaps with key "Address". */
static bool s_ips_contain(amxc_var_t* ips, const char* ip) {
    amxc_var_for_each(ip_var, ips) {
        const char* ip_candidate = GET_CHAR(ip_var, "Address");
        if((ip_candidate != NULL) && (0 == strcasecmp(ip, ip_candidate))) {
            return true;
        }
    }
    return false;
}

/**
 * Open/close discoping sockets to match which MACs and IPs the bridge has (or does not have anymore).
 *
 *
 * supported:
 *  - not having a MAC address
 *  - moving from not having a MAC to having a MAC
 *  - moving from having a MAC to having another MAC
 * not supported:
 *  - moving from having a MAC to not having a MAC
 */
static void s_open_new_and_close_old_sockets(gmap_eth_dev_discoping_t* discoping, const char* dev_key, amxc_var_t* dev_fields) {
    amxd_status_t status = amxd_status_unknown_error;
    amxc_var_t* open_sockets = NULL;
    const char* mac = NULL;
    const char* netdev_name = NULL;
    amxc_var_t ips;
    amxc_var_init(&ips);
    when_null_trace(discoping, exit, ERROR, "NULL argument");
    when_null_trace(dev_key, exit, ERROR, "NULL argument");
    when_null_trace(dev_fields, exit, ERROR, "NULL argument");

    mac = GET_CHAR(dev_fields, "PhysAddress");
    when_str_empty_trace(mac, exit, ERROR, "NULL/empty field PhysAddress for %s", dev_key);

    netdev_name = GET_CHAR(dev_fields, "NetDevName");
    when_str_empty_trace(netdev_name, exit, ERROR, "NetDevName not found for %s", dev_key);

    open_sockets = discoping_get_open_sockets(discoping->lib_discoping);

    status = gmap_ip_device_get_addresses(dev_key, &ips);
    when_failed_trace(status, exit, ERROR, "Error getting IPs of bridge %s", dev_key);

    // Close socket that is open with same netdevname and ip but different mac
    amxc_var_for_each(candidate_socket, open_sockets) {
        const char* candidate_netdev_name = GET_CHAR(candidate_socket, "netdev_name");
        const char* candidate_mac = GET_CHAR(candidate_socket, "mac");
        const char* candidate_ip = GET_CHAR(candidate_socket, "ip");
        when_false_trace(candidate_netdev_name != NULL && candidate_mac != NULL && candidate_ip != NULL,
                         exit, ERROR, "NULL data from open socket list");
        if(0 != strcmp(candidate_netdev_name, netdev_name)) {
            // socket for another interface, do not touch.
            continue;
        }
        if(s_ips_contain(&ips, candidate_ip) && (0 == strcasecmp(candidate_mac, mac))) {
            // socket is open but should be open, so do not touch.
            continue;
        }

        // Socket is open but should not be, so close.
        // Normally this only happens if the user changes IP or MAC or both.
        SAH_TRACEZ_WARNING(ME, "Closing ARP/NDP socket %s %s %s",
                           candidate_netdev_name, candidate_mac, candidate_ip);

        discoping_close(discoping->lib_discoping, candidate_netdev_name, candidate_mac, candidate_ip);
    }

    // Open socket if it was not open before
    // Note: `ips` can be an empty list because mac can be synced before ip ever was synced.
    amxc_var_for_each(ip_var, &ips) {
        const char* ip = GET_CHAR(ip_var, "Address");
        SAH_TRACEZ_INFO(ME, "Open socket if not opened yet: %s %s %s", netdev_name, mac, ip);
        // Note: this is a no-op if the socket is already open.
        discoping_open(discoping->lib_discoping, netdev_name, mac, ip);

        // Note: do this regardless of whether the socket opened successfully,
        // otherwise the "continue startup after all bridges were seen" will block on that one
        // socket failed to open.
        gmap_eth_dev_bridgesseen_mark_seen(discoping->bridgesseen, dev_key, ip);
    }

exit:
    amxc_var_delete(&open_sockets);
    amxc_var_clean(&ips);
    return;
}

/** @implements gmap_query_cb_t */
static void s_on_bridge_query(gmap_query_t* query, const char* dev_key, amxc_var_t* dev_fields, UNUSED gmap_query_action_t action) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    when_null_trace(query, exit, ERROR, "%s NULL argument", dev_key);
    when_null_trace(dev_key, exit, ERROR, "NULL argument");
    when_null_trace(dev_fields, exit, ERROR, "%s NULL argument", dev_key);

    // Note: moving from having a MAC to not having a MAC anymore is not supported.
    when_null_trace(query, exit, ERROR, "NULL argument query");

    discoping = (gmap_eth_dev_discoping_t*) query->data;

    s_open_new_and_close_old_sockets(discoping, dev_key, dev_fields);

exit:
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

const char* gmap_eth_dev_discoping_ip_disco_source(uint32_t family, const char* dev_ip) {
    return s_is_ip_address_auto(family, dev_ip) ? GMAP_DISCOVERY_SOURCE_IP_AUTO
           : GMAP_DISCOVERY_SOURCE_IP_STATIC;
}

/**
 *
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
    when_str_empty_trace(ip_status, exit, ERROR, "Invalid argument");
    when_str_empty_trace(dev_mac, exit, ERROR, "Invalid argument");

    status = gmap_ip_addressScope(family, dev_ip, &scope);
    when_failed_trace(status, exit, ERROR, "Error getting scope of '%s' %" PRIu32, dev_ip, family);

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
        const char* source = gmap_eth_dev_discoping_ip_disco_source(family, dev_ip);
        status = gmap_ip_device_add_address(dev_key, family, dev_ip, gmap_ip_address_scope2string(scope), ip_status, source, false);
        when_failed_trace(status, exit, ERROR, "Error adding address %s %s", dev_key, dev_ip);
    }

exit:
    amxc_var_clean(&old_addr_data);
    free(dev_key);
}

/**
 * @implements discoping_up_cb_t
 *
 * Called when an IP was found to be up (not collision) according to ARP reply or gratuitous ARP.
 */
static void s_on_arp_up(const char* dev_ip, uint32_t family, const char* dev_mac, UNUSED void* userdata) {
    SAH_TRACEZ_INFO(ME, "Discoping up: %s %s", dev_ip, dev_mac);
    s_add_or_update_ip(dev_ip, family, dev_mac, GMAP_IP_STATUS_REACHABLE);
}

/**
 * @implements discoping_collision_cb_t
 *
 * Called when an IP was found to be claimed by 2 or more MAC addresses.
 */
static void s_on_arp_collision(const char* dev_ip, uint32_t family, const amxc_var_t* dev_mac_list,
                               UNUSED void* userdata) {

    SAH_TRACEZ_INFO(ME, "Discoping collision %s", dev_ip);

    amxc_var_for_each(mac_var, dev_mac_list) {
        const char* dev_mac = amxc_var_constcast(cstring_t, mac_var);
        s_add_or_update_ip(dev_ip, family, dev_mac, GMAP_IP_STATUS_ERROR);
    }
}

/**
 * @implements discoping_down_cb_t
 *
 * Called when an IP was found to be down according to ARP reply timeout
 */
static void s_on_arp_down(const char* dev_ip, uint32_t family, const char* dev_mac, UNUSED void* userdata) {
    SAH_TRACEZ_INFO(ME, "Discoping down %s %s", dev_ip, dev_mac);
    char* dev_key = NULL;
    const char* address_source = NULL;
    amxc_var_t ip_data;
    bool ip_owned = false;
    amxc_var_init(&ip_data);
    when_str_empty_trace(dev_ip, exit, ERROR, "NULL/Empty ip");
    when_str_empty_trace(dev_mac, exit, ERROR, "NULL/Empty mac");

    dev_key = gmap_devices_findByMac(dev_mac);
    when_null_trace(dev_key, exit, ERROR, "IP down but for unknown MAC %s %s", dev_ip, dev_mac);

    gmap_ip_device_get_address(dev_key, gmap_ip_family(dev_ip), dev_ip, &ip_data);
    address_source = GETP_CHAR(&ip_data, "AddressSource");
    when_null_trace(address_source, exit, ERROR, "NULL address source %s %s", dev_key, dev_ip);

    // If the IP is detected/owned by discoping, delete it.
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

void gmap_eth_dev_discoping_new(gmap_eth_dev_discoping_t** discoping, amxo_parser_t* parser) {
    amxc_string_t expr;
    amxc_string_init(&expr, 0);

    when_null_trace(discoping, error, ERROR, "NULL argument");
    when_null_trace(parser, error, ERROR, "NULL argument parser");
    *discoping = (gmap_eth_dev_discoping_t*) calloc(1, sizeof(gmap_eth_dev_discoping_t));
    when_null_trace(*discoping, error, ERROR, "Out of mem");


    gmap_eth_dev_bridgesseen_new(&(*discoping)->bridgesseen);
    when_null_trace((*discoping)->bridgesseen, error, ERROR, "Error initializing bridgesseen");
    discoping_new(&(*discoping)->lib_discoping, parser);
    when_null_trace((*discoping)->lib_discoping, error, ERROR, "Error initializing discoping");
    discoping_set_userdata((*discoping)->lib_discoping, *discoping);
    discoping_set_on_up_cb((*discoping)->lib_discoping, s_on_arp_up);
    discoping_set_on_down_cb((*discoping)->lib_discoping, s_on_arp_down);
    discoping_set_on_collision_cb((*discoping)->lib_discoping, s_on_arp_collision);

    amxc_string_setf(&expr, "bridge mac interface lan && .PhysAddress != '' && .NetDevName != '' && (%s || %s)",
                     gmap_ip_family_id2string(AF_INET), gmap_ip_family_id2string(AF_INET6));
    (*discoping)->bridge_query = gmap_query_open_ext(amxc_string_get(&expr, 0), "eth_dev_bridge", s_on_bridge_query, *discoping);
    if((*discoping)->bridge_query == NULL) {
        SAH_TRACEZ_ERROR(ME, "Error initializing query");
    }

    amxc_string_clean(&expr);

    return;
error:
    amxc_string_clean(&expr);
    gmap_eth_dev_discoping_delete(discoping);
}

void gmap_eth_dev_discoping_delete(gmap_eth_dev_discoping_t** discoping) {
    if((discoping == NULL) || (*discoping == NULL)) {
        return;
    }

    discoping_delete(&(*discoping)->lib_discoping);
    gmap_query_close((*discoping)->bridge_query);
    gmap_eth_dev_bridgesseen_delete(&(*discoping)->bridgesseen);
    free(*discoping);
    *discoping = NULL;
}

void gmap_eth_dev_discoping_verify(gmap_eth_dev_discoping_t* discoping, const char* ip, const char* mac) {
    when_null_trace(discoping, exit, ERROR, "NULL argument");
    SAH_TRACEZ_INFO(ME, "Discoping verify %s %s", ip, mac);
    discoping_verify(discoping->lib_discoping, ip, mac);
exit:
    return;
}

void gmap_eth_dev_discoping_verify_once(gmap_eth_dev_discoping_t* discoping, const char* ip, const char* mac) {
    when_null_trace(discoping, exit, ERROR, "NULL argument");
    SAH_TRACEZ_INFO(ME, "Discoping verify once %s %s", ip, mac);
    discoping_verify_once(discoping->lib_discoping, ip, mac);
exit:
    return;
}

void gmap_eth_dev_discoping_verify_if_unknown(gmap_eth_dev_discoping_t* discoping, const char* ip, const char* mac) {
    when_null_trace(discoping, exit, ERROR, "NULL argument");

    if(!discoping_is_watching(discoping->lib_discoping, ip, mac)) {
        discoping_verify(discoping->lib_discoping, ip, mac);
    }

exit:
    return;
}

void gmap_eth_dev_discoping_verify_all_unreachable_ips(gmap_eth_dev_discoping_t* discoping,
                                                       const char* dev_mac, const char* dev_key) {
    amxc_var_t ips;
    amxc_var_init(&ips);
    when_null_trace(discoping, exit, ERROR, "NULL argument");
    when_null_trace(dev_mac, exit, ERROR, "NULL argument");
    when_null_trace(dev_key, exit, ERROR, "NULL argument");

    amxd_status_t status = gmap_ip_device_get_addresses(dev_key, &ips);
    when_failed_trace(status, exit, ERROR, "Error getting IPs of bridge %s", dev_key);
    amxc_var_for_each(ip_var, &ips) {
        const char* ip_address = GET_CHAR(ip_var, "Address");
        const char* ip_status = GET_CHAR(ip_var, "Status");
        if((ip_status == NULL) || (ip_address == NULL)) {
            SAH_TRACEZ_ERROR(ME, "Invalid address info");
        } else if(0 != strcmp(ip_status, GMAP_IP_STATUS_REACHABLE)) {
            gmap_eth_dev_discoping_verify(discoping, ip_address, dev_mac);
        }
    }

exit:
    amxc_var_clean(&ips);
}

void gmap_eth_dev_discoping_set_periodic_reverify_enabled(gmap_eth_dev_discoping_t* discoping, const char* ip, bool enabled) {
    when_null_trace(discoping, exit, ERROR, "NULL argument");

    SAH_TRACEZ_INFO(ME, "Discoping set periodic reverify enabled %s %d", ip, enabled);
    discoping_set_periodic_reverify_enabled(discoping->lib_discoping, ip, enabled);
exit:
    return;
}

void gmap_eth_dev_discoping_mark_seen_network(gmap_eth_dev_discoping_t* discoping, const char* ip, const char* mac) {
    when_null_trace(discoping, exit, ERROR, "NULL argument");

    SAH_TRACEZ_INFO(ME, "Discoping mark seen on network %s %s", ip, mac);
    discoping_mark_seen_network(discoping->lib_discoping, ip, mac);
exit:
    return;
}

gmap_eth_dev_bridgesseen_t* gmap_eth_dev_discoping_bridgesseen(gmap_eth_dev_discoping_t* discoping) {
    when_null_trace(discoping, error, ERROR, "NULL argument");
    return discoping->bridgesseen;

error:
    return NULL;
}