/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2021 SoftAtHome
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

#include "gmap_eth_dev_priv.h"

#include <features.h>
#include <amxc/amxc_htable.h>
#include <amxc/amxc_variant.h>
#include <linux/neighbour.h>
#include <net/if.h>
#include <unistd.h>
#include <libmnl/libmnl.h>
#include <linux/rtnetlink.h>
#include <errno.h>
#include <string.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

static struct mnl_socket* nl = NULL;

static void gmap_eth_dev_block_internal_mac(unsigned char* lladr) {
    unsigned char mac[6] = "";
    char mac_str[18] = "";
    memcpy(mac, lladr, 6);

    // add the mac without the local administered bit
    mac[0] &= ~0x02;
    ip_macBytes2macString(mac, mac_str);
    gmap_devices_block(mac_str);

    // add the mac with the local administered bit
    mac[0] |= 0x02;
    ip_macBytes2macString(mac, mac_str);
    gmap_devices_block(mac_str);
}

const char* get_char_from_htable(const amxc_htable_t* htable, const char* key) {
    amxc_htable_it_t* hit = amxc_htable_get(htable, key);
    if(hit == NULL) {
        return NULL;
    }

    return amxc_var_constcast(cstring_t, amxc_var_from_htable_it(hit));
}

static void gmap_eth_dev_netlink_update_device(const char* const key, amxc_var_t* values, amxc_var_t* dev, bool active, const amxc_htable_t* local_intf) {
    const amxc_llist_t* upper_links = NULL;
    const char* const local_intf_key = get_char_from_htable(local_intf, "Key");
    const bool local_intf_is_wifi = amxc_htable_contains(local_intf, "BSSID");

    // update device
    gmap_device_set(key, values);

    amxc_var_t* var_upper_links =
        amxc_var_get_key(dev, "ULinks", AMXC_VAR_FLAG_DEFAULT);

    if(var_upper_links) {
        upper_links = amxc_var_constcast(amxc_llist_t, var_upper_links);
    }

    // this is an existing device, does it contain upper links?
    if((upper_links)) {
        // if no upper links available, link the device to local interface
        if(local_intf && active) {
            gmap_devices_setLink(local_intf_key, key,
                                 local_intf_is_wifi ? "wifi" : "ethernet");
        }
    } else {
        // upper link already available! But maybe it has been changed
        if(active) {
            // only modify the upper link if the device is active
            // check that is directly or indirectly connected to the reported
            // interface. if it is not, change the upper link
            //
            // this will cover the scenario when the user unplugs the device, and
            // replugs it into another port
            if(local_intf) {
                // TODO Revisit once isLinkedTo is implemented

                bool connected = false;
                if(!connected) {
                    gmap_devices_setLink(local_intf_key, key,
                                         local_intf_is_wifi ? "wifi" : "ethernet");
                }
            }
        } else {
            // TODO: Does not handle KeepLink setting. check once HOP-118 is done
            gmap_devices_unlink(local_intf_key, key);
        }
    }

    // TODO: propagate tags once wifi-tag is implemented
}

static void s_create_or_update_device(const char* const mac, amxc_var_t* values,
                                      bool active, const amxc_htable_t* local_intf) {
    const bool local_intf_is_wifi = amxc_htable_contains(local_intf, "BSSID");
    const char* const local_intf_key = get_char_from_htable(local_intf, "Key");
    const char* tags = local_intf_is_wifi ? "lan edev mac physical wifi" : "lan edev mac physical eth";
    char* key = NULL;
    bool already_exists = false;
    bool ok = false;

    amxc_var_add_key(cstring_t, values, "PhysAddress", mac);

    // create new device
    ok = gmap_devices_createDeviceOrGetKey(&key,
                                           &already_exists,
                                           mac,
                                           GMAP_DISCOVERY_SOURCE_BRIDGE,
                                           tags,
                                           true,
                                           NULL,
                                           values);
    when_false_trace(ok, exit, ERROR, "Error calling gmap createDeviceOrGetKey");
    if(!already_exists) {
        //Link device to the local interface
        if(local_intf) {
            gmap_devices_setLink(local_intf_key, key, local_intf_is_wifi ? "wifi" : "ethernet");
        }
    } else {
        amxc_var_t* dev = gmap_device_get(key, GMAP_INCLUDE_LINKS | GMAP_NO_ACTIONS | GMAP_INCLUDE_ALTERNATIVES);
        gmap_eth_dev_netlink_update_device(key, values, dev, active, local_intf);
    }
exit:
    free(key);
}

static void gmap_eth_dev_netlink_set_device(unsigned char* lladr, bool active, int ifindex) {
    char mac_str[18] = "";
    const amxc_htable_t* local_intf = NULL;
    const char* local_intf_key = NULL;
    const char* local_intf_name = NULL;
    amxc_var_t values;

    amxc_var_init(&values);
    amxc_var_set_type(&values, AMXC_VAR_ID_HTABLE);

    ip_macBytes2macString(lladr, mac_str);

    // fetch the upper device using the interface index provided by bridge netlink
    local_intf = gmap_eth_dev_get_interface(ifindex);
    if(local_intf) {
        SAH_TRACEZ_INFO(ME, "local_intf\n");
        local_intf_key = get_char_from_htable(local_intf, "Key");
        SAH_TRACEZ_INFO(ME, "Local interface = %s\n", local_intf_key);
        local_intf_name = get_char_from_htable(local_intf, "NetDevName");
        SAH_TRACEZ_INFO(ME, "Local interface netdev name = %s\n", local_intf_name);
    } else {
        SAH_TRACEZ_INFO(ME, "ifindex is %d\n", ifindex);
        SAH_TRACEZ_INFO(ME, "Non-local_intf not implemented\n");
    }

    /* TODO: This does not take into account the original reachable checks*/
    amxc_var_add_key(bool, &values, "Active", active);
    amxc_var_add_key(cstring_t, &values, "Layer2Interface", local_intf_name ? local_intf_name : "");
    amxc_var_add_key(cstring_t, &values, "InterfaceName", local_intf_key ? local_intf_key : "");

    s_create_or_update_device(mac_str, &values, active, local_intf);

    // cleanup
    amxc_var_clean(&values);
}

static int gmap_eth_dev_netlink_parse_attr(const struct nlattr* attr, void* data) {
    /* skip unsupported attribute in user-space */
    if(mnl_attr_type_valid(attr, NDA_MAX) < 0) {
        return MNL_CB_OK;
    }

    const struct nlattr** attrs = (const struct nlattr**) data;

    attrs[attr->nla_type] = attr;

    return MNL_CB_OK;
}

static int gmap_eth_dev_netlink_handle_msg(const struct nlmsghdr* nlh, GMAP_ETH_DEV_UNUSED void* d) {
    struct nlattr* attrs[__NDA_MAX];
    struct ndmsg* data = NULL;
    unsigned char* lladdr = NULL;

    if(mnl_nlmsg_get_payload_len(nlh) < sizeof(struct ndmsg)) {
        SAH_TRACEZ_INFO(ME, "Received %s message too short\n", (nlh->nlmsg_type == RTM_NEWNEIGH) ? "NEW NEIGH" : "DEL NEIGH");
        return false;
    }

    data = (struct ndmsg*) mnl_nlmsg_get_payload(nlh);

    if((nlh->nlmsg_type != RTM_NEWNEIGH) &&
       (nlh->nlmsg_type != RTM_DELNEIGH)) {
        goto exit;
    }
    if(data->ndm_family != PF_BRIDGE) {
        goto exit;
    }

    mnl_attr_parse(nlh, sizeof(struct ndmsg), gmap_eth_dev_netlink_parse_attr, attrs);
    if(!attrs[NDA_LLADDR]) {
        goto exit;
    }

    lladdr = (unsigned char*) mnl_attr_get_payload(attrs[NDA_LLADDR]);

    // if the state is NUD_PERMANENT it is a local device, these must not be added to the data model
    if(data->ndm_state == NUD_PERMANENT) {
        SAH_TRACEZ_INFO(ME, "Local LLADDR - block\n");
        // blocked internal mac addresses
        // also block the local-administarted bit mac address as well.
        gmap_eth_dev_block_internal_mac(lladdr);
        goto exit;
    }

    SAH_TRACEZ_INFO(ME, "Netlink Message Header (message type = %s)\n", (nlh->nlmsg_type == RTM_NEWNEIGH) ? "NEW NEIGH" : "DEL NEIGH");
    SAH_TRACEZ_INFO(ME, "    family = %d\n", data->ndm_family);
    SAH_TRACEZ_INFO(ME, "    type = %d\n", data->ndm_type);
    SAH_TRACEZ_INFO(ME, "    flags = %d\n", data->ndm_flags);
    SAH_TRACEZ_INFO(ME, "    state = %d\n", data->ndm_state);
    SAH_TRACEZ_INFO(ME, "    ifindex = %d\n", data->ndm_ifindex);

    gmap_eth_dev_netlink_set_device(lladdr, (nlh->nlmsg_type == RTM_NEWNEIGH) ? true : false, data->ndm_ifindex);

exit:
    return MNL_CB_OK;
}

static void gmap_eth_dev_netlink_handle_read(int fd GMAP_ETH_DEV_UNUSED, void* priv GMAP_ETH_DEV_UNUSED) {
    void* buf = NULL;
    int buflen = 0;
    ssize_t cnt = -1;
    unsigned char buffer[MNL_SOCKET_BUFFER_SIZE];

    if(!nl) {
        SAH_TRACEZ_ERROR(ME, "No NETLINK socket available during socket read callback\n");
        return;
    }

    buf = &(buffer[0]);
    buflen = sizeof(buffer);

    cnt = mnl_socket_recvfrom(nl, buf, buflen);
    if(cnt == -1) {
        if((errno == EINTR) || (errno == EAGAIN)) {
            SAH_TRACEZ_INFO(ME, "recv() ignore netlink message:\n");
            return;
        }

        SAH_TRACEZ_INFO(ME, "Unable to receive NETLINK message:\n");
        //TODO: impl restart
        return;
    }

    mnl_cb_run(buf, cnt, 0, 0, gmap_eth_dev_netlink_handle_msg, NULL);
}

static bool gmap_eth_dev_netlink_get(int type) {
    ssize_t cnt = -1;
    struct {
        struct nlmsghdr n;
        struct ndmsg r;
    } req;

    SAH_TRACEZ_INFO(ME, "Requesting current bridge neighbour entries for type %d\n", type);

    memset(&req, 0, sizeof(req));
    req.n.nlmsg_len = NLMSG_LENGTH(sizeof(struct ndmsg));
    req.n.nlmsg_flags = NLM_F_REQUEST | NLM_F_ROOT | NLM_F_REQUEST | NLM_F_DUMP;
    req.r.ndm_state = NUD_REACHABLE;
    req.n.nlmsg_type = type; //RTM_GETNEIGH;
    req.r.ndm_family = AF_BRIDGE;

    cnt = mnl_socket_sendto(nl, &req, req.n.nlmsg_len);
    if(cnt == -1) {
        SAH_TRACEZ_INFO(ME, "Unable to send NETLINK message:\n");
        return false;
    } else if((unsigned int) cnt < req.n.nlmsg_len) {
        SAH_TRACEZ_INFO(ME, "Unable to send complete NETLINK message:\n");
        return false;
    }

    return true;
}

void gmap_eth_dev_netlink_init(void) {
    SAH_TRACEZ_IN(ME);
    int retval = -1;

    nl = mnl_socket_open(NETLINK_ROUTE);
    if(nl == NULL) {
        SAH_TRACEZ_INFO(ME, "mnl_socket_open\n");
        return;
    }

    if(mnl_socket_bind(nl, RTMGRP_NEIGH, MNL_SOCKET_AUTOPID) < 0) {
        SAH_TRACEZ_INFO(ME, "mnl_socket_bind\n");
        mnl_socket_close(nl);
        return;
    }

    retval = amxo_connection_add(gmap_eth_dev_get_parser(),
                                 mnl_socket_get_fd(nl),
                                 gmap_eth_dev_netlink_handle_read,
                                 NULL,
                                 AMXO_CUSTOM,
                                 (void*) nl);

    if(retval != 0) {
        SAH_TRACEZ_INFO(ME, "Could not add mnl socket to connection\n");
        mnl_socket_close(nl);
        return;
    }

    gmap_eth_dev_netlink_get(RTM_GETNEIGH);
}

void gmap_eth_dev_netlink_stop(void) {
    if(nl) {
        mnl_socket_close(nl);
    }
}
